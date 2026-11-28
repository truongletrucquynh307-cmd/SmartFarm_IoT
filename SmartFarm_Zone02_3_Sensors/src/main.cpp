
#include <Arduino.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <PubSubClient.h>

// =================================================
// WIFI
// =================================================
const char* WIFI_SSID = "Wokwi-GUEST";
const char* WIFI_PASSWORD = "";

// =================================================
// MQTT - HIVEMQ CLOUD
// =================================================
const char* MQTT_SERVER =
  "458afac2520f4801aee98f469a7920ff.s1.eu.hivemq.cloud";

const int MQTT_PORT = 8883;

const char* MQTT_USERNAME = "iot_user";
const char* MQTT_PASSWORD = "P@ssw0rd";

// =================================================
// MQTT TOPICS - ZONE 02
// =================================================
const char* TOPIC_MOISTURE =
  "smartfarm/zone02/moisture";

const char* TOPIC_STATE =
  "smartfarm/zone02/state";

const char* TOPIC_PUMP =
  "smartfarm/zone02/pump";

const char* TOPIC_MODE =
  "smartfarm/zone02/mode";

const char* TOPIC_STATUS =
  "smartfarm/zone02/status";

// Application heartbeat: published once every 15 seconds
const char* TOPIC_HEARTBEAT =
  "smartfarm/zone02/heartbeat";

const char* TOPIC_CONTROL =
  "smartfarm/zone02/control";

// =================================================
// AUTO RETURN
// =================================================

// ESP32 -> Node-RED
const char* TOPIC_AUTO_RETURN =
  "smartfarm/zone02/auto_return";

// Node-RED -> ESP32
const char* TOPIC_AUTO_RETURN_CONTROL =
  "smartfarm/zone02/auto_return/control";

// =================================================
// MANUAL TIMEOUT
// =================================================

// ESP32 -> Node-RED
const char* TOPIC_MANUAL_TIMEOUT =
  "smartfarm/zone02/manual_timeout";

// Node-RED -> ESP32
const char* TOPIC_MANUAL_TIMEOUT_CONTROL =
  "smartfarm/zone02/manual_timeout/control";

// =================================================
// EMERGENCYP
// =================================================

// ESP32 -> Node-RED
const char* TOPIC_EMERGENCY_STATE =
  "smartfarm/zone02/emergency/state";

// Node-RED -> ESP32
const char* TOPIC_EMERGENCY_CONTROL =
  "smartfarm/zone02/emergency/control";

// Node-RED -> ESP32
const char* TOPIC_EMERGENCY_RESET =
  "smartfarm/zone02/emergency/reset";

// =================================================
// MQTT CLIENT
// =================================================
WiFiClientSecure wifiClient;
PubSubClient mqttClient(wifiClient);

// =================================================
// PIN
// =================================================
#define SOIL_PIN 34      // Sensor 1 (giữ chân cũ)
#define SOIL_PIN_2 35    // Sensor 2
#define SOIL_PIN_3 32    // Sensor 3
#define PUMP_PIN 26

// =================================================
// CALIBRATION
// =================================================
const int RAW_DRY = 0;
const int RAW_WET = 4095;

// =================================================
// THRESHOLDS
// =================================================
const int ALERT_THRESHOLD = 25;
const int DRY_THRESHOLD = 35;
const int WET_THRESHOLD = 60;

// =================================================
// FILTER
// =================================================
const int FILTER_SAMPLES = 10;

// =================================================
// TIMER
// =================================================
const unsigned long SENSOR_INTERVAL = 500;
const unsigned long MQTT_INTERVAL = 5000;
const unsigned long HEARTBEAT_INTERVAL = 15000;

unsigned long previousSensorMillis = 0;
unsigned long previousMQTTMillis = 0;
unsigned long previousHeartbeatMillis = 0;

// =================================================
// DATA
// =================================================
int currentMoisture = 0; // Trung bình 3 cảm biến, dùng cho logic tưới cũ
const int SENSOR_COUNT = 3;
const int SENSOR_PINS[SENSOR_COUNT] = {SOIL_PIN, SOIL_PIN_2, SOIL_PIN_3};
int sensorRaw[SENSOR_COUNT] = {0, 0, 0};
int sensorMoisture[SENSOR_COUNT] = {0, 0, 0};
const char* SENSOR_TOPICS[SENSOR_COUNT] = {
  "smartfarm/zone02/moisture/sensor1",
  "smartfarm/zone02/moisture/sensor2",
  "smartfarm/zone02/moisture/sensor3"
};
bool pumpState = false;

