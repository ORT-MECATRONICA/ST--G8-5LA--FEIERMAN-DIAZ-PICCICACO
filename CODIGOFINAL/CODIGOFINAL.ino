// G8 - NAIARA CAMILA DIAZ - SOL MEITAL FEIERMAL - JUAN BAUTISTA PICCICCACO //

#include <WiFi.h>
#include <WiFiManager.h>
#include <WiFiClientSecure.h>
#include <UniversalTelegramBot.h>
#include <ArduinoJson.h>
#include <PubSubClient.h>
#include <HTTPClient.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <Adafruit_Sensor.h>
#include <Adafruit_BMP280.h>
#include <Preferences.h>
#include "time.h"

// PINES (SEGUN ESQUEMATICO)
#define POTE 34     // POTENCIOMETRO EN JP2 (SENSOR DE GAS)
#define LDR 35      // FOTORESISTENCIA
#define OPTO 32     // OPTOACOPLADOR (LOW = ACTIVO)
#define LEDNOR 18   // LED: NORMAL
#define LEDALE 17   // LED: ALERTA (1 SENSOR SUPERA EL UMBRAL)
#define LEDPEL 16   // LED: PELIGRO (2 O MAS SENSORES SUPERAN EL UMBRAL)
#define RELE 4      // RELE (SE ACTIVA CON CUALQUIER ALARMA)
#define BOTMENU 33  // ENTRA AL MENU / EN EL MENU: MANTENER 5 SEG GUARDA, TOQUE CORTO SALE SIN GUARDAR
#define BOTSUM 25   // + (SUBE EL VALOR)
#define BOTREST 27  // - (BAJA EL VALOR)
#define BOTSIG 19   // SIGUIENTE PARAMETRO
#define BOTPANT 26  // CAMBIA DE PANTALLA
#define I2C_SDA 21
#define I2C_SCL 22

// SENSOR DE CORRIENTE (WCMCU-226)
#define INADIR 0x40  // DIRECCION I2C DEL MODULO
#define RSHUNT 0.1   // RESISTENCIA SHUNT DEL MODULO (R100 = 0.1 OHM)

// TELEGRAM
#define BOTtoken "8616810216:AAGs7ZPLdKkjct-NKZVhiZ3x2N3RhVX1sBk"  // TOKEN DEL ROBOT QUE NOS DA BOTFATHER
#define CHAT_ID "8995740688"                                       // ID DE EL Q VA A CHATEAR (NAI)

// MQTT (EMQX CLOUD SSL/TLS) - CODIGO DEL PROFE
const uint8_t name_device = 118;  //// device numero de grupo 5A 11x / 5B 12x / 5C 13x  <-- CONFIRMAR
#define MQTT_HOST "sa11b75f.ala.us-east-1.emqxsl.com"
#define MQTT_PORT 8883
#define MQTT_USERNAME "esp32"
#define MQTT_PASSWORD "mirko15"
#define MQTT_PUB "/esp32/datos_sensores"

// FIREBASE (REALTIME DATABASE)
#define FB_URL "https://tp-st-28-default-rtdb.firebaseio.com/G5.json"  // CADA ENVIO SE GUARDA EN /G5

// WIFIMANAGER (RED QUE CREA EL ESP PARA CONFIGURAR EL WIFI)
#define AP_NOMBRE "ESP32-G5"
#define AP_CLAVE "estacion5"  // MINIMO 8 CARACTERES

// HORA
const char* ntpServer = "south-america.pool.ntp.org";

WiFiClientSecure client;                     // fijo (TELEGRAM)
UniversalTelegramBot bot(BOTtoken, client);  // fijo
WiFiClientSecure espClient;                  // MQTT (DEL PROFE)
PubSubClient mqttClient(espClient);
WiFiClientSecure clientFB;  // FIREBASE
WiFiManager wm;

LiquidCrystal_I2C lcd(0x27, 16, 2);  // SI NO MUESTRA NADA PROBAR CON 0x3F
Adafruit_BMP280 bmp;                 // SENTEMP (TEMPERATURA Y PRESION)
Preferences prefs;                   // EEPROM

