#include <WiFi.h>
#include <PubSubClient.h>
#include <Wire.h>
#include <DHT.h>
#include <ArduinoJson.h>
#include <time.h>

// ---------------------------------------------------------------------------
// CONFIGURACION WIFI / MQTT
// ---------------------------------------------------------------------------
const char* WIFI_SSID     = "GalaxyA52";
const char* WIFI_PASSWORD = "12345678";

struct BrokerConfig {
  const char* host;
  uint16_t port;
};

const BrokerConfig BROKERS[] = {
  {"10.25.182.47", 1883},         // Fog (Raspberry Pi)
  {"10.25.182.117", 1883},        // Cloudlet (PC)
  {"test.mosquitto.org", 1883}    // Cloud
};
const uint8_t NUM_BROKERS = sizeof(BROKERS) / sizeof(BROKERS[0]);
const uint8_t MAX_INTENTOS_POR_BROKER = 3;
uint8_t brokerIndex = 0;
uint8_t intentosBroker = 0;

const char* TOPIC_DATOS = "OrganTrackG1UDCnevera01";
const char* TOPIC_CMD   = "OrganTrackG1UDCcmd01";

const char* MQTT_CLIENT_ID = "organtrack";

// Publicacion periodica.
const unsigned long PUBLICAR_CADA_MS = 3000;

// ---------------------------------------------------------------------------
// PINES (ESP32-S3)
// ---------------------------------------------------------------------------
// MPU6050 (I2C): SDA = IO1, SCL = IO2
const int PIN_I2C_SDA = 1;
const int PIN_I2C_SCL = 2;
const uint8_t MPU_ADDR = 0x68;

// Actuadores / sensores digitales
const int PIN_PULSADOR = 16;
const int PIN_LED_VERDE = 43;
const int PIN_LED_AMBAR = 9;
const int PIN_LED_ROJO = 18;
const int PIN_BUZZER = 7;
const int PIN_HALL = 3;

// DHT11 (temperatura/humedad)
const int PIN_DHT = 38;
#define DHTTYPE DHT11

// ---------------------------------------------------------------------------
// AJUSTES DE COMPORTAMIENTO
// ---------------------------------------------------------------------------
const bool HALL_INVERTIDO = true;
const bool LED_ACTIVO_ALTO = true;

// Datos fijos del envio.
const char* ID_CAJA = "nevera01";
const char* ORGANO = "corazon";
const double LATITUD = 42.8695;
const double LONGITUD = -8.5682;

// NTP para obtener timestamp real
const char* NTP_SERVER = "pool.ntp.org";
const long GMT_OFFSET_SEC = 0;
const int DAYLIGHT_OFFSET_SEC = 0;

// ---------------------------------------------------------------------------
// GLOBALES
// ---------------------------------------------------------------------------
WiFiClient espClient;
PubSubClient client(espClient);
DHT dht(PIN_DHT, DHTTYPE);

// Estado de actuadores
bool buzzerOn = false;
String ledColor = "verde";

// Ultimos valores validos
float ultimaTempOrgano = 4.0f;
float ultimaHumedad = 85.0f;
float ultimaTempHielo = 1.5f;
float ultimaAceleracion = 1.0f;

// Control de tiempos
unsigned long ultimoEnvioMs = 0;
unsigned long ultimoDebounceBotonMs = 0;
unsigned long ultimoDebounceHallMs = 0;
const unsigned long DEBOUNCE_MS = 150;

int ultimoEstadoBoton = HIGH;
int estadoBotonEstable = HIGH;
int ultimoEstadoHall = HIGH;
int estadoHallEstable = HIGH;

unsigned long long inicioIsquemiaMs = 0;

// ---------------------------------------------------------------------------
// UTILIDADES DE TIEMPO
// ---------------------------------------------------------------------------
unsigned long long epochMs() {
  struct timeval tv;
  gettimeofday(&tv, nullptr);
  if (tv.tv_sec < 1000000000) {
    return (unsigned long long)millis();
  }
  return (unsigned long long)tv.tv_sec * 1000ULL + (unsigned long long)(tv.tv_usec / 1000ULL);
}