// false = AUTO
// true  = MANUAL
bool manualMode = false;

// =================================================
// EMERGENCY
// =================================================
// false = NORMAL
// true  = EMERGENCY STOP ACTIVE
bool emergencyStop = false;

// =================================================
// MANUAL AUTO RETURN
// =================================================
bool autoReturnEnabled = true;

// Mặc định 15 phút
unsigned long manualTimeout =
  15UL * 60UL * 1000UL;

unsigned long manualStartMillis = 0;

// =================================================
// SOIL STATE
// =================================================
enum SoilState {
  VERY_DRY,
  DRY,
  NORMAL,
  WET
};

SoilState soilState = NORMAL;

// =================================================
// FUNCTION PROTOTYPES
// =================================================
void publishMode();
void publishManualTimeout();
void publishEmergencyState();
void publishHeartbeat();

void updatePump(bool state);
void setMode(bool manual);
void setAutoReturn(bool enabled);
void setManualTimeout(int minutes);

void emergencyStopSystem();
void resetEmergency();

// =================================================
// READ FILTERED SENSOR
// =================================================
int readFilteredSensorPin(int pin) {
  long sum = 0;
  for (int i = 0; i < FILTER_SAMPLES; i++) {
    sum += analogRead(pin);
    delay(5);
  }
  return sum / FILTER_SAMPLES;
}

// Giữ nguyên thang quy đổi 0..4095 của mô phỏng Zone02.
// Với cảm biến thật phải hiệu chuẩn RAW_DRY/RAW_WET riêng.
void readAllSensors() {
  long totalMoisture = 0;
  for (int i = 0; i < SENSOR_COUNT; i++) {
    sensorRaw[i] = readFilteredSensorPin(SENSOR_PINS[i]);
    sensorMoisture[i] = constrain(
      map(sensorRaw[i], RAW_DRY, RAW_WET, 0, 100), 0, 100
    );
    totalMoisture += sensorMoisture[i];
  }
  currentMoisture = (int)(totalMoisture / SENSOR_COUNT);
}

// =================================================
// GET SOIL STATE
// =================================================
SoilState getSoilState(int moisture) {

  if (moisture < ALERT_THRESHOLD) {

    return VERY_DRY;
  }

  else if (moisture < DRY_THRESHOLD) {

    return DRY;
  }

  else if (moisture < WET_THRESHOLD) {

    return NORMAL;
  }

  else {

    return WET;
  }
}

// =================================================
// SOIL STATE -> STRING
// =================================================
const char* stateToString(SoilState state) {

  switch (state) {

    case VERY_DRY:
      return "VERY_DRY";

    case DRY:
      return "DRY";

    case NORMAL:
      return "NORMAL";

    case WET:
      return "WET";

    default:
      return "UNKNOWN";
  }
}

// =================================================
// UPDATE PUMP
// =================================================
void updatePump(bool state) {

  // =================================================
  // SAFETY LOCK
  // Emergency đang ON thì tuyệt đối không cho bật bơm
  // =================================================
  if (
    emergencyStop &&
    state
  ) {

    Serial.println(
      "PUMP ON BLOCKED: EMERGENCY STOP ACTIVE"
    );

    state = false;
  }

  pumpState = state;

  digitalWrite(
    PUMP_PIN,
    pumpState ? HIGH : LOW
  );

  // MQTT
  if (mqttClient.connected()) {

    mqttClient.publish(
      TOPIC_PUMP,
      pumpState ? "ON" : "OFF"
    );
  }

  
}

// =================================================
// PUBLISH MODE MQTT
// =================================================
void publishMode() {

  const char* modeMessage =
    manualMode ? "MANUAL" : "AUTO";

  if (mqttClient.connected()) {

    bool success =
      mqttClient.publish(
        TOPIC_MODE,
        modeMessage
      );

    Serial.print(
      "MODE Published | Message: "
    );

    Serial.print(
      modeMessage
    );

    Serial.print(
      " | Result: "
    );

    Serial.println(
      success ? "SUCCESS" : "FAILED"
    );
  }
}