TaskHandle_t TELEGRAM;
TaskHandle_t LOP;

// FUNCIONES
void FUNTEL(void* pvParameters);
void FUNLOP(void* pvParameters);
void Muestrear();
float Valor(int i);
float LeerCorriente();
void connectToMqtt();
void fun_envio_mqtt();
void fun_saca();
void fun_entra();
void SubirFirebase();
String TextoEstado();
void LineaLCD(int fila, String txt);
void Pant1();
void Pant2();
void Pant3();
void PantConf();

// VALORES DE LOS SENSORES
float temp = 0;
float pres = 0;  // PRESION EN hPa
float luz = 0;
float gas = 0;
float corr = 0;
bool opto = false;
char FECHA[20] = "SIN HORA";  // FECHA Y HORA DE LA MUESTRA
struct tm HORA;

// SENSORES: 0 TEMP - 1 PRESION - 2 LUZ - 3 GAS - 4 CORRIENTE
const int CANT = 5;
const int DECI[CANT] = { 1, 1, 0, 0, 1 };  // DECIMALES DE CADA VALOR
const char* NOMBRE[CANT] = { "TEMPERATURA", "PRESION", "LUZ", "GAS", "CORRIENTE" };
const char* UNIDAD[CANT] = { "C", "hPa", "%", "%", "mA" };
bool ALARMA[CANT] = { false, false, false, false, false };

// ESTADO DEL AMBIENTE
const int NORMAL = 0;
const int ALERTA = 1;
const int PELIGRO = 2;
const char* ESTTXT[3] = { "NORMAL", "ALERTA", "PELIGRO" };
int ESTADO = NORMAL;
bool hayAlarma = false;

// CONFIGURACION (SE GUARDA EN EEPROM): 0 A 4 UMBRALES - 5 GMT - 6 INTERVALO MQTT
const int NCONF = 7;
const int IGMT = 5;
const int IINT = 6;
int CONFIG[NCONF] = { 30, 1030, 80, 50, 500, -3, 30 };  // VALORES POR DEFECTO
const int PASO[NCONF] = { 1, 1, 1, 1, 10, 1, 5 };
const int MINIMO[NCONF] = { 0, 0, 0, 0, 0, -12, 5 };
const int MAXIMO[NCONF] = { 85, 1100, 100, 100, 3000, 14, 3600 };
const char* CNOMBRE[NCONF] = { "UMB TEMP", "UMB PRESION", "UMB LUZ", "UMB GAS", "UMB CORRIENTE", "OFFSET GMT", "INTERVALO MQTT" };
const char* CUNIDAD[NCONF] = { "C", "hPa", "%", "%", "mA", "h", "seg" };
const char* CLAVE[NCONF] = { "umbTemp", "umbPres", "umbLuz", "umbGas", "umbCorr", "gmt", "intMqtt" };  // NOMBRES EN LA EEPROM
int PARAM = 0;  // PARAMETRO QUE SE ESTA EDITANDO

// COLA DE DATOS PARA MQTT (CODIGO DEL PROFE)
unsigned long now = millis();
unsigned long lastMeasure1 = 0;
unsigned long lastMeasure2 = 0;
const unsigned long interval_leeo = 60000;  // Intervalo de lectura de datos y guardado en la cola
long unsigned int timestamp;
int indice_entra = 0;
int indice_saca = 0;
bool flag_vacio = 1;
char mqtt_payload[150];

typedef struct
{
  long time;
  float T1;     /// temp en grados
  float P1;     /// presion en hPa
  float luz;    /// valor entre 0 y 100. si hay luz es cercano al 100
  float G1;     /// valor gas entre 0 y 100
  float cor;    /// corriente en mA
  bool pre;     /// presencia (NO TENEMOS SENSOR, VA SIEMPRE 0)
  bool oct;     /// optoacoplador 1 activo 0 no activo
  bool Alarma;  // si se supera un umbral
} estructura;

