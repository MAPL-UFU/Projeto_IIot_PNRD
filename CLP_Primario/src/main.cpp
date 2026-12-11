#include <Arduino.h>
#include <EWiFi.h>          // Biblioteca EWiFi
#include <PubSubClient.h>  // Biblioteca PubSubClient para conexão MQTT
#include "CLP_IoT.h"

#define CLP_NAME "CLPIoT 1"

//---------- PINOS PARA OS SENSORES -----------//
#define pinF1 32 // Pino para o sensor F1 --> LED5
#define pinF2 18 // Pino para o sensor F2 --> LED6
#define pinF3 21 // Pino para o sensor F3 --> LED7
#define pinInductive 22 // Pino para o sensor indutivo --> LED13
#define pinCapacitive 23 // Pino para o sensor capacitivo --> LED14
#define pinFC 19 // Pino para chave fim de curso --> LED15

//--------- MÉTODO DE INPUT ---------//
#define INPUT_METHOD INPUT_PULLUP // Método de input para o os sensores
#define ACTIVE_METHOD LOW // Estado em que os sinais de entrada estão aivos

//-------------- TÓPICOS MQTT -------------//
#define MQTT_TOPIC_RFID1 "RFID1" // Tópico para enviar os vetores de estado do "CLPIoT_1"
#define MQTT_TOPIC_PTYPE "PTYPE" // Tópico para enviar o tipo da peça
#define MQTT_TOPIC_XC "xc243/eventos" // Tópico para eventos para o aplicativo

//-------------------ENDEREÇO E PORTA DO BROKER -------------//
const char* mqtt_server = "IPv4"; // Deve ser o endereço IPV4 do PC onde roda o Broker
constexpr unsigned int mqtt_port = 1883; // Porta padrão do Broker

//----------------------- OBJETOS ----------------------//
WiFiClient espClient;
PubSubClient client(espClient);


//--------------- VARIÁVEIS DO DEBOUNCER (CHAVE FC) ---------------//
bool b_pushbutton_measured = HIGH; // Estado do botão no instante em que é "medido"
bool b_pushbutton_state = HIGH; // Estado do botão após debounce | Inicia em HIGH por conta do INPUT_PULLUP
bool b_pushbutton_last_state = HIGH; // Último estado do botão
unsigned long ul_last_buttonpress = 0; // Último instante que o botão foi apertado
const unsigned long ul_debounce_time = 50; // Tempo que o botão deve estar pressionado para confirmar o input (debounce)

//------------ DEBOUNCE DOS SENSORES ------------//
const uint8_t sensorPins[5] = {pinF1, pinF2, pinF3, pinInductive, pinCapacitive};
const unsigned long sensor_debounce_ms = 20; // Tempo de debounce dos sensores
bool sensor_raw_last[5] = {HIGH, HIGH, HIGH, HIGH, HIGH};  // Última leitura crua
bool sensor_stable[5] = {HIGH, HIGH, HIGH, HIGH, HIGH};    // Estado confirmado após o debounce
unsigned long sensor_last_change[5] = {0, 0, 0, 0, 0};     // Instante da última mudança da leitura crua


//---------------- VARIÁVEIS DOS SENSORES -----------------//
bool Sensor[5] = {0, 0, 0, 0, 0}; // Guarda o estado do sensor
bool Sensor_lock[5] = {0, 0, 0, 0, 0}; // Cria um selo para cada sensor

//---------------- VARIÁVEL PARA OS LEDS -----------------//
uint8_t LED[6] = {LED5, LED6, LED7, LED12, LED13, LED14};

//------------------ VETORES DE ESTADOS DOS SENSORES PARA CADA OBJETO --------------//
// Matriz de combinação de estados de sensores para cada peça
const bool PartState[6][5] = {
  {0, 0, 0, 1, 1}, // 0: PM (Pequena Metálica)
  {0, 1, 0, 1, 1}, // 1: MM (Média Metálica)
  {0, 1, 1, 1, 1}, // 2: GM (Grande Metálica)
  {0, 0, 0, 0, 1}, // 3: PN (Pequena Não-Metálica)
  {0, 1, 0, 0, 1}, // 4: MN (Média Não-Metálica)
  {0, 1, 1, 0, 1}  // 5: GN (Grande Não-Metálica)
}; // Foi alterado para não depender do sinal de F1 que não estava presente na ligação da bancada no último dia