// =================================================
// PUBLISH MANUAL TIMEOUT
// RETAIN = TRUE
// =================================================
void publishManualTimeout() {

  if (!mqttClient.connected()) {

    return;
  }

  unsigned long minutes =
    manualTimeout / 60000UL;

  char timeoutMessage[10];

  snprintf(
    timeoutMessage,
    sizeof(timeoutMessage),
    "%lu",
    minutes
  );

  bool success =
    mqttClient.publish(
      TOPIC_MANUAL_TIMEOUT,
      timeoutMessage,
      true
    );

  Serial.print(
    "MANUAL TIMEOUT Published | Message: "
  );

  Serial.print(
    timeoutMessage
  );

  Serial.print(
    " | Result: "
  );

  Serial.println(
    success ? "SUCCESS" : "FAILED"
  );
}

// =================================================
// PUBLISH EMERGENCY STATE
// ESP32 -> Node-RED
// RETAIN = TRUE
// =================================================
void publishEmergencyState() {

  if (mqttClient.connected()) {

    bool success =
      mqttClient.publish(
        TOPIC_EMERGENCY_STATE,
        emergencyStop ? "ON" : "OFF",
        true
      );

    Serial.print("EMERGENCY Published | Topic: ");
    Serial.print(TOPIC_EMERGENCY_STATE);

    Serial.print(" | Message: ");
    Serial.print(emergencyStop ? "ON" : "OFF");

    Serial.print(" | Result: ");
    Serial.println(success ? "SUCCESS" : "FAILED");
  }
}

// =================================================
// SET MODE
// =================================================
void setMode(bool manual) {

  manualMode = manual;

  if (manualMode) {

    manualStartMillis =
      millis();

    Serial.println(
      "CONTROL MODE: MANUAL"
    );
  }

  else {

    Serial.println(
      "CONTROL MODE: AUTO"
    );
  }

  // MQTT
  publishMode();

  
}

// =================================================
// SET AUTO RETURN
// =================================================
void setAutoReturn(bool enabled) {

  autoReturnEnabled =
    enabled;

  if (
    manualMode &&
    autoReturnEnabled
  ) {

    manualStartMillis =
      millis();
  }

  // MQTT STATE
  if (mqttClient.connected()) {

    mqttClient.publish(
      TOPIC_AUTO_RETURN,
      autoReturnEnabled ? "ON" : "OFF",
      true
    );
  }

  

  Serial.print(
    "AUTO RETURN: "
  );

  Serial.println(
    autoReturnEnabled
      ? "ON"
      : "OFF"
  );
}

// =================================================
// SET MANUAL TIMEOUT
// =================================================
void setManualTimeout(int minutes) {

  if (
    minutes < 1 ||
    minutes > 60
  ) {

    Serial.println(
      "INVALID MANUAL TIMEOUT"
    );

    return;
  }

  manualTimeout =
    (unsigned long)minutes *
    60UL *
    1000UL;

  if (
    manualMode &&
    autoReturnEnabled
  ) {

    manualStartMillis =
      millis();
  }

  // MQTT STATE
  publishManualTimeout();

  

  Serial.print(
    "MANUAL TIMEOUT SET: "
  );

  Serial.print(
    minutes
  );

  Serial.println(
    " minutes"
  );
}

// =================================================
// EMERGENCY STOP
// =================================================
void emergencyStopSystem() {

  if (emergencyStop) {

    Serial.println(
      "EMERGENCY STOP ALREADY ACTIVE"
    );

    return;
  }

  // Đặt Emergency trước
  // để khóa tất cả lệnh bật bơm
  emergencyStop = true;

  // Ép bơm OFF
  updatePump(false);

  Serial.println();

  Serial.println(
    "================================"
  );

  Serial.println(
    "!!! EMERGENCY STOP ACTIVATED !!!"
  );

  Serial.println(
    "PUMP FORCED OFF"
  );

  Serial.println(
    "AUTO/MANUAL PUMP CONTROL LOCKED"
  );

  Serial.println(
    "================================"
  );

  // ESP32 -> Node-RED
  publishEmergencyState();

  
}