const int valor_max_struct = 1000;          /// valor vector de struct
estructura datos_struct[valor_max_struct];  /// Guardo valores hasta que lo pueda enviar
estructura aux2;

// DEFINICION DE LOS ESTADOS
const int P1 = 1;    // PANTALLA TEMP Y PRESION
const int P2 = 2;    // PANTALLA LUZ, GAS Y CORRIENTE
const int P3 = 3;    // PANTALLA HORA, OPTO Y ESTADO
const int E1 = 4;    // ESPERA SOLTAR (CAMBIO DE PANTALLA)
const int E2 = 5;    // ESPERA SOLTAR (ENTRA AL MENU)
const int E3 = 6;    // ESPERA SOLTAR (SALE DEL MENU)
const int CONF = 7;  // MENU DE CONFIGURACION
const int SUM = 8;
const int REST = 9;
const int EMA = 10;
const int EME = 11;
const int SIG = 12;
const int GUAR = 13;  // MANTENIENDO BOTMENU PARA GUARDAR

int P = P1;
int PSIG = P1;  // PANTALLA A LA QUE PASA DESPUES DE E1
unsigned long TIEMP = 0;
unsigned long TMUESTRA = 0;
unsigned long TPANT = 0;


void setup() {
  Serial.begin(9600);

  // INICIACION
  pinMode(LEDNOR, OUTPUT);
  pinMode(LEDALE, OUTPUT);
  pinMode(LEDPEL, OUTPUT);
  pinMode(RELE, OUTPUT);
  pinMode(OPTO, INPUT);           // TIENE PULL-UP DE 10K EN LA PLACA
  pinMode(BOTMENU, INPUT_PULLUP);  // LOS PULSADORES VAN A GND, USAMOS LA PULL-UP INTERNA
  pinMode(BOTSUM, INPUT_PULLUP);
  pinMode(BOTREST, INPUT_PULLUP);
  pinMode(BOTSIG, INPUT_PULLUP);
  pinMode(BOTPANT, INPUT_PULLUP);
  analogReadResolution(12);  // 0 A 4095

  Wire.begin(I2C_SDA, I2C_SCL);
  lcd.init();
  lcd.backlight();
  LineaLCD(0, "ESTACION G5");
  LineaLCD(1, "INICIANDO...");

  // EEPROM
  prefs.begin("config", false);
  for (int i = 0; i < NCONF; i++) {
    CONFIG[i] = prefs.getInt(CLAVE[i], CONFIG[i]);  // SI NO HAY NADA GUARDADO QUEDA EL POR DEFECTO
  }

  bmp.begin(0x76);  // SENTEMP (SI NO ANDA PROBAR 0x77)

  // WIFI (WIFIMANAGER)
  LineaLCD(1, "RED: " AP_NOMBRE);
  wm.setConfigPortalTimeout(180);       // SI EN 3 MIN NO SE CONFIGURA SIGUE SIN WIFI
  wm.autoConnect(AP_NOMBRE, AP_CLAVE);  // SI NO SE PUEDE CONECTAR ABRE LA PAGINA PARA CONFIGURARLO
  if (WiFi.status() == WL_CONNECTED) {
    Serial.print("WiFi connected, IP: ");
    Serial.println(WiFi.localIP());
  } else {
    Serial.println("SIN WIFI");
  }

  client.setInsecure();                         // TELEGRAM: SSL SIN VERIFICAR CERTIFICADO (COMO EL MQTT)
  espClient.setInsecure();                      // MQTT: SSL SIN VERIFICAR CERTIFICADO (DEL PROFE)
  clientFB.setInsecure();                       // FIREBASE
  mqttClient.setServer(MQTT_HOST, MQTT_PORT);
  configTime(CONFIG[IGMT] * 3600, 0, ntpServer);  // HORA CON EL GMT GUARDADO
  if (bot.sendMessage(CHAT_ID, "Bot started up. Mandame /estado", "")) Serial.println("TELEGRAM OK");
  else Serial.println("ERROR TELEGRAM");
  delay(1500);
  lcd.clear();

  //TAREAS
  xTaskCreatePinnedToCore(
    FUNTEL,      // NOMBRE D LA FUNCION
    "TELEGRAM",  // Task name
    20000,       // Stack size (NO MAS: LAS 3 CONEXIONES SEGURAS USAN MUCHA RAM)
    NULL,        // Task parameters
    1,           // Priority
    &TELEGRAM,   // Task handle
    0);          // Core ID

  delay(500);

  xTaskCreatePinnedToCore(
    FUNLOP,  // NOMBRE D LA FUNCION
    "LOP",   // Task name
    10000,   // Stack size
    NULL,    // Task parameters
    1,       // Priority
    &LOP,    // Task handle
    1);      // Core ID

  delay(500);
}