// Enumeração usada para definir 
typedef enum {
  PM,      // 0
  MM,      // 1
  GM,      // 2
  PN,      // 3
  MN,      // 4
  GN,      // 5
  UK  // 6 (Nenhuma peça reconhecida)
} parts;
parts Ptype = UK;

// Array de strings com os nomes do tipo de peça --> para enviar no tópico MQTT
const char* PartNames[] = {
  "PM", // 0
  "MM", // 1
  "GM", // 2
  "PN", // 3
  "MN", // 4
  "GN", // 5
  "UK"  // 6
};

//---------------- VARIÁVEIS DA PNRD -------------------//
int8_t in8_init_state[5] = {1, 0, 0, 0, 0}; // Estado inicial da rede de petri --> Significa que há peça disponível

// Matriz de Incidência (Não Transposta)
int8_t in8_A[4][5] = {
  {-1, 1, 0, 0, 0}, // T1: Transição para o cilindro A
  {-1, 0, 1, 0, 0}, // T2: Transição para o cilindro B
  {-1, 0, 0, 1, 0}, // T3: Transição para o cilindro C
  {-1, 0, 0, 0, 1}, // T4: Transição para o rejeito
};



//---------------------- ESTADOS DA FSM -----------------------//
typedef enum{
  FSM_initialize, // Initialize: Dispara as rotinas que formata e inicia a TAG
  FSM_sensoring, // Sensoring: Opera os 5 sensores no início do sistema | Determina o tipo da peça
  FSM_rejection // Rejection: Opera o processo de rejeição da peça
} FSM_states;

//--------------- VARIÁVEIS DA MÁQUINA DE ESTADOS ----------------//
FSM_states FSM_state = FSM_sensoring; // Inicia os macros com o estado inicial em "FSM_sensoring"
// Iniciar nesse estado garante que o sistema não depende de comando externo para funcionar após a partida

bool Menu_ok = false; // Registro da exibição do menu (impede spam no monitor serial)
String UserInput = ""; // Buffer para o comando do usuário via monitor serial

bool Title = false; // Trava para não poluir o monitor e o display com os títulos dos estados da FSM

bool TAG_init = false; // Trava para não reinicializar a TAG se a leitura subsequente falhar em FMS_initialize
bool sensoring_state = false; // Trava para rodar Sensoring() até retornar verdadeiro

bool part_in_sensors = false; // true = peça já classificada e ainda sobre os sensores (só re-arma quando ela sair)
unsigned long ul_sensors_free_since = 0; // Último instante em que algum sensor estava ativo

//----------------------------------------------------------------------------------------------------------------------------//
//----------------------------------------------------------------------------------------------------------------------------//
//----------------------------------------------------------------------------------------------------------------------------//

//------------- FUNÇÃO LIGA LED -----------//
void LigaLED(uint8_t LED){
  clpiot.WriteLED(LED, HIGH);
}

//------------- FUNÇÃO DESLIGA LED -------------//
void DesligaLED(uint8_t LED){
  clpiot.WriteLED(LED, LOW);
}

//------------ FUNÇÃO DEBOUNCE PARA CHAVE FIM DE CURSO ----------//
bool ButtonPress(){
  b_pushbutton_measured = digitalRead(pinFC);
  // Caso o botão tenha mudado de estado por uma trepidação no botão, o instante de último acionamento é atualizado
  if (b_pushbutton_measured != b_pushbutton_last_state){
    ul_last_buttonpress = millis();
    b_pushbutton_last_state = b_pushbutton_measured;
  }
  // Se o estado do botão estabilizar após o tempo de debounce em relação ao último estado confirmado, o input é considerado
  if ((millis() - ul_last_buttonpress) >= ul_debounce_time){
    if (b_pushbutton_measured != b_pushbutton_state){
      b_pushbutton_state = b_pushbutton_measured;

      if (b_pushbutton_state == LOW){

        //---- FUNÇÃO PARA A CHAVE FIM DE CURSO ----//
        FSM_state = FSM_rejection; // Ativa a rejeição
        Title = false;
        LigaLED(LED[5]);
        return true;
      }
    }
  }
  DesligaLED(LED[5]);
  return false;
}