// =================================================
// RESET EMERGENCY
// =================================================
void resetEmergency() {

  // =================================================
  // KHÔNG CÓ EMERGENCY ĐỂ RESET
  // =================================================
  if (!emergencyStop) {

    Serial.println(
      "RESET IGNORED: NO ACTIVE EMERGENCY"
    );

    // V9 là nút nhấn momentary
    // luôn trả về 0
    

    return;
  }

  // =================================================
  // 1. GỠ KHÓA EMERGENCY
  // =================================================
  emergencyStop = false;

  // =================================================
  // 2. SAU RESET BƠM VẪN PHẢI OFF
  // =================================================
  updatePump(false);

  Serial.println();

  Serial.println(
    "================================"
  );

  Serial.println(
    "EMERGENCY RESET SUCCESS"
  );

  Serial.println(
    "SYSTEM READY"
  );

  Serial.println(
    "PUMP REMAINS OFF"
  );

  Serial.println(
    "================================"
  );

  // =================================================
  // 3. ĐỒNG BỘ NODE-RED
  // emergency/state = OFF
  // =================================================
  publishEmergencyState();

  // =================================================
  // =================================================
  
}

// =================================================
// WIFI
// =================================================
void connectWiFi() {

  Serial.println();

  Serial.println(
    "Connecting to WiFi..."
  );

  WiFi.mode(
    WIFI_STA
  );

  WiFi.begin(
    WIFI_SSID,
    WIFI_PASSWORD
  );

  while (
    WiFi.status() !=
    WL_CONNECTED
  ) {

    delay(500);

    Serial.print(".");
  }

  Serial.println();

  Serial.println(
    "WiFi connected!"
  );

  Serial.print(
    "IP address: "
  );

  Serial.println(
    WiFi.localIP()
  );
}

// =================================================
// =================================================


// =================================================
// =================================================


// =================================================
// AUTO = 0
// MANUAL = 1
// =================================================


// =================================================
// PUMP CONTROL
// =================================================


// =================================================
// AUTO RETURN
// =================================================


// =================================================
// MANUAL TIMEOUT
// =================================================


// =================================================
// EMERGENCY STOP
// 1 = kích hoạt
// =================================================


// =================================================
// EMERGENCY RESET
// Push Button
// 1 = yêu cầu Reset
// =================================================


// =================================================
// MQTT CALLBACK
// =================================================
void mqttCallback(
  char* topic,
  byte* payload,
  unsigned int length
) {

  String message = "";

  for (
    unsigned int i = 0;
    i < length;
    i++
  ) {

    message +=
      (char)payload[i];
  }

  Serial.println();

  Serial.print(
    "MQTT Received | Topic: "
  );

  Serial.print(
    topic
  );

  Serial.print(
    " | Message: "
  );

  Serial.println(
    message
  );

  // =================================================
  // MAIN CONTROL
  // =================================================
  if (
    String(topic) ==
    TOPIC_CONTROL
  ) {

    // -----------------------------------------------
    // MODE AUTO
    // -----------------------------------------------
    if (
      message == "AUTO"
    ) {

      setMode(false);
    }

    // -----------------------------------------------
    // MODE MANUAL
    // -----------------------------------------------
    else if (
      message == "MANUAL"
    ) {

      setMode(true);
    }

    // -----------------------------------------------
    // PUMP ON
    // -----------------------------------------------
    else if (
      message == "ON"
    ) {

      if (emergencyStop) {

        Serial.println(
          "IGNORED: EMERGENCY STOP ACTIVE"
        );

        updatePump(false);
      }

      else if (manualMode) {

        updatePump(true);

        Serial.println(
          "MQTT MANUAL: PUMP ON"
        );
      }

      else {

        Serial.println(
          "IGNORED: Switch to MANUAL first"
        );
      }
    }

    // -----------------------------------------------
    // PUMP OFF
    // OFF luôn được phép vì đây là trạng thái an toàn
    // -----------------------------------------------
    else if (
      message == "OFF"
    ) {

      if (manualMode) {

        updatePump(false);

        Serial.println(
          "MQTT MANUAL: PUMP OFF"
        );
      }

      else {

        Serial.println(
          "IGNORED: Switch to MANUAL first"
        );
      }
    }
  }

  // =================================================
  // AUTO RETURN CONTROL
  // Node-RED -> ESP32
  // =================================================
  else if (
    String(topic) ==
    TOPIC_AUTO_RETURN_CONTROL
  ) {

    if (
      message == "ON"
    ) {

      setAutoReturn(true);
    }

    else if (
      message == "OFF"
    ) {

      setAutoReturn(false);
    }
  }

  // =================================================
  // MANUAL TIMEOUT CONTROL
  // Node-RED -> ESP32
  // =================================================
  else if (
    String(topic) ==
    TOPIC_MANUAL_TIMEOUT_CONTROL
  ) {

    int minutes =
      message.toInt();

    setManualTimeout(
      minutes
    );
  }

  // =================================================
  // EMERGENCY CONTROL
  // Node-RED -> ESP32
  // =================================================
  else if (
    String(topic) ==
    TOPIC_EMERGENCY_CONTROL
  ) {

    if (
      message == "ON" ||
      message == "1" ||
      message == "STOP"
    ) {

      emergencyStopSystem();
    }
  }

  // =================================================
  // EMERGENCY RESET
  // Node-RED -> ESP32
  // =================================================
  else if (
    String(topic) ==
    TOPIC_EMERGENCY_RESET
  ) {

    if (
      message == "RESET" ||
      message == "ON" ||
      message == "1"
    ) {

      resetEmergency();
    }
  }
}