void loop() {
  // TODO SE HACE EN LAS TAREAS
}


//funcion LOOP (SENSORES, MENU Y PANTALLA)
void FUNLOP(void* pvParameters) {
  while (1) {
    int BMENU = digitalRead(BOTMENU);
    int BSUM = digitalRead(BOTSUM);
    int BREST = digitalRead(BOTREST);
    int BSIG = digitalRead(BOTSIG);
    int BPANT = digitalRead(BOTPANT);

    // TOMA DE MUESTRA CADA 1 SEG
    if (millis() - TMUESTRA >= 1000) {
      TMUESTRA = millis();
      Muestrear();
    }

    // REFRESCO DE PANTALLA CADA 250 MS (SI SE REFRESCA SIEMPRE EL LCD PARPADEA)
    bool REFRESCO = false;
    if (millis() - TPANT >= 250) {
      TPANT = millis();
      REFRESCO = true;
    }

    switch (P) {
      case P1:
        {
          if (REFRESCO) Pant1();
          if (BPANT == LOW) {  // SI TOCO BOTPANT VOY A LA PANTALLA 2
            PSIG = P2;
            P = E1;
          } else if (BMENU == LOW) {  // SI TOCO BOTMENU VOY AL MENU
            P = E2;
          }
        }
        break;

      case P2:
        {
          if (REFRESCO) Pant2();
          if (BPANT == LOW) {
            PSIG = P3;
            P = E1;
          } else if (BMENU == LOW) {
            P = E2;
          }
        }
        break;

      case P3:
        {
          if (REFRESCO) Pant3();
          if (BPANT == LOW) {
            PSIG = P1;
            P = E1;
          } else if (BMENU == LOW) {
            P = E2;
          }
        }
        break;

      case E1:
        {
          if (BPANT == HIGH) {  // SI SUELTO PASA A LA PANTALLA SIGUIENTE
            lcd.clear();
            TPANT = 0;  // FUERZA EL REFRESCO
            P = PSIG;
          }
        }
        break;

      case E2:
        {
          if (BMENU == HIGH) {  // SI SUELTO ENTRA AL MENU
            Serial.println("MENU");
            lcd.clear();
            TPANT = 0;
            PARAM = 0;
            P = CONF;
          }
        }
        break;

      case CONF:
        {
          if (REFRESCO) PantConf();
          if (BSUM == LOW) {  // SI TOCO + SUMO
            P = SUM;
          } else if (BREST == LOW) {  // SI TOCO - RESTO
            P = REST;
          } else if (BSIG == LOW) {  // SI TOCO SIG PASO AL OTRO PARAMETRO
            P = SIG;
          } else if (BMENU == LOW) {  // SI TOCO MENU GUARDO TIEMPO Y PASO A GUAR
            TIEMP = millis();
            LineaLCD(1, "MANTENE 5 SEG..");
            P = GUAR;
          }
        }
        break;

      case SUM:
        {
          if (BSUM == HIGH) {  // SI SUELTO PASA A EMA
            P = EMA;
          }
        }
        break;

      case REST:
        {
          if (BREST == HIGH) {  // SI SUELTO PASA A EME
            P = EME;
          }
        }
        break;

      case EMA:
        {
          CONFIG[PARAM] += PASO[PARAM];  // SUMAMOS
          if (CONFIG[PARAM] > MAXIMO[PARAM]) CONFIG[PARAM] = MAXIMO[PARAM];
          TPANT = 0;
          P = CONF;  // VUELVE A CONF
        }
        break;

      case EME:
        {
          CONFIG[PARAM] -= PASO[PARAM];  // RESTAMOS
          if (CONFIG[PARAM] < MINIMO[PARAM]) CONFIG[PARAM] = MINIMO[PARAM];
          TPANT = 0;
          P = CONF;  // VUELVE A CONF
        }
        break;

      case SIG:
        {
          if (BSIG == HIGH) {  // SI SUELTO PASA AL SIGUIENTE PARAMETRO
            PARAM++;
            if (PARAM >= NCONF) PARAM = 0;
            lcd.clear();
            TPANT = 0;
            P = CONF;
          }
        }
        break;

      case GUAR:
        {
          if (BMENU == LOW) {                // SI SIGUE APRETADO
            if (millis() - TIEMP >= 5000) {  // SI ES 5 SEG O MAS
              for (int i = 0; i < NCONF; i++) {
                prefs.putInt(CLAVE[i], CONFIG[i]);  // GUARDO EN EEPROM
              }
              configTime(CONFIG[IGMT] * 3600, 0, ntpServer);  // APLICO EL GMT NUEVO
              Serial.println("Guardado en EEPROM");
              LineaLCD(0, "CONFIGURACION");
              LineaLCD(1, "GUARDADA");
              P = E3;  // PASO A E3
              TIEMP = 0;
            }
          } else {  // SI SUELTO ANTES SALE SIN GUARDAR (VUELVEN LOS VALORES DE LA EEPROM)
            for (int i = 0; i < NCONF; i++) {
              CONFIG[i] = prefs.getInt(CLAVE[i], CONFIG[i]);
            }
            Serial.println("SALE SIN GUARDAR");
            LineaLCD(0, "SALIENDO");
            LineaLCD(1, "SIN GUARDAR");
            P = E3;
            TIEMP = 0;
          }
        }
        break;

      case E3:
        {
          if (BMENU == HIGH) {                      // SI SUELTO VUELVE A LA PANTALLA 1
            vTaskDelay(1000 / portTICK_PERIOD_MS);  // PARA QUE SE LEA EL MENSAJE
            lcd.clear();
            TPANT = 0;
            P = P1;
          }
        }
        break;
    }

    // SALIDAS (LEDS SEGUN EL ESTADO)
    digitalWrite(LEDNOR, ESTADO == NORMAL);
    digitalWrite(LEDALE, ESTADO == ALERTA);
    digitalWrite(LEDPEL, ESTADO == PELIGRO);
    digitalWrite(RELE, hayAlarma);

    vTaskDelay(30 / portTICK_PERIOD_MS);  // TAMBIEN SIRVE DE ANTIRREBOTE
  }
}