void sincronizarHora() {
  configTime(GMT_OFFSET_SEC, DAYLIGHT_OFFSET_SEC, NTP_SERVER);
  Serial.print("Sincronizando hora NTP");
  struct tm timeinfo;
  int intentos = 0;
  while (!getLocalTime(&timeinfo) && intentos < 20) {
    Serial.print(".");
    delay(500);
    intentos++;
  }
  Serial.println();
  if (getLocalTime(&timeinfo)) {
    Serial.println("Hora NTP sincronizada.");
  } else {
    Serial.println("Aviso: no se pudo sincronizar NTP, se usara millis() como fallback.");
  }
}

// ---------------------------------------------------------------------------
// WIFI / MQTT
// ---------------------------------------------------------------------------
void setup_wifi() {
  delay(10);
  Serial.println();
  Serial.print("Conectando a ");
  Serial.println(WIFI_SSID);

  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }

  Serial.println();
  Serial.println("WiFi conectada.");
  Serial.print("IP: ");
  Serial.println(WiFi.localIP());
}

String normalizarColor(const String& color) {
  String c = color;
  c.trim();
  c.toLowerCase();
  return c;
}

bool colorValido(const String& color) {
  return (color == "verde" || color == "ambar" || color == "rojo");
}

void aplicarActuadores(bool buzzerNuevo, const String& ledNuevo) {
  buzzerOn = buzzerNuevo;
  ledColor = normalizarColor(ledNuevo);

  // Buzzer por PWM
  if (buzzerOn) {
    ledcWrite(PIN_BUZZER, 128);
  } else {
    ledcWrite(PIN_BUZZER, 0);
  }

  bool verdeOn = (ledColor == "verde");
  bool ambarOn = (ledColor == "ambar");
  bool rojoOn  = (ledColor == "rojo");

  if (LED_ACTIVO_ALTO) {
    digitalWrite(PIN_LED_VERDE, verdeOn ? HIGH : LOW);
    digitalWrite(PIN_LED_AMBAR, ambarOn ? HIGH : LOW);
    digitalWrite(PIN_LED_ROJO, rojoOn ? HIGH : LOW);
  } else {
    digitalWrite(PIN_LED_VERDE, verdeOn ? LOW : HIGH);
    digitalWrite(PIN_LED_AMBAR, ambarOn ? LOW : HIGH);
    digitalWrite(PIN_LED_ROJO, rojoOn ? LOW : HIGH);
  }

  Serial.print("Orden aplicada -> buzzer=");
  Serial.print(buzzerOn ? "true" : "false");
  Serial.print(", led=");
  Serial.println(ledColor);
}

void callback(char* topic, byte* payload, unsigned int length) {
  Serial.print("Mensaje recibido [");
  Serial.print(topic);
  Serial.print("] ");

  String message;
  message.reserve(length + 1);
  for (unsigned int i = 0; i < length; i++) {
    message += (char)payload[i];
  }
  Serial.println(message);

  // Acepta varios formatos de comando:
  // 1) JSON objeto: {"buzzer":true/false,"led":"verde|ambar|rojo"} (buzzer opcional)
  // 2) JSON objeto solo color: {"led":"rojo"}
  // 3) Texto plano con el color: "rojo", "verde", "ambar"
  String messageTrim = message;
  messageTrim.trim();

  String ledNuevo = "";
  bool buzzerNuevo = buzzerOn; // por defecto conserva el estado actual del buzzer

  StaticJsonDocument<256> doc;
  DeserializationError err = deserializeJson(doc, messageTrim);
  if (!err) {
    if (doc.is<const char*>()) {
      // Payload JSON string, p.ej. "rojo"
      ledNuevo = String(doc.as<const char*>());
    } else if (doc.is<JsonObject>()) {
      if (doc.containsKey("led") && doc["led"].is<const char*>()) {
        ledNuevo = String(doc["led"].as<const char*>());
      }
      if (doc.containsKey("buzzer") && doc["buzzer"].is<bool>()) {
        buzzerNuevo = doc["buzzer"].as<bool>();
      }
      // Si llega solo buzzer (sin led), mantenemos el color actual.
      if (ledNuevo.length() == 0 && doc.containsKey("buzzer")) {
        ledNuevo = ledColor;
      }
    }
  } else {
    // No es JSON: tratar el payload como color en texto plano.
    ledNuevo = messageTrim;
    // Quitar comillas envolventes si las hubiera.
    if (ledNuevo.length() >= 2 &&
        ((ledNuevo.startsWith("\"") && ledNuevo.endsWith("\"")) ||
         (ledNuevo.startsWith("'") && ledNuevo.endsWith("'")))) {
      ledNuevo = ledNuevo.substring(1, ledNuevo.length() - 1);
    }
  }

  ledNuevo = normalizarColor(ledNuevo);
  ledNuevo.trim();
  ledNuevo.toLowerCase();

  if (!colorValido(ledNuevo)) {
    Serial.print("Orden descartada (color no valido): ");
    Serial.println(messageTrim);
    return;
  }

  aplicarActuadores(buzzerNuevo, ledNuevo);
}