// =================================================
// MQTT APPLICATION HEARTBEAT
// =================================================
void publishHeartbeat() {
  if (!mqttClient.connected()) return;

  unsigned long now = millis();
  if (now - previousHeartbeatMillis >= HEARTBEAT_INTERVAL) {
    if (mqttClient.publish(TOPIC_HEARTBEAT, "ALIVE")) {
      previousHeartbeatMillis = now;
      Serial.println("Zone02 Heartbeat: ALIVE");
    } else {
      Serial.println("Zone02 Heartbeat: FAILED");
    }
  }
}

// =================================================
// MQTT CONNECT
// =================================================
void connectMQTT() {

  Serial.println();

  Serial.println(
    "Connecting to HiveMQ Cloud..."
  );

  mqttClient.setServer(
    MQTT_SERVER,
    MQTT_PORT
  );

  while (
    !mqttClient.connected()
  ) {

    Serial.print(
      "Connecting MQTT... "
    );

    if (
      mqttClient.connect(
        "SmartFarm_Zone02",
        MQTT_USERNAME,
        MQTT_PASSWORD,

        TOPIC_STATUS,
        1,
        true,
        "OFFLINE"
      )
    ) {

      Serial.println(
        "CONNECTED!"
      );

      // =================================================
      // ONLINE STATUS
      // =================================================
      mqttClient.publish(
        TOPIC_STATUS,
        "ONLINE",
        true
      );

      // Send a heartbeat immediately after (re)connecting.
      // The normal 15-second timer begins from this point.
      if (mqttClient.publish(TOPIC_HEARTBEAT, "ALIVE")) {
        previousHeartbeatMillis = millis();
      }

      // =================================================
      // SUBSCRIBE CONTROL TOPICS
      // =================================================
      mqttClient.subscribe(
        TOPIC_CONTROL
      );

      mqttClient.subscribe(
        TOPIC_AUTO_RETURN_CONTROL
      );

      mqttClient.subscribe(
        TOPIC_MANUAL_TIMEOUT_CONTROL
      );

      mqttClient.subscribe(
        TOPIC_EMERGENCY_CONTROL
      );

      mqttClient.subscribe(
        TOPIC_EMERGENCY_RESET
      );

      Serial.println(
        "Subscribed MQTT topics"
      );

      // =================================================
      // PUBLISH CURRENT MODE
      // =================================================
      publishMode();

      // =================================================
      // PUBLISH CURRENT AUTO RETURN
      // =================================================
      mqttClient.publish(
        TOPIC_AUTO_RETURN,
        autoReturnEnabled
          ? "ON"
          : "OFF",
        true
      );

      Serial.print(
        "AUTO RETURN Published | Message: "
      );

      Serial.println(
        autoReturnEnabled
          ? "ON"
          : "OFF"
      );

      // =================================================
      // PUBLISH CURRENT MANUAL TIMEOUT
      // Mặc định startup = 15
      // =================================================
      publishManualTimeout();

      // =================================================
      // PUBLISH CURRENT EMERGENCY STATE
      // Startup mặc định = OFF
      // =================================================
      publishEmergencyState();
    }

    else {

      Serial.print(
        "FAILED, rc="
      );

      Serial.println(
        mqttClient.state()
      );

      delay(2000);
    }
  }
}