// FUNCION TELEGRAM, MQTT Y FIREBASE
void FUNTEL(void* pvParameters) {
  bool alertaEnviada[CANT] = { false, false, false, false, false };
  unsigned long TTEL = 0;

  while (1) {
    // MQTT (CODIGO DEL PROFE)
    if (!mqttClient.connected()) {
      connectToMqtt();
    }
    mqttClient.loop();

    now = millis();
    if (now - lastMeasure1 > CONFIG[IINT] * 1000UL) {  // INTERVALO DE ENVIO CONFIGURABLE DESDE EL MENU
      lastMeasure1 = now;
      fun_envio_mqtt();
      SubirFirebase();
      Serial.print("RAM LIBRE: ");
      Serial.println(ESP.getFreeHeap());
    }
    if (now - lastMeasure2 > interval_leeo) {
      lastMeasure2 = now;
      fun_entra();
    }

    // ALERTAS
    for (int i = 0; i < CANT; i++) {
      if (ALARMA[i] && !alertaEnviada[i]) {
        String mensaje = "¡" + String(ESTTXT[ESTADO]) + "! " + String(NOMBRE[i]) + " SUPERO EL UMBRAL\n";
        mensaje += "Valor actual: " + String(Valor(i), DECI[i]) + " " + UNIDAD[i] + "\n";
        mensaje += "Umbral: " + String(CONFIG[i]) + " " + UNIDAD[i] + "\n";
        mensaje += "Fecha: " + String(FECHA);
        if (bot.sendMessage(CHAT_ID, mensaje, "")) Serial.println("Alerta enviada a Telegram");
        else Serial.println("ERROR AL ENVIAR ALERTA A TELEGRAM");
        alertaEnviada[i] = true;  // MARCAMOS QUE YA AVISAMOS

      } else if (!ALARMA[i] && alertaEnviada[i]) {  // VUELVE A LA NORMALIDAD Y REINICIO LA ALERTA
        alertaEnviada[i] = false;
      }
    }

    //MENSAJES (CADA 1 SEG)
    if (millis() - TTEL >= 1000) {
      TTEL = millis();
      int numNewMessages = bot.getUpdates(bot.last_message_received + 1);  //FIJO
      while (numNewMessages) {
        for (int i = 0; i < numNewMessages; i++) {   //FIJO
          String chat_id = bot.messages[i].chat_id;  //FIJO
          String text = bot.messages[i].text;        //FIJO
          Serial.println("TELEGRAM RECIBIDO: " + text + " DE " + chat_id);

          if (chat_id == CHAT_ID) {  //RESPONDE SOLO A MI ID
            if (text == "/estado") {   // SI SE PIDE EL ESTADO
              bot.sendMessage(chat_id, TextoEstado(), "");

            } else if (text != "/estado" && text != "/start") {
              bot.sendMessage(chat_id, "El comando ingresado no existe. Mandame /estado", "");
            }
          }
        }
        numNewMessages = bot.getUpdates(bot.last_message_received + 1);  //AGREGA LOS NUEVOS MENSAJES
      }
    }

    vTaskDelay(50 / portTICK_PERIOD_MS);
  }
}