void reconnect() {
  while (!client.connected()) {
    BrokerConfig broker = BROKERS[brokerIndex];
    client.setServer(broker.host, broker.port);

    Serial.print("Intentando conectar al broker MQTT (");
    Serial.print(broker.host);
    Serial.print(":");
    Serial.print(broker.port);
    Serial.println(")...");

    if (client.connect(MQTT_CLIENT_ID)) {
      Serial.println("conectado.");
      intentosBroker = 0;
      client.subscribe(TOPIC_CMD, 1);
      Serial.print("Suscrito a ");
      Serial.println(TOPIC_CMD);
    } else {
      intentosBroker++;
      Serial.print("fallo, rc=");
      Serial.print(client.state());
      Serial.print(" (intento ");
      Serial.print(intentosBroker);
      Serial.print("/");
      Serial.print(MAX_INTENTOS_POR_BROKER);
      Serial.print(" en ");
      Serial.print(broker.host);
      Serial.println(")");

      if (intentosBroker >= MAX_INTENTOS_POR_BROKER) {
        intentosBroker = 0;
        brokerIndex = (brokerIndex + 1) % NUM_BROKERS;
        Serial.print("Cambiando a broker: ");
        Serial.print(BROKERS[brokerIndex].host);
        Serial.print(":");
        Serial.println(BROKERS[brokerIndex].port);
      }
      delay(2000);
    }
  }
}

// ---------------------------------------------------------------------------
// SENSORES
// ---------------------------------------------------------------------------
void setupMPU() {
  // Despertar MPU6050
  Wire.beginTransmission(MPU_ADDR);
  Wire.write(0x6B);
  Wire.write(0x00);
  uint8_t error = Wire.endTransmission(true);
  if (error == 0) {
    Serial.println("MPU6050 inicializado.");
  } else {
    Serial.print("Aviso: no se pudo inicializar MPU6050, error I2C=");
    Serial.println(error);
  }
  delay(100);
}

float leerAceleracionG() {
  // Lee 6 bytes desde ACCEL_XOUT_H (0x3B): XH,XL,YH,YL,ZH,ZL
  Wire.beginTransmission(MPU_ADDR);
  Wire.write(0x3B);
  uint8_t error = Wire.endTransmission(false);
  if (error != 0) {
    Serial.print("MPU6050 error I2C: ");
    Serial.println(error);
    return ultimaAceleracion;
  }

  uint8_t bytesLeidos = Wire.requestFrom((int)MPU_ADDR, 6, (int)true);
  if (bytesLeidos != 6) {
    Serial.println("MPU6050: lectura incompleta.");
    return ultimaAceleracion;
  }

  int16_t rawX = (Wire.read() << 8) | Wire.read();
  int16_t rawY = (Wire.read() << 8) | Wire.read();
  int16_t rawZ = (Wire.read() << 8) | Wire.read();

  // Sensibilidad por defecto +/-2g => 16384 LSB/g.
  float ax = (float)rawX / 16384.0f;
  float ay = (float)rawY / 16384.0f;
  float az = (float)rawZ / 16384.0f;

  float modulo = sqrt(ax * ax + ay * ay + az * az);
  ultimaAceleracion = modulo;
  return ultimaAceleracion;
}

void leerDHT(float& tempOrgano, float& humedad) {
  float h = dht.readHumidity();
  float t = dht.readTemperature(); // Celsius

  if (!isnan(h) && !isnan(t)) {
    ultimaHumedad = h;
    ultimaTempOrgano = t;
  } else {
    Serial.println("DHT11: lectura fallida, se mantiene el ultimo valor valido.");
  }

  tempOrgano = ultimaTempOrgano;
  humedad = ultimaHumedad;
}

float leerTemperaturaHielo() {
  // No hemos incorporado un sensor para hielo; se conserva el valor.
  return ultimaTempHielo;
}