// =================================================
// =================================================


// =================================================
// PUBLISH MQTT
// =================================================
void publishData() {

  char moistureMessage[10];

  snprintf(
    moistureMessage,
    sizeof(moistureMessage),
    "%d",
    currentMoisture
  );

  // =================================================
  // MQTT
  // =================================================
  if (
    mqttClient.connected()
  ) {

    mqttClient.publish(
      TOPIC_MOISTURE,
      moistureMessage
    );

    // Thông tin từng cảm biến, độc lập với topic độ ẩm trung bình.
    for (int i = 0; i < SENSOR_COUNT; i++) {
      char sensorMessage[10];
      snprintf(sensorMessage, sizeof(sensorMessage), "%d", sensorMoisture[i]);
      mqttClient.publish(SENSOR_TOPICS[i], sensorMessage);
    }

    mqttClient.publish(
      TOPIC_STATE,
      stateToString(
        soilState
      )
    );

    mqttClient.publish(
      TOPIC_PUMP,
      pumpState
        ? "ON"
        : "OFF"
    );

    publishMode();
    Serial.printf("Zone02 sensors: S1=%d%% S2=%d%% S3=%d%% | Average=%d%%\n",
                  sensorMoisture[0], sensorMoisture[1], sensorMoisture[2], currentMoisture);
  }

  // =================================================
  // =================================================
  

  // =================================================
  // SERIAL
  // =================================================
  Serial.print(
    "Published"
  );

  Serial.print(
    " | Moisture: "
  );

  Serial.print(
    currentMoisture
  );

  Serial.print("%");

  Serial.print(
    " | State: "
  );

  Serial.print(
    stateToString(
      soilState
    )
  );

  Serial.print(
    " | Pump: "
  );

  Serial.print(
    pumpState
      ? "ON"
      : "OFF"
  );

  Serial.print(
    " | Mode: "
  );

  Serial.print(
    manualMode
      ? "MANUAL"
      : "AUTO"
  );

  Serial.print(
    " | AutoReturn: "
  );

  Serial.print(
    autoReturnEnabled
      ? "ON"
      : "OFF"
  );

  Serial.print(
    " | Timeout: "
  );

  Serial.print(
    manualTimeout /
    60000UL
  );

  Serial.print(
    " min"
  );

  Serial.print(
    " | Emergency: "
  );

  Serial.println(
    emergencyStop
      ? "ON"
      : "OFF"
  );
}

// =================================================
// SETUP
// =================================================
void setup() {

  Serial.begin(
    115200
  );

  delay(1000);

  pinMode(
    SOIL_PIN,
    INPUT
  );
  pinMode(SOIL_PIN_2, INPUT);
  pinMode(SOIL_PIN_3, INPUT);

  pinMode(
    PUMP_PIN,
    OUTPUT
  );

  // Startup luôn tắt bơm
  digitalWrite(
    PUMP_PIN,
    LOW
  );

  pumpState = false;

  Serial.println();

  Serial.println(
    "=============================="
  );

  Serial.println(
    " SMART FARM IRRIGATION"
  );

  Serial.println(
    " ZONE 02"
  );

  Serial.println(
    "=============================="
  );

  Serial.println(
    "Default Mode: AUTO"
  );

  Serial.println(
    "Default Auto Return: ON"
  );

  Serial.println(
    "Default Manual Timeout: 15 minutes"
  );

  Serial.println(
    "Default Emergency: OFF"
  );

  // =================================================
  // WIFI
  // =================================================
  connectWiFi();

  // =================================================
  // =================================================
  

  // =================================================
  // MQTT
  // =================================================
  wifiClient.setInsecure();

  mqttClient.setCallback(
    mqttCallback
  );

  // MQTT connection keep-alive (seconds), configured before connect().
  mqttClient.setKeepAlive(30);
  mqttClient.setSocketTimeout(10);

  connectMQTT();

  // =================================================
  // =================================================
  
}