// --- FUNCIONES DE SENSORES ---

// LEE TODOS LOS SENSORES, GUARDA LA HORA DE LA MUESTRA Y EVALUA LOS UMBRALES
void Muestrear() {
  temp = bmp.readTemperature();
  pres = bmp.readPressure() / 100.0;  // Pa -> hPa
  gas = map(analogRead(POTE), 0, 4095, 0, 100);  // POTE MAPEADO 0 A 100%
  luz = map(analogRead(LDR), 0, 4095, 0, 100);   // 0 NO HAY LUZ - 100 MUCHA LUZ
  corr = LeerCorriente();
  opto = (digitalRead(OPTO) == LOW);  // EL PC817 TIRA A GND CUANDO SE ACTIVA

  if (getLocalTime(&HORA, 10)) {  // ESPERA MAX 10 MS PARA NO TRABAR
    strftime(FECHA, sizeof(FECHA), "%Y-%m-%d %H:%M:%S", &HORA);
  }

  // EVALUO LOS UMBRALES
  int cantAlarmas = 0;
  for (int i = 0; i < CANT; i++) {
    ALARMA[i] = Valor(i) > CONFIG[i];
    if (ALARMA[i]) cantAlarmas++;
  }
  hayAlarma = (cantAlarmas > 0);
  if (cantAlarmas == 0) ESTADO = NORMAL;
  else if (cantAlarmas == 1) ESTADO = ALERTA;
  else ESTADO = PELIGRO;
}

// DEVUELVE EL VALOR DEL SENSOR SEGUN SU NUMERO
float Valor(int i) {
  switch (i) {
    case 0: return temp;
    case 1: return pres;
    case 2: return luz;
    case 3: return gas;
    case 4: return corr;
  }
  return 0;
}