//------------ FUNÇÃO DE DEBOUNCE PARA OS SENSORES -------------//
void SensorsDebounce(){
  for (int i = 0; i < 5; i++){
    bool raw = digitalRead(sensorPins[i]);
    if (raw != sensor_raw_last[i]){ // Mudou (ou trepidou): reinicia a contagem
      sensor_raw_last[i] = raw;
      sensor_last_change[i] = millis();
    }
    if (millis() - sensor_last_change[i] >= sensor_debounce_ms){
       sensor_stable[i] = raw; // Estável pelo tempo mínimo de debounce
    }
  }
}


//------------- FUNÇÃO INICIA TAG -----------//
bool SetupTAG(const int8_t* data, size_t len){
  if (clpiot.writeNfcTag(data, len))
  {
    return true; // Se a TAG estiver formatada, escreve direto
  }
  if (!clpiot.formatNfcTag()) // Formata a TAG
  {
    return false;
  }
  return clpiot.writeNfcTag(data, len); // Escreve após formatar
}

//----------- FUNÇÃO SENSORIAMENTO -------------//
bool Sensoring() {
  // Só grava e ativa o selo se a leitura for em nível alto
  if (Sensor_lock[0] == false && sensor_stable[0] == ACTIVE_METHOD) {
    Sensor[0] = 1;
    Sensor_lock[0] = true;
    LigaLED(LED[0]);
  }
  if (Sensor_lock[1] == false && sensor_stable[1] == ACTIVE_METHOD) {
    Sensor[1] = 1;
    Sensor_lock[1] = true;
    LigaLED(LED[1]);
  }
  if (Sensor_lock[2] == false && sensor_stable[2] == ACTIVE_METHOD) {
    Sensor[2] = 1;
    Sensor_lock[2] = true;
    LigaLED(LED[2]);
  }
  if (Sensor_lock[3] == false && sensor_stable[3] == ACTIVE_METHOD) {
    Sensor[3] = 1;
    Sensor_lock[3] = true;
    LigaLED(LED[3]);
  }
  if (Sensor_lock[4] == false && sensor_stable[4] == ACTIVE_METHOD) {
    Sensor[4] = 1;
    Sensor_lock[4] = true;
    LigaLED(LED[4]);
  }
  return Sensor_lock[4]; // O sensor capacitivo conclui o sensoriamento
}

//------------- FUNÇÃO QUE DESATIVA O SELO DE TODOS OS SENSORES -----------//
void Unlock(){
  for (int i = 0; i < 5; i ++){
    Sensor_lock[i] = false; // Desativa o "selo"
    Sensor[i] = false; // Reseta os valores da leitura
    DesligaLED(LED[i]); // Desativa os LEDs
  }
}

//----------  FUNÇÃO PARA DETERMINAR O TIPO DA PEÇA ----------//
parts Screening() {
  for (int i = 0; i < 6; i++) {
    // Compara os 5 bytes de Sensors com a linha 'i' de PartState
    if (memcmp(Sensor, PartState[i], sizeof(Sensor)) == 0) {
      Ptype = (parts)i; // Atualiza a variável global que registra o tipo da peça
      return (parts)i;  // Retorna a sigla correspondente do enum
    }
  }
// Caso nenhum dos estados válidos seja verdadeiro, o resultado é UK "UNKNOWN" --> Deve ser rejeitado
  Ptype = UK;
  return UK;
}

//------------ FUNÇÃO PARA O MENU -----------//
void Menu() {
  if (Menu_ok == false) {
    Serial.printf("FSM State: %d", FSM_state);
    Serial.println("List of commands:");
    Serial.println("initialize --> Configures the initial state of a TAG");
    Serial.println("read --> Read TAG UID and content");
    Serial.println("write_wrong --> Writes a wrong state vector");
    Menu_ok = true; // Impede que o menu fique repetindo
  }

  while (Serial.available() > 0) {
    char character = (char)Serial.read();

    if (character == '\n') {
      UserInput.trim(); // Remove espaços extras e '\r'

      if (UserInput == "initialize") {
        Serial.println("TAG Initializing ...");
        FSM_state = FSM_initialize;
        TAG_init = false; // Se um initialize anterior foi interrompido (ex.: pelo FC), TAG_init ficava true e a TAG não era gravada
        Menu_ok = false; // Prepara para caso volte ao menu no futuro
        Title = false; // Libera o título
      }
      else if (UserInput == "read") {
        Serial.println("Reading TAG ...");

        while (!clpiot.readNfcTag()){
          clpiot.print(1, "TAG Unavailable", "center");
        }

        Menu_ok = false; // Exibe o menu novamente após ler a TAG
        Title = false;
      }
      else if (UserInput == "write_wrong") {
        // Escreve um vetor de estados incorreto na TAG
        Serial.println("Writing Wrong State ...");
        int8_t decoy[5] = {-1, -1, -1, -1, -1}; // Vetor de estados falsos

        while(!clpiot.writeNfcTag(decoy, 5)){
          clpiot.print(1, "TAG Unavailable", "center");
        }

        while (!clpiot.readNfcTag()){
          clpiot.print(1, "TAG Unavailable", "center");
        }

        Menu_ok = false;
        Title = false;
      }
      else if (UserInput.length() > 0) {
        Serial.println("Invalid input!");
        Title = false;
      }

      UserInput = ""; // Limpa para o próximo comando
    }
    else {
      UserInput += character; // Atribui os caracteres do buffer a string UserInput
    }
  }
}

