#include "EWiFi.h"
#include <PubSubClient.h>

/** CREATING A OBJECT OF EWiFi
 * This object can be configured with diferent types, a local WiFi or a enterprise WiFi:
 *   Local WiFi:
 *     EWiFi(const char* ssid, const char* password)
 *     EWiFi(const String& ssid, const String& password)
 *   Enterprise WiFi:
 *     EWiFi(const char* ssid, wpa2_auth_method_t method, const char* identity, const char* username, const char* password)
 *     EWiFi(const String& ssid, wpa2_auth_method_t method, const String& identity, const String& username, const String& password)
 * Obs.: It's not necessary to fill the parameters identity, username and password.
*/
EWiFi wifista("eduroam", WPA2_AUTH_PEAP, "anonymous@ufu.br", "alisson.vasconcelos@ufu.br", "GZvFtM@e5hQ2HyL");

/* DECLARATION OF MQTT SERVER VARIABLES */
const char* mqttserver = "test.mosquitto.org";
const uint16_t mqttport = 1883;
void callback(char* topic, byte* payload, unsigned int length);

/* DECLARATION OF TOPICS VARIABLES */
const char* topsenIN = "/teste/alisson";

/* DECLARATION OF A CLASS VARIABLE */
WiFiClient espClient;
PubSubClient MQTT(mqttserver, mqttport, callback, espClient);
TaskHandle_t Task1;

/* DEFINITION OF A CONSTANT VARIABLES */
#define MSG_BUFFER_SIZE (24)

/* DECLARATION OF GLOBAL VARIABLES */
int teste = 0;
char msg[MSG_BUFFER_SIZE];

/* DECLARATION OF FUNCTIONS WITH DEAFULT INPUT VALUES */
void conectarMQTT(int num=30);

/* SETUP FUNCTION FOR SETUP THE PROGRAM INITIALIZATION */
void setup() {
  Serial.begin(115200);
  delay(1000);
  
  /** START THE CONNECTION TO WIFI
   * This call start the method connect that try to connect to the WiFi.
   * Command:
   *   connect(uint8_t timeout, unsigned long start):
   * Obs.: The default value for timeout and start is 30 and millis().
  */
  if(!wifista.connect()) {
    Serial.println("\n\nConnection error, trying a new ssid set.\n");
    wifista.resetwifi("TROJANUBL", "CABRAL12");
    wifista.connect();
  }

  /** PRINT THE WIFICONFIG INFORMATION
   * This call start the method print that print the connection config.
   * Command:
   *   print(wifi_print_t print_type, int size):
   *     print_type:
   *       WIFI_PRINT_NULL;
   *       WIFI_PRINT_SSID;
   *       WIFI_PRINT_GATEWAY;
   *       WIFI_PRINT_IP;
   *       WIFI_PRINT_MAC;
   *       WIFI_PRINT_FULL
   * 
   * Obs.: The default value for print_type and size is WIFI_PRINT_FULL and 49.
  */
  // wifista.print();

  // Setup a Task using the free core of ESP32
  int CORE_ID = int(!xPortGetCoreID());
  xTaskCreatePinnedToCore(
    Task1code, // Task function
    "Task1",   // Name of the Task to atach
    100000,     // Size to alocated to Task (Word or Byte)
    NULL,      // Task argument to be passed (void*)
    0,         // Priority of the Task [0 a 25]
    &Task1,    // Task ID
    CORE_ID);  // Task core ID (0 ou 1)
  delay(500);
}

/* TASK FUNCTION USING FREE CORE OF ESP32 */
void Task1code(void* pvParameters) {
  Serial.print("Conexões MQTT rodando no nucleo ");
  Serial.println(xPortGetCoreID());

  for (;;) {
    if (msg != "") {
      if (!MQTT.connected()) conectarMQTT();

      MQTT.loop();
    }
  }
}

/* LOOP FUNCTION TO RUNNING PROGRAM */
void loop() {
  int teste = random(5)%5;
  delay(10);

  switch (teste) {
    case 0:
      snprintf (msg, MSG_BUFFER_SIZE, "Peça Pequena");
      break;
    case 1:
      snprintf (msg, MSG_BUFFER_SIZE, "Peça Média");
      break;
    case 2:
      snprintf (msg, MSG_BUFFER_SIZE, "Peça Grande");
      break;
    case 3:
      snprintf (msg, MSG_BUFFER_SIZE, "Peça Pequena Metálica");
      break;
    case 4:
      snprintf (msg, MSG_BUFFER_SIZE, "Peça Pequena Metálica");
      break;
  }
  
  MQTT.publish(topsenIN, msg, 2);

  delay(5000);
}

/* CALLBACK FUNCTION FOR SUBSCRIBE TOPICS */
void callback(char* topic, byte* payload, unsigned int length) {
  String texto = "";
  for (int i = 0; i < length; i++) texto += (char)payload[i];

  if (String(msg) != texto && String(msg) != "") MQTT.publish(topsenIN, msg, 2);
  else if (String(msg) != "") snprintf (msg, MSG_BUFFER_SIZE, "");
}

/* MQTT FUNCTION FOR CONECT TO SERVER */
void conectarMQTT(int num) {
  char esp_id[num];

  snprintf(esp_id, num, "ESP32-IN-%s", wifista.getIP(WIFI_IPv4));
  // printf("%s\n", esp_id);
  while (!MQTT.connected())
    if (MQTT.connect(esp_id)) MQTT.subscribe(topsenIN);
}