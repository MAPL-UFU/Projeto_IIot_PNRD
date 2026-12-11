#include <Arduino.h>
#include <EWiFi.h>          // Biblioteca EWiFi
#include <PubSubClient.h>  // Biblioteca PubSubClient para conexão MQTT
#include "CLP_IoT.h"

#define CLP_NAME "CLPIoT 2" // Nome do CLP

//---------- PINOS PARA OS SENSORES -----------//
#define pinFC 25 // Pino para a chave FC --> LED6
#define pinCi 23 // Pino para acionar cilindro --> LED7


//--------- MÉTODO DE INPUT ---------//
#define INPUT_METHOD INPUT_PULLUP // Método de input
#define ACTIVE_METHOD LOW // Estado em que os sinais de entrada estão ativos

//-------------- TÓPICOS MQTT -------------//
#define MQTT_TOPIC_RFID1 "RFID1" // Tópico para receber o vetores de estado do "CLPIoT_1" --> Recebe P0
#define MQTT_TOPIC_PTYPE "PTYPE" // Tópico para receber o tipo da peça
#define MQTT_TOPIC_XC "xc243/eventos" // Tópico para eventos para o aplicativo

#define MQTT_TOPIC_PED "Ped1" // Tópico para receber os pedidos
#define MQTT_TOPIC_RFID "RFID2" // Tópico para enviar os vetores de estado do "CLPIoT_2" -- Envia P1

#define Transition_i 0 // Transição associada ao CLPi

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


//---------------- VARIÁVEIS DA PNRD -------------------//
int8_t in8_init_state[5] = {1, 0, 0, 0, 0}; // Estado inicial da rede de petri --> Significa que há peça disponível

// Matriz de Incidência (Não Transposta)
int8_t in8_A[4][5] = {
  {-1, 1, 0, 0, 0}, // T1: Transição para o cilindro A
  {-1, 0, 1, 0, 0}, // T2: Transição para o cilindro B
  {-1, 0, 0, 1, 0}, // T3: Transição para o cilindro C
  {-1, 0, 0, 0, 1}, // T4: Transição para o rejeito
};

//----------- ESTADOS DA FSM ----------//
typedef enum{
  FSM_waiting,    // Aguarda o pedido
  FSM_processing  // Processa o pedido
} FSM_states;

FSM_states FSM_state = FSM_waiting;

//----------- VARIÁVEIS DA FSM -----------//
bool Title = false; // Trava para não poluir o monitor e o display com os títulos dos estados da FSM

//----------- VARIÁVEIS DO PEDIDO ----------//
char** request = nullptr; // Vetor de strings (vetor de ponteiros) que garda a pedido | Cada pedido é uma sigla (PM, MM, GM, PN, MN, GN)
uint16_t Nparts = 0; // Número de peças do pedido

int8_t P0[5] = {0, 0, 0, 0, 0}; // Armazena o estado P0 redebido do RFID1
bool P0_up_to_date = false; // Registra se o vetor P0 é atual

bool State_P0 = false; // Registra se o estado P0 está de acordo para o disparo de Ti

char Ptype[3] = "UK"; // Armazena o tipo da peça que está na esteira + "\0"
bool Ptype_up_to_date = false; // Registra se o tipo da peça recebido via MQTT é mais recente

bool fc_pressed = false; // Memória da chave FC
bool fc_lock = false; // Selo para a chave FC


//----------------------------------------------------------------------------------------------------------------------------//
//----------------------------------------------------------------------------------------------------------------------------//
//----------------------------------------------------------------------------------------------------------------------------//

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
        if (fc_lock == false){
          fc_pressed = true; // Aciona a variável da chave FC
          fc_lock = true; // Ativa o selo
          clpiot.WriteLED(LED6, HIGH); // Liga o LED
          return true;
        }
      }
    }
  }
  return false;
}

//--------------- FUNÇÃO PARA ADICIONAR UM PEDIDO A LISTA ---------------//
// Acrescenta um pedido ao FINAL da fila. Retorna false se faltou memória (a fila antiga fica intacta)
bool RequestPush(const char* order){
  // char* copy = (char*)malloc(strlen(order) + 1); // +1 para o '\0'
  // if (copy != nullptr) strcpy(copy, order);      // copia os caracteres
  char* copy = strdup(order); // Cópia própria (o buffer do MQTT é reutilizado a cada mensagem, perdendo o valor anterior)
  if (copy == nullptr) {
    return false; // Se não há pedido algum, encerra a função
  }

  // Cresce uma posição. Com request == nullptr (trecho anterior) o realloc funciona como malloc
  char** grown = (char**)realloc(request, (Nparts + 1) * sizeof(char*));
  // Aloca na heap um vetor maior com (Nparts+1) --> Adiciona uma string a lista

  if (grown == nullptr){ // Se request apontar para "nullptr", request nunca foi criado (além da declaração global) e não há nenhum pedido
    free(copy); // Libera a cópia que nesse caso é inútil
    return false;
  }

  request = grown; // O vetor de ponteiros ** de tamanho (Nparts + 1) se torna o novo request
  request[Nparts] = copy; // Entra logo depois do último pedido pendente | Funciona porque o índice inicia em 0, logo não requer [Nparts+1]
  Nparts++; // Atualiza o número de pedidos
  return true;
}