// LEE EL VOLTAJE DEL SHUNT DEL INA226 Y LO PASA A mA (I = V / R)
float LeerCorriente() {
  Wire.beginTransmission(INADIR);
  Wire.write(0x01);  // REGISTRO DEL VOLTAJE DEL SHUNT
  Wire.endTransmission();
  Wire.requestFrom(INADIR, 2);
  uint8_t alto = Wire.read();  // PRIMERO EL BYTE ALTO
  uint8_t bajo = Wire.read();
  int16_t raw = (alto << 8) | bajo;
  return fabs(raw * 0.0025 / RSHUNT);  // 2.5 uV POR BIT -> mV / OHM = mA
}


// --- FUNCIONES DE MQTT (CODIGO DEL PROFE ADAPTADO) ---

void connectToMqtt() {
  Serial.print("Connecting to MQTT (EMQX Cloud SSL)...");
  String clientId = "ESP32_Grupo_" + String(name_device) + "_" + WiFi.macAddress();

  if (mqttClient.connect(clientId.c_str(), MQTT_USERNAME, MQTT_PASSWORD)) {
    Serial.println(" ¡Conectado a MQTT!");
  } else {
    Serial.print(" Falló conexión, rc=");
    Serial.print(mqttClient.state());
    Serial.println(" Reintentando en 5 segundos...");
    vTaskDelay(5000 / portTICK_PERIOD_MS);  // UN INTENTO POR VUELTA ASI TELEGRAM SIGUE ANDANDO
  }
}

////////Funcion que envia valores cuando la estructura no este vacia ///////////////////
void fun_envio_mqtt() {
  fun_saca();           //// veo si hay valores nuevos
  if (flag_vacio == 0)  //// si hay los envio
  {
    Serial.print("enviando ");
    snprintf(mqtt_payload, sizeof(mqtt_payload),
             "%d&%ld&%.2f&%.2f&%.2f&%.2f&%.2f&%u&%u&%u",
             name_device, aux2.time, aux2.T1, aux2.P1, aux2.luz,
             aux2.G1, aux2.cor, aux2.pre, aux2.oct, aux2.Alarma);

    aux2.time = 0;
    aux2.T1 = 0;
    aux2.P1 = 0;
    aux2.luz = 0;
    aux2.G1 = 0;
    aux2.cor = 0;
    aux2.pre = 0;
    aux2.oct = 0;
    aux2.Alarma = 0;

    Serial.print("Publish message: ");
    Serial.println(mqtt_payload);

    mqttClient.publish(MQTT_PUB, mqtt_payload);
  } else {
    Serial.println("no hay valores nuevos");
  }
}

/////////////Funcion que saca un valor de la estructura para enviar //////
void fun_saca() {
  if (indice_saca != indice_entra) {
    aux2.time = datos_struct[indice_saca].time;
    aux2.T1 = datos_struct[indice_saca].T1;
    aux2.P1 = datos_struct[indice_saca].P1;
    aux2.luz = datos_struct[indice_saca].luz;
    aux2.G1 = datos_struct[indice_saca].G1;
    aux2.cor = datos_struct[indice_saca].cor;
    aux2.pre = datos_struct[indice_saca].pre;
    aux2.oct = datos_struct[indice_saca].oct;
    aux2.Alarma = datos_struct[indice_saca].Alarma;

    flag_vacio = 0;

    if (indice_saca >= (valor_max_struct - 1)) {
      indice_saca = 0;
    } else {
      indice_saca++;
    }
    Serial.print("saco valores de la struct isaca:");
    Serial.println(indice_saca);
  } else {
    flag_vacio = 1;  ///// no hay datos
  }
}