// =================================================
// LOOP
// =================================================
void loop() {

  // =================================================
  // 1. WIFI
  // =================================================
  if (
    WiFi.status() !=
    WL_CONNECTED
  ) {

    connectWiFi();
  }

  // =================================================
  // =================================================
  

  

  // =================================================
  // 3. MQTT
  // =================================================
  if (
    !mqttClient.connected()
  ) {

    connectMQTT();
  }

  mqttClient.loop();

  // Publish application-level heartbeat every 15 seconds.
  publishHeartbeat();

  unsigned long currentMillis =
    millis();

  // =================================================
  // 4. MANUAL AUTO RETURN
  // =================================================
  if (
    manualMode &&
    autoReturnEnabled &&
    currentMillis -
      manualStartMillis
      >= manualTimeout
  ) {

    Serial.println();

    Serial.println(
      "================================"
    );

    Serial.println(
      "MANUAL TIMEOUT -> RETURN TO AUTO"
    );

    setMode(false);

    Serial.println(
      "================================"
    );
  }

  // =================================================
  // 5. SENSOR EVERY 500 ms
  // =================================================
  if (
    currentMillis -
      previousSensorMillis
      >= SENSOR_INTERVAL
  ) {

    previousSensorMillis =
      currentMillis;

    readAllSensors();

    soilState =
      getSoilState(
        currentMoisture
      );

    // =================================================
    // =================================================

    // =================================================
    // EMERGENCY SAFETY
    // Emergency có ưu tiên cao nhất
    // =================================================
    if (emergencyStop) {

      // Nếu vì bất kỳ lý do nào pump đang ON
      // ép OFF ngay
      if (pumpState) {

        updatePump(false);
      }
    }

    // =================================================
    // AUTO CONTROL + HYSTERESIS
    // Chỉ chạy khi:
    // 1. AUTO
    // 2. Không Emergency
    // =================================================
    else if (!manualMode) {

      // Độ ẩm < 35% -> bật bơm
      if (
        currentMoisture <
        DRY_THRESHOLD
      ) {

        if (!pumpState) {

          updatePump(true);
        }
      }

      // Độ ẩm >= 60% -> tắt bơm
      else if (
        currentMoisture >=
        WET_THRESHOLD
      ) {

        if (pumpState) {

          updatePump(false);
        }
      }

      // 35 - 59%
      // Giữ nguyên trạng thái bơm
    }

    // =================================================
    // SERIAL
    // =================================================
    Serial.print(
      "Zone02"
    );

    Serial.print(
      " | Moisture: "
    );

    Serial.print(
      currentMoisture
    );

    Serial.print("%");

    Serial.print(
      " | State: "
    );

    Serial.print(
      stateToString(
        soilState
      )
    );

    Serial.print(
      " | Pump: "
    );

    Serial.print(
      pumpState
        ? "ON"
        : "OFF"
    );

    Serial.print(
      " | Mode: "
    );

    Serial.print(
      manualMode
        ? "MANUAL"
        : "AUTO"
    );

    Serial.print(
      " | AutoReturn: "
    );

    Serial.print(
      autoReturnEnabled
        ? "ON"
        : "OFF"
    );

    Serial.print(
      " | Timeout: "
    );

    Serial.print(
      manualTimeout /
      60000UL
    );

    Serial.print(
      " min"
    );

    Serial.print(
      " | Emergency: "
    );

    Serial.print(
      emergencyStop
        ? "ON"
        : "OFF"
    );

    Serial.print(
      " | WiFi: "
    );

    Serial.print(
      WiFi.status() ==
      WL_CONNECTED
        ? "CONNECTED"
        : "DISCONNECTED"
    );

    Serial.print(
      " | MQTT: "
    );

    Serial.print(
      mqttClient.connected()
        ? "CONNECTED"
        : "DISCONNECTED"
    );

    if (
      soilState ==
      VERY_DRY
    ) {

      Serial.print(
        " | WARNING: DAT QUA KHO"
      );
    }

    if (emergencyStop) {

      Serial.print(
        " | !!! EMERGENCY STOP !!!"
      );
    }

    Serial.println();
  }

  // =================================================
  // 6. PUBLISH EVERY 5 SECONDS
  // =================================================
  if (
    currentMillis -
      previousMQTTMillis
      >= MQTT_INTERVAL
  ) {

    previousMQTTMillis =
      currentMillis;

    publishData();
  }
}