//--------- FUNÇÃO PARA REMOVER O PEDIDO MAIS ANTIGO ---------//
// Remove o pedido mais antigo (índice 0) e atualiza o vetor de ponteiros
void RequestPop(){
  if (Nparts == 0) {
    return; // Se não há nada para remover, encerra a operação
  }

  free(request[0]); // Libera a string do pedido processado ([0] é o pedido mais antigo)
  Nparts--; // Decrementa o total de pedidos

  if (Nparts == 0){
    free(request);    // Fila vazia: libera o vetor
    request = nullptr; // Retorna o ponteiro de request para o estado original na declaração global
    return;
  }

  // void *memmove(void *dest, const void *src, size_t n);
  // dest = ponteiro para o destino onde os dados serão copiados
  // src = ponteiro para a origem dos dados (não é modificado, exceto se dest apontar para a mesma área
  // n = quantidade de bytes a serem copiados
  // return = devolve o ponteiro dest
  memmove(request, request + 1, Nparts * sizeof(char*)); // Desloca os pedidos restantes para o início do vetor (índices menores)
  char** shrunk = (char**)realloc(request, Nparts * sizeof(char*)); // Aloca um vetor menor (se falhar, mantém o maior)

  if (shrunk != nullptr) {
    request = shrunk;
  }
}