bool leerTapaAbierta() {
  int lectura = digitalRead(PIN_HALL);
  if (lectura != ultimoEstadoHall) {
    ultimoDebounceHallMs = millis();
    ultimoEstadoHall = lectura;
  }
  if ((millis() - ultimoDebounceHallMs) > DEBOUNCE_MS) {
    estadoHallEstable = lectura;
  }

  bool cerrada = (estadoHallEstable == LOW);
  return HALL_INVERTIDO ? !cerrada : cerrada;
}

void revisarPulsador() {
  int lectura = digitalRead(PIN_PULSADOR);
  if (lectura != ultimoEstadoBoton) {
    ultimoDebounceBotonMs = millis();
    ultimoEstadoBoton = lectura;
  }

  if ((millis() - ultimoDebounceBotonMs) > DEBOUNCE_MS) {
    if (lectura != estadoBotonEstable) {
      estadoBotonEstable = lectura;
      if (estadoBotonEstable == LOW) {
        Serial.println("Pulsador: entrega confirmada en la caja.");
      }
    }
  }
}

// ---------------------------------------------------------------------------
// PUBLICACION
// ---------------------------------------------------------------------------
void publicarTelemetria() {
  float tempOrgano = 0.0f;
  float humedad = 0.0f;
  leerDHT(tempOrgano, humedad);

  float tempHielo = leerTemperaturaHielo();
  bool tapaAbierta = leerTapaAbierta();
  float aceleracion = leerAceleracionG();

  StaticJsonDocument<384> doc;
  doc["id"] = ID_CAJA;
  doc["organo"] = ORGANO;
  doc["ts"] = epochMs();
  doc["inicioIsquemia"] = inicioIsquemiaMs;
  doc["temperaturaOrgano"] = serialized(String(tempOrgano, 2));
  doc["temperaturaHielo"] = serialized(String(tempHielo, 2));
  doc["humedad"] = serialized(String(humedad, 1));
  doc["tapaAbierta"] = tapaAbierta;
  doc["aceleracion"] = serialized(String(aceleracion, 2));
  doc["lat"] = LATITUD;
  doc["lon"] = LONGITUD;
  doc["buzzer"] = buzzerOn;
  doc["led"] = ledColor;

  char buffer[384];
  size_t n = serializeJson(doc, buffer, sizeof(buffer));

  bool ok = client.publish(TOPIC_DATOS, (const uint8_t*)buffer, n, false);
  Serial.print("Publicado (");
  Serial.print(ok ? "ok" : "fallo");
  Serial.print("): ");
  Serial.println(buffer);
}

// ---------------------------------------------------------------------------
// SETUP / LOOP
// ---------------------------------------------------------------------------
void setup() {
  Serial.begin(115200);
  delay(200);

  // Pines digitales.
  pinMode(PIN_PULSADOR, INPUT_PULLUP);
  pinMode(PIN_HALL, INPUT_PULLUP);
  pinMode(PIN_LED_VERDE, OUTPUT);
  pinMode(PIN_LED_AMBAR, OUTPUT);
  pinMode(PIN_LED_ROJO, OUTPUT);

  // Buzzer PWM
  ledcAttach(PIN_BUZZER, 1000, 8); // pin, 1 kHz, 8 bits de resolucion
  ledcWrite(PIN_BUZZER, 0);

  // Estado inicial de actuadores: buzzer off, LED verde.
  aplicarActuadores(false, "verde");

  // I2C para MPU6050 en los pines indicados.
  Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL);
  setupMPU();

  // DHT11.
  dht.begin();

  // WiFi + hora + MQTT.
  setup_wifi();
  sincronizarHora();
  inicioIsquemiaMs = epochMs();
  Serial.print("inicioIsquemia(ms): ");
  Serial.print((unsigned long)(inicioIsquemiaMs / 1000ULL));
  Serial.println("000 (aprox. mostrado)");

  client.setServer(BROKERS[brokerIndex].host, BROKERS[brokerIndex].port);
  client.setCallback(callback);
  client.setBufferSize(512);
}

void loop() {
  if (!client.connected()) {
    reconnect();
  }
  client.loop();

  revisarPulsador();

  unsigned long ahora = millis();
  if (ahora - ultimoEnvioMs >= PUBLICAR_CADA_MS) {
    ultimoEnvioMs = ahora;
    publicarTelemetria();
  }
}