//------------ FUNÇÃO PARA MONITORAR O SINAL DAS ENTRADAS -------------//
void InputDebug(){
  static unsigned long last = 0; // Último instante que a função executou

  if (millis() - last >= 500){ // Roda a cada 0,5 s sem bloquear
    last = millis();
    bool testF1 = digitalRead(pinF1);
    bool testF2 = digitalRead(pinF2);
    bool testF3 = digitalRead(pinF3);
    bool testin = digitalRead(pinInductive);
    bool testca = digitalRead(pinCapacitive);
    Serial.printf("F1: %d | F2: %d | F3: %d | In: %d | Ca: %d \n", testF1, testF2, testF3, testin, testca);
  }
}

void callback(char* topic, byte* payload, unsigned int length) {
  Serial.print("Message arrived [");
  Serial.print(topic);
  Serial.print("] ");
  String string_payload = "";
  for (int i = 0; i < length; i++) {
    Serial.print((char)payload[i]);
    string_payload += (char)payload[i];
  }
  Serial.println();

  //------------- LÓGICA PARA DISPARO DAS TRANSIÇÕES i -------------//
// No caso do CLP1, nenhum tópico é recebido !
}

void reconnect() {
  // Loop until we're reconnected
  while (!client.connected()) {
    Serial.print("Attempting MQTT connection...");
    // Create a random client ID
    String clientId = "ESP32Client-";
    clientId += String(random(0xffff), HEX);
    // Attempt to connect
    if (client.connect(clientId.c_str())) {
      Serial.println("connected");
      // ... and resubscribe
      // client.subscribe(MQTT_TOPIC_RFID1); // Inscreve no tópico 
    } else {
      Serial.print("failed, rc=");
      Serial.print(client.state());
      Serial.println(" try again in 5 seconds");
      // Wait 5 seconds before retrying
      delay(5000);
    }
  }
}

void setup() {
  // Inicia os pinos de I/O
  pinMode(pinFC, INPUT_METHOD); // Inicia a entrada para a chave fim de curso
  pinMode(pinF1, INPUT_METHOD); // Inicia a entrada para o sensor F1
  pinMode(pinF2, INPUT_METHOD); // Inicia a entrada para o sensor F2
  pinMode(pinF3, INPUT_METHOD); // Inicia a entrada para o sensor F3
  pinMode(pinInductive, INPUT_METHOD); // Inicia a entrada para o sensor indutivo
  pinMode(pinCapacitive, INPUT_METHOD); // Inicia a entrada para o sensor capacitivo
  // Inicia a comunicação serial (com o PC)
  Serial.begin(115200);

  // Inicia os periféricos do CLP
  String CLP_name = CLP_NAME;
  clpiot.begin(CLP_name);
  
  // Loop que conecta o ESP32 ao WiFi
  do {
    // O USUÁRIO DEVE ESCOLHER UMA DAS TRÊS FORMAS DE CONEXÃO
    // ewifi.setWiFi("eduroam", WPA2_AUTH_PEAP, "anonymous@ufu.br", "YOUR_USER_NAME@ufu.br", "PASSWORD");
    // ewifi.setWiFi("UFU-Institucional", WPA2_AUTH_PEAP, "anonymous@ufu.br", "YOUR_USER_NAME@ufu.br", "PASSWORD");
    ewifi.setWiFi("UserID", "PASSWORD");
    ewifi.connect();
  } while(ewifi.status() != WL_CONNECTED);

  // Conecta com o broker
  client.setServer(mqtt_server, mqtt_port);
  client.setCallback(callback); // Configura a rotina de recebimento de pacotes do Broker para que estes sejam argumentos da função "callback"
  // Essa lógica também permite que as açoes ocorram somente quando qua pacotes novos dos tópicos inscritos
}