void callback(char* topic, byte* payload, unsigned int length) {
  String msg = "";
  for (unsigned int i = 0; i < length; i++){
   msg += (char)payload[i];
  }
  msg.trim(); // Remove espaços e quebras de linha

  Serial.print("Message arrived [");
  Serial.print(topic);
  Serial.print("] ");
  Serial.println(msg);

  //------------- ARMAZENAMENTO DO PEDIDO -------------//
  if (strcmp(topic, MQTT_TOPIC_PED) == 0 && msg.length() > 0){
    if (RequestPush(msg.c_str())){
      Serial.printf("Order queued (%u pending)\n", Nparts);
    }
    else{
      Serial.println("Out of memory: Order discarded !\n");
    }
  }

  //------------- ARMAZENAMENTO DO ESTADO P0 ------------//
  if (strcmp(topic, MQTT_TOPIC_RFID1) == 0 && length == 5){
    for (int i = 0; i < length; i++){
      P0[i] = payload[i]; // Armazena o vetor de estados P0
    }
    P0_up_to_date = true; // Registra que P0 é o último lido (atual)
    Serial.printf("P0: [%d, %d, %d, %d, %d]\n", P0[0], P0[1], P0[2], P0[3], P0[4]);
  }

  //----------- ARMAZENAMENTO DO TIPO DA PEÇA ------------//
  if (strcmp(topic, MQTT_TOPIC_PTYPE) == 0 && length == 2){
    Ptype[0] = (char)payload[0];
    Ptype[1] = (char)payload[1];
    Ptype[2] = '\0'; // Terminador
    Ptype_up_to_date = true; // Registra que Ptype é o último lido (atual)
    Serial.printf("Part Type: %s \n", Ptype);
  }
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
      client.subscribe(MQTT_TOPIC_RFID1); // Inscreve no tópico RFID1
      client.subscribe(MQTT_TOPIC_PTYPE); // Inscreve no tópico PTYPE
      client.subscribe(MQTT_TOPIC_PED); // Inscreve no tópico Pedi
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
  pinMode(pinCi, OUTPUT); // Inicia a saída para acionar o cilindro
  digitalWrite(pinCi, LOW); // Garante o cilindro desativado na partida
  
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
    ewifi.setWiFi("WiFi ID", "PASSWORD");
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


  //------------ CHAVE FIM DE CURSO ------------//
  ButtonPress();

  //----------------------------------------------------------------//
  //------------------ MÁQUINA DE ESTADOS FINITA -------------------//
  //----------------------------------------------------------------//
  switch (FSM_state)
{
  //------- ESPERA PELO PEDIDO --------//
  case FSM_waiting: {
    if (Title == false){
      Serial.println("FSM_waiting");
      clpiot.print(0, "FSM_waiting", "center");
      clpiot.print(1, " ", "center");
      Title = true;
    }

    // Descarta acionamentos da chave FC feitos fora do processamento (senão o próximo pedido seria concluído sozinho)
    fc_pressed = false;
    fc_lock = false;

    if (Nparts > 0){ // Há pedido pendente
      FSM_state = FSM_processing;
      Title = false;
    }
    break;
  }
  
  //-------- PROCEÇA O PEDIDO --------//
  case FSM_processing: {
    if (Title == false){
      Serial.println("FSM_processing");
      clpiot.print(0, "FSM_processing", "center");
      clpiot.print(1, " ", "center");
      Title = true;
    }

    // Sem pedido pendente não há o que processar (e request seria nullptr)
    if (Nparts == 0){
      FSM_state = FSM_waiting;
      Title = false;
      break;
    }

    //----- AVALIA O ESTADO DA RFID1 E O TIPO DA PEÇA -----//
    // Compara os 5 bytes e se o vetor de estados P0 é atual
    if (memcmp(P0, in8_init_state, 5) == 0 && P0_up_to_date == true){
      // Avalia se o estado P0 é adequado e atualizado

      //------- AVALIA SE A PEÇA ATENDE AO PEDIDO -------//
      // strcmp devolve 0 quando as strings são IGUAIS. Também checa se a peça que está no sistema é atual
      if (strcmp(Ptype, request[0]) == 0 && Ptype_up_to_date == true && fc_pressed == false){
        digitalWrite(pinCi, HIGH); // Ativa o cilindro
        clpiot.WriteLED(LED12, HIGH);
      }
    }

    if (fc_pressed){
      // Se o botão FC for pressionado, o processamento do pedido é concluído
      digitalWrite(pinCi, LOW); // Desativa o cilindro
      clpiot.WriteLED(LED12, LOW);

      //------- ATUALIZA A TAG + ENVIA O ESTADO VIA MQTT -------//
      if (clpiot.readNfcTag()){
        const char* tagID = clpiot.getTagID();
        const int8_t* tagData = clpiot.getTagData();
        size_t len = clpiot.getTagDataLen();

        if (tagData != nullptr && len == 5){
          int8_t buff[5] = {0, 0, 0, 0, 0}; // Buffer para os cálculos
          String S_buff = "[";

          // Compara o estado da TAG | Se for diferente do estado adequado (P0), dispara uma exceção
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

            client.publish(MQTT_TOPIC_RFID, S_buff.c_str()); // Publica o vetor de estados da exceção como string
            client.publish(MQTT_TOPIC_RFID, (const uint8_t*)tagData, len); // Publica o vetor de estados da exceção como bytes
            client.publish(MQTT_TOPIC_RFID, "EXCEPTION"); // Publica a exceção
            client.publish(MQTT_TOPIC_XC, "EXCEPTION"); // Publica para o aplicativo

            P0_up_to_date = false;
            Ptype_up_to_date = false;

            FSM_state = FSM_waiting;
            Title = false;

            // Libera o selo da chave FC
            fc_lock = false;
            fc_pressed = false;
            clpiot.WriteLED(LED7, LOW);

            break;
          }

          for (int i = 0; i < len; i++){
            buff[i] = tagData[i] + in8_A[Transition_i][i];
            S_buff += String(buff[i]);

            if (i <(len - 1)){
              S_buff += ",";
            }
          }
          S_buff += "]";

          if (clpiot.writeNfcTag(buff, len)){
            client.publish(MQTT_TOPIC_RFID, (const uint8_t*)buff, len); // Publica o vetor de estados Pi (bytes)
            client.publish(MQTT_TOPIC_RFID, S_buff.c_str()); // Publica Pi como texto
            client.publish(MQTT_TOPIC_XC, "NO_ERROR"); // Publica para o aplicativo

            Serial.printf("Request processed: %s | ", request[0]);
            Serial.println(S_buff);
            clpiot.print(0, "Processed !", "center");
            clpiot.print(1, S_buff, "center");

            //------- MODIFICA O VETOR DE PEDIDOS --------//
            // Só remove o pedido se a TAG foi realmente atualizada (senão o pedido era perdido a cada tentativa falha)
            RequestPop();
            P0_up_to_date = false;    // Os dados recebidos valiam para esta peça, não para a próxima
            Ptype_up_to_date = false;

            FSM_state = FSM_waiting;
            Title = false;

            // Libera o selo da chave FC
            fc_lock = false;
            fc_pressed = false;
            clpiot.WriteLED(LED7, LOW);
          }
        }
      }
      // Se a leitura/escrita da TAG falhar, fc_pressed continua true e tenta de novo no próximo ciclo
    }
    break;
  }
  }
}