/////////////funcion que ingresa valores a la cola struct///////////
void fun_entra(void) {
  if (indice_entra >= valor_max_struct) {
    indice_entra = 0;
  }

  Serial.print("> NTP Time:");
  timestamp = time(NULL);
  struct tm timeinfo;
  if (!getLocalTime(&timeinfo)) {
    Serial.println("Failed to obtain time");
    return;
  }
  Serial.println(&timeinfo, "%A, %B %d %Y %H:%M:%S");

  datos_struct[indice_entra].time = timestamp;
  datos_struct[indice_entra].T1 = temp;
  datos_struct[indice_entra].P1 = pres;
  datos_struct[indice_entra].luz = luz;
  datos_struct[indice_entra].G1 = gas;
  datos_struct[indice_entra].cor = corr;
  datos_struct[indice_entra].pre = 0;  // NO TENEMOS SENSOR DE PRESENCIA
  datos_struct[indice_entra].oct = opto;
  datos_struct[indice_entra].Alarma = hayAlarma;

  indice_entra++;
  Serial.print("guardo valores en la struct ientra: ");
  Serial.println(indice_entra);
}

// SUBE TODOS LOS VALORES A FIREBASE (AGREGA UNA ENTRADA NUEVA CADA VEZ)
void SubirFirebase() {
  char json[250];
  snprintf(json, sizeof(json),
           "{\"fecha\":\"%s\",\"temperatura\":%.1f,\"presion\":%.1f,\"luz\":%.0f,\"gas\":%.0f,\"corriente\":%.1f,\"opto\":%s,\"estado\":\"%s\"}",
           FECHA, temp, pres, luz, gas, corr, opto ? "true" : "false", ESTTXT[ESTADO]);
  HTTPClient http;
  http.begin(clientFB, FB_URL);
  http.addHeader("Content-Type", "application/json");
  int codigo = http.POST(String(json));
  http.end();
  Serial.print("FIREBASE: ");
  Serial.println(codigo);  // 200 = OK
}


// --- FUNCIONES DE TEXTOS (TELEGRAM) ---

String TextoEstado() {
  String txt = "ESTADO: " + String(ESTTXT[ESTADO]) + " (" + String(FECHA) + ")\n";
  for (int i = 0; i < CANT; i++) {
    txt += String(NOMBRE[i]) + ": " + String(Valor(i), DECI[i]) + " " + UNIDAD[i];
    if (ALARMA[i]) txt += " ⚠️ ALARMA";
    txt += "\n";
  }
  txt += "OPTO: " + String(opto ? "ACTIVO" : "INACTIVO");
  return txt;
}


// --- FUNCIONES DE PANTALLA ---

// ESCRIBE UNA FILA COMPLETA (RELLENA CON ESPACIOS PARA BORRAR LO VIEJO SIN PARPADEO)
void LineaLCD(int fila, String txt) {
  while (txt.length() < 16) txt += " ";
  lcd.setCursor(0, fila);
  lcd.print(txt.substring(0, 16));
}

// PANTALLA 1: TEMPERATURA Y PRESION
void Pant1() {
  LineaLCD(0, "TEMP: " + String(temp, 1) + " C");
  LineaLCD(1, "PRES: " + String(pres, 1) + " hPa");
}

// PANTALLA 2: LUZ, GAS Y CORRIENTE
void Pant2() {
  LineaLCD(0, "LUZ:" + String(luz, 0) + "% GAS:" + String(gas, 0) + "%");
  LineaLCD(1, "CORR: " + String(corr, 1) + " mA");
}

// PANTALLA 3: HORA, OPTO Y ESTADO
void Pant3() {
  char linea[17];
  strftime(linea, sizeof(linea), "%d/%m %H:%M:%S", &HORA);
  LineaLCD(0, linea);
  LineaLCD(1, "OPTO:" + String(opto ? "SI " : "NO ") + ESTTXT[ESTADO]);
}

// PANTALLA DEL MENU DE CONFIGURACION
void PantConf() {
  LineaLCD(0, CNOMBRE[PARAM]);
  LineaLCD(1, "> " + String(CONFIG[PARAM]) + " " + CUNIDAD[PARAM] + " (" + String(PARAM + 1) + "/" + String(NCONF) + ")");
}