void loop() {
  //---------------- CONEXÃO ----------------//
  if (!client.connected()) {
    reconnect();
  }
  client.loop();

  //------------------ ANÁLISE DOS SINAIS (TESTE) ---------------------//
  // InputDebug(); // O spam causa problemas na leitura dos comandos

  //-------------- MENU ----------------//
  Menu();

  //------------ INPUT COM DEBOUNCE DOS SENSORES ----------//
  SensorsDebounce();

  //------------ CHAVE FIM DE CURSO ------------//
  ButtonPress(); // Monitora a chave FC para o caso de haver alguma rejeição

  //----------------------------------------------------------------//
  //------------------ MÁQUINA DE ESTADOS FINITA -------------------//
  //----------------------------------------------------------------//
  switch (FSM_state) {
  //---------- INICIALIZAÇÃO DA TAG ---------//
  // Grava o estado P0 (produto de T0) e publica no tópico "RFID1"
    case FSM_initialize: {
      if (!Title){
        Serial.println("FSM_initialize\n");
        clpiot.print(0, "FSM_initialize", "center");
        clpiot.print(1, " ", "center");
        Title = true;
      }

      // Antes, o SetupTAG() era chamado a cada loop (regravando a TAG) e, depois da 1ª gravação,
      // o else bloqueava o estado para sempre (TAG_init já era true), então a leitura nunca era executada.
      // Agora só grava se ainda não gravou; depois disso segue para a leitura.
      if (TAG_init == false){
        if (SetupTAG(in8_init_state, 5) == true){
          clpiot.print(1, "TAG initiated", "center");
          delay(500);
          TAG_init = true;
        }
        else{
          Serial.print("Couldn't initialize the TAG !\n");
          clpiot.print(1, "Error !", "center");
          break;
        }
      }

        // Lê e escreve na tela o vetor atual na TAG
        if ((clpiot.readNfcTag() == true) && TAG_init == true) {
          String buff_id = clpiot.getTagID();
          const int8_t* buff_data = clpiot.getTagData();
          size_t len = clpiot.getTagDataLen();

          // Só avança se o que foi lido é o estado inicial; senão grava de novo no próximo loop
          if (len != 5 || memcmp(buff_data, in8_init_state, 5) != 0) {
            Serial.println("TAG verification failed, writing again\n");
            TAG_init = false;
            break;
          }

          if (buff_data != nullptr) {
            // Monta o vetor de estado em formato de texto
            String texto_vetor = "[";
            for (int i = 0; i < len; i++) {
              texto_vetor += String(buff_data[i]);
              if (i < (len - 1)) {
                texto_vetor += ",";
              }
            }
            texto_vetor += "]";

            // Publica o vetor de estado como uma string
            client.publish(MQTT_TOPIC_RFID1, texto_vetor.c_str()); // .c_str() retorna um ponteiro (const char*) para o texto do objeto String xx
            // Também inclui um terminador '\0'

            client.publish(MQTT_TOPIC_RFID1, (const uint8_t*)buff_data, len); // Publica o vetor de estados em bytes brutos
            // Precisa de type casting porque a biblioteca foi feita para receber um ponteiro uint8_t (sem sinal)

            client.publish(MQTT_TOPIC_XC, "SEPARATING"); // Publica para o aplicativo

            clpiot.print(1, texto_vetor, "center");
          }
          
          TAG_init = false; // Desbloqueia a trava
          FSM_state = FSM_sensoring; // Retorna ao sensoriamento apenas se tudo der certo
          Title = false; // Libera o próximo título
        }
    break;
    }

  //--------- SENSORIAMENTO ---------//
    case FSM_sensoring: {
      if (!Title){
        Serial.println("FSM_sensoring\n");
        clpiot.print(0, "FSM_sensoring", "center");
        clpiot.print(1, " ", "center");
        Title = true;
      }
      // Executa o sensoriamento
      // Uma classificação por peça: com part_in_sensors = true o Sensoring() nem é chamado
      if (part_in_sensors == false && Sensoring()){ // Só é verdade quando o sensor capacitivo é ativado
        Ptype = Screening(); // Define que peça é
        client.publish(MQTT_TOPIC_PTYPE, PartNames[Ptype]); // Envia o tipo da peça no tópico "PTYPE"
        Serial.printf("Part Type: %s \n", PartNames[Ptype]);
        clpiot.print(1, PartNames[Ptype], "center");
        
        // O Unlock() não é mais chamado aqui: com o capacitivo ainda ativo (a peça ainda está sob ele), ele travaria
        // de novo no loop seguinte, e como os outros sensores já estão livres o Screening() daria UK, publicado várias vezes
        part_in_sensors = true;
        ul_sensors_free_since = millis();
      }
      else if (part_in_sensors == true){
        // O capacitivo ativa em LOW. Em HIGH por 150 ms = a peça terminou de passar por ele
        bool sensors_free = (sensor_stable[4] != ACTIVE_METHOD); // Os outros sensores já foram passados quando o capacitivo ativa
        if (!sensors_free){
          ul_sensors_free_since = millis(); // Ainda há sensor ativo: reinicia a contagem
        }
        else if (millis() - ul_sensors_free_since >= 150){
          Unlock(); // Libera todos os selos
          part_in_sensors = false;
        }
      }
      
      break;
    }

  //----------- REJEIÇÃO ------------//
  // Dispara a transição T4 e grava o estado P4
    case FSM_rejection: {
      if (!Title){
        Serial.print("FSM_rejection\n");
        clpiot.print(0, "FSM_rejection", "center");
        clpiot.print(1, " ", "center");
        Title = true;
      }

      if (clpiot.readNfcTag()){
        const char* tagID = clpiot.getTagID();
        const int8_t* tagData = clpiot.getTagData();
        size_t len = clpiot.getTagDataLen();

        if (tagData != nullptr && len == 5){
          int8_t buff[5] = {0, 0, 0, 0, 0}; // Buffer para os calculos
          String S_buff = "[";

          // Compara o estado da TAG | Se for diferente do estado adequado (P0), dispara uma exceção
          // Quando esse bloco "if..." está ativo, não será computado o vetor final
          if (memcmp(tagData, in8_init_state, 5) != 0){
            for (int i = 0; i < len; i ++){
              S_buff += String(tagData[i]);
              if (i < len - 1) S_buff += ",";
            }
            S_buff += "]";

            Serial.println("Exception Detected: ");
            Serial.print(S_buff);
            Serial.print("\n");
            clpiot.print(0, "Exception", "center");
            clpiot.print(1, S_buff, "center");

            client.publish(MQTT_TOPIC_RFID1, S_buff.c_str()); // Publica o vetor de estados da exceção como string
            client.publish(MQTT_TOPIC_RFID1, (const uint8_t*)tagData, len); // Publica o vetor de estados da exceção como bytes
            client.publish(MQTT_TOPIC_RFID1, "EXCEPTION"); // Publica a exceção
            client.publish(MQTT_TOPIC_XC, "EXCEPTION"); // Publica para o aplicativo

            FSM_state = FSM_sensoring; // Volta ao sensoriamento
            Title = false;
            break;
          }

          for (int i = 0; i < len; i ++){
            buff[i] = tagData[i] + in8_A[3][i]; // Calcula o vetor de estados P4
            S_buff += String(buff[i]);
            if (i < len - 1) S_buff += ",";
          }
          S_buff += "]";

          // e a TAG ficava com o estado antigo. Agora, se falhar, relê e tenta de novo no próximo loop.
          if (clpiot.writeNfcTag(buff, len)){
            client.publish(MQTT_TOPIC_RFID1, (const uint8_t*)buff, len); // Publica o vetor de estados P4 (bytes)
            client.publish(MQTT_TOPIC_RFID1, S_buff.c_str()); // Publica P4 como texto
            client.publish(MQTT_TOPIC_XC, "NO_ERROR"); // Publica para o aplicativo

            Serial.println("Part Rejected !\n");
            Serial.print(S_buff);
            Serial.print("\n");
            clpiot.print(1, S_buff, "center");

            FSM_state = FSM_sensoring;
            Title = false;
          }
        }
      }
      break;
    }
  }
}

