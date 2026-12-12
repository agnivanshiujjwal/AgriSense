/*********************************************************************
 *  AGriSense Smart Agriculture Rover — PRO LEVEL FIRMWARE
 *  Target : ESP32-WROOM-32 (Arduino ESP32 Core 3.x)
 *  Display: 1.8" ST7735 TFT (SPI)
 *
 *  REMOVED: GPS, Rain, Leaf, Buzzer, Front LED
 *  ADDED  : Push button page control + auto-return to Idle Face
 *
 *  TFT : VCC=3.3V GND=GND SCK=16 MOSI=17 DC=22 CS=1 RST=18
 *  BTN : GPIO2 -> GND (internal pull-up, active LOW)
 *********************************************************************/

//====================================================================
// 1. LIBRARIES
//====================================================================
#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7735.h>
#include <DHT.h>
#include <OneWire.h>
#include <DallasTemperature.h>
#include <ESP32Servo.h>
#include <WiFi.h>
#include <WebServer.h>

//====================================================================
// 2. PIN DEFINITIONS  (corrected)
//====================================================================
// L298N
#define PIN_ENA    19
#define PIN_IN1    27
#define PIN_IN2     4
#define PIN_IN3    15
#define PIN_IN4    23
#define PIN_ENB    21

// Servo
#define PIN_SERVO  12

// Ultrasonic
#define PIN_TRIG   25
#define PIN_ECHO   26

// Sensors
#define PIN_DHT11    13
#define PIN_DS18B20  14
#define PIN_SOIL     34
#define PIN_MQ2      32
#define PIN_MQ135    33

// TFT SPI (your actual wiring)
#define PIN_TFT_SCK   16
#define PIN_TFT_MOSI  17
#define PIN_TFT_DC    22
#define PIN_TFT_CS     1
#define PIN_TFT_RST   18
#define PIN_TFT_MISO  -1

// Push button
#define BTN_PIN        2     // GPIO2 -> GND (INPUT_PULLUP)

//====================================================================
// 3. TFT CONFIGURATION
//====================================================================
SPIClass tftSPI(HSPI);
Adafruit_ST7735 tft(&tftSPI, PIN_TFT_CS, PIN_TFT_DC, PIN_TFT_RST);

#define COL_BG      ST77XX_BLACK
#define COL_TITLE   ST77XX_GREEN
#define COL_LABEL   ST77XX_CYAN
#define COL_VALUE   ST77XX_WHITE
#define COL_OK      ST77XX_GREEN
#define COL_WARN    ST77XX_YELLOW
#define COL_ERR     ST77XX_RED
#define COL_BORDER  ST77XX_BLUE
#define COL_FACE    ST77XX_WHITE

//====================================================================
// 4. SENSOR CONFIGURATION
//====================================================================
#define DHT_TYPE DHT11
DHT dht(PIN_DHT11, DHT_TYPE);

OneWire oneWire(PIN_DS18B20);
DallasTemperature ds18b20(&oneWire);

#define SOIL_DRY_RAW   3000
#define SOIL_WET_RAW   1200

#define TEMP_MIN -20.0f
#define TEMP_MAX  80.0f
#define HUM_MIN    0.0f
#define HUM_MAX  100.0f
#define DS18_DISCONNECTED_VAL -127.0f

//====================================================================
// 5. MOTOR CONFIGURATION
//====================================================================
#define PWM_FREQ       2000
#define PWM_RES_BITS   8
#define MOTOR_MAX_DUTY 255

//====================================================================
// 6. SERVO CONFIGURATION
//====================================================================
Servo scanServo;
#define SERVO_MIN_ANGLE 0
#define SERVO_MAX_ANGLE 180
#define SERVO_HOME_ANGLE 90

//====================================================================
// 7. DATA STRUCTURES
//====================================================================
struct SensorData {
  float temperature;      bool  tempValid;
  float humidity;         bool  humValid;
  float soilTemperature;  bool  soilTempValid;
  int   soilRaw;
  float soilMoisture;     bool  soilValid;
  int   mq2;
  int   mq135;
  bool  gasValid;

  String motorState;
  int    speedPercent;
  long   obstacleDistanceCm;
  bool   obstacleValid;
  int    servoAngle;
  String missionState;

  unsigned long timestamp;
};

SensorData sensorData;

//====================================================================
// 8. GLOBAL STATE
//====================================================================
unsigned long tLastDHT        = 0;
unsigned long tLastDS18       = 0;
unsigned long tLastSoil       = 0;
unsigned long tLastGas        = 0;
unsigned long tLastObstacle   = 0;
unsigned long tLastTFTRefresh = 0;

const unsigned long INT_DHT      = 2000;
const unsigned long INT_DS18     = 1500;
const unsigned long INT_SOIL     = 800;
const unsigned long INT_GAS      = 800;
const unsigned long INT_OBSTACLE = 150;
const unsigned long INT_TFT      = 350;

// ---- Pages ----
#define PAGE_FACE   0
#define PAGE_HOME   1
#define PAGE_ENV    2
#define PAGE_AIR    3
#define PAGE_ROVER  4
#define PAGE_SYSTEM 5
#define TOTAL_PAGES 6

uint8_t currentPage      = PAGE_FACE;
uint8_t previousPageDrawn = 255;

// ---- Idle face timing ----
unsigned long lastUserActivity = 0;
const unsigned long IDLE_TIMEOUT_MS = 25000UL;   // 25 s

// ---- Button debouncing ----
bool          lastBtnReading     = HIGH;
bool          stableBtnState     = HIGH;
unsigned long lastBtnChangeTime  = 0;
const unsigned long DEBOUNCE_MS  = 250;

// ---- Wi-Fi ----
const char* AP_SSID = "AgriSense Rover";
const char* AP_PASS = "AgriSense123";
WebServer server(80);

const long OBSTACLE_STOP_DISTANCE_CM = 20;
bool autonomousModeActive = false;

//====================================================================
// 9. SENSOR FUNCTIONS
//====================================================================
void updateDHT() {
  float h = dht.readHumidity();
  float t = dht.readTemperature();
  if (isnan(h) || isnan(t) || t < TEMP_MIN || t > TEMP_MAX ||
      h < HUM_MIN || h > HUM_MAX) {
    sensorData.tempValid = false;
    sensorData.humValid  = false;
  } else {
    sensorData.temperature = t;
    sensorData.humidity    = h;
    sensorData.tempValid   = true;
    sensorData.humValid    = true;
  }
}

void updateDS18B20() {
  ds18b20.requestTemperatures();
  float t = ds18b20.getTempCByIndex(0);
  if (t == DS18_DISCONNECTED_VAL || t < TEMP_MIN || t > TEMP_MAX) {
    sensorData.soilTempValid = false;
  } else {
    sensorData.soilTemperature = t;
    sensorData.soilTempValid   = true;
  }
}

void updateSoil() {
  int raw = analogRead(PIN_SOIL);
  sensorData.soilRaw = raw;
  float pct = ((float)(SOIL_DRY_RAW - raw) /
               (float)(SOIL_DRY_RAW - SOIL_WET_RAW)) * 100.0f;
  if (pct < 0)   pct = 0;
  if (pct > 100) pct = 100;
  sensorData.soilMoisture = pct;
  sensorData.soilValid    = true;
}

void updateGas() {
  sensorData.mq2      = analogRead(PIN_MQ2);
  sensorData.mq135    = analogRead(PIN_MQ135);
  sensorData.gasValid = true;
}

//====================================================================
// 10. PUSH BUTTON
//====================================================================
void buttonBegin() {
  pinMode(BTN_PIN, INPUT_PULLUP);
  lastBtnReading    = digitalRead(BTN_PIN);
  stableBtnState    = lastBtnReading;
  lastBtnChangeTime = millis();
  lastUserActivity  = millis();
}

// Returns true once per real press (debounced falling edge)
bool buttonPressed() {
  bool reading = digitalRead(BTN_PIN);
  if (reading != lastBtnReading) {
    lastBtnChangeTime = millis();
    lastBtnReading    = reading;
  }
  if ((millis() - lastBtnChangeTime) > DEBOUNCE_MS) {
    if (reading != stableBtnState) {
      stableBtnState = reading;
      if (stableBtnState == LOW) return true;
    }
  }
  return false;
}

//====================================================================
// 11. TFT
//====================================================================
void drawField(int16_t x, int16_t y, int16_t w, int16_t h,
               const String &text, uint16_t fg, uint8_t textSize) {
  tft.fillRect(x, y, w, h, COL_BG);
  tft.setCursor(x, y);
  tft.setTextColor(fg, COL_BG);
  tft.setTextSize(textSize);
  tft.print(text);
}

void drawPageChrome(const char* title) {
  tft.fillScreen(COL_BG);
  tft.drawRect(0, 0, tft.width(), tft.height(), COL_BORDER);
  tft.setTextSize(1);
  tft.setTextColor(COL_TITLE, COL_BG);
  tft.setCursor(6, 4);
  tft.print(title);
  tft.setTextColor(COL_LABEL, COL_BG);
  tft.setCursor(tft.width() - 30, 4);
  tft.printf("%d/5", currentPage);
  tft.drawFastHLine(2, 14, tft.width() - 4, COL_BORDER);
}

String fmt1(float v) {
  char buf[16];
  dtostrf(v, 0, 1, buf);
  return String(buf);
}

// ---------- IDLE FACE ----------
void drawFacePage() {
  tft.fillScreen(COL_BG);

  int cx = 80;
  int cy = 64;

  // Left eye - rounded vertical bar
  tft.fillRoundRect(cx - 42, cy - 32, 26, 46, 12, COL_FACE);
  // Right eye
  tft.fillRoundRect(cx + 16, cy - 32, 26, 46, 12, COL_FACE);

  // Smile - filled curve using stacked horizontal lines of a circle arc
  int smileCy = cy + 6;
  int radius  = 22;
  for (int y = 0; y < 8; y++) {
    // half-circle arc: for each y offset, compute x half-width
    int dy = y;                                  // how far down from arc top
    int yy = smileCy + dy;
    // Radius for this slice of the smile (outer/inner)
    float t = (float)dy / 8.0f;
    int r = radius - (int)(t * 4.0f);
    int halfW = (int)sqrt((float)(r * r) - (float)((r - dy) * (r - dy)));
    if (halfW < 1) halfW = 1;
    // keep the smile shape - only draw lower half
    if (dy <= 4) {
      tft.drawFastHLine(cx - halfW, yy, halfW * 2, COL_FACE);
    }
  }

  // Bottom hint
  tft.setTextColor(COL_BORDER, COL_BG);
  tft.setTextSize(1);
  tft.setCursor(20, 116);
  tft.print("IDLE - press to wake");
}

// ---------- PAGE 1 : HOME ----------
void drawPageHome() {
  drawPageChrome("AGRISENSE - HOME");
  tft.setTextSize(1);
  tft.setTextColor(COL_LABEL, COL_BG);
  tft.setCursor(6, 18);
  tft.print("SMART AGRICULTURE ROVER");

  tft.setCursor(6, 32); tft.print("TEMP");
  tft.setCursor(6, 52); tft.print("HUM");
  tft.setCursor(6, 72); tft.print("SOIL");
  tft.setCursor(6, 92); tft.print("SOIL TEMP");

  tft.setCursor(96, 32); tft.print("ROVER");
  tft.setCursor(96, 52); tft.print("SPEED");
}

void refreshPageHome() {
  drawField(46, 30, 45, 16,
            sensorData.tempValid ? fmt1(sensorData.temperature) + "C" : "N/A",
            COL_VALUE, 2);
  drawField(46, 50, 45, 16,
            sensorData.humValid ? fmt1(sensorData.humidity) + "%" : "N/A",
            COL_VALUE, 2);
  drawField(46, 70, 45, 16,
            sensorData.soilValid ? fmt1(sensorData.soilMoisture) + "%" : "N/A",
            COL_VALUE, 2);
  drawField(6, 102, 100, 16,
            sensorData.soilTempValid ? fmt1(sensorData.soilTemperature) + "C" : "N/A",
            COL_VALUE, 2);

  drawField(115, 30, 42, 12, sensorData.motorState, COL_OK, 1);
  drawField(115, 50, 42, 12, String(sensorData.speedPercent) + "%", COL_OK, 1);
}

// ---------- PAGE 2 : ENVIRONMENT ----------
void drawPageEnvironment() {
  drawPageChrome("ENVIRONMENT");
  tft.setTextSize(1); tft.setTextColor(COL_LABEL, COL_BG);
  tft.setCursor(6, 22);  tft.print("TEMP");
  tft.setCursor(6, 42);  tft.print("HUMIDITY");
  tft.setCursor(6, 62);  tft.print("SOIL TEMP");
  tft.setCursor(6, 82);  tft.print("SOIL");
  tft.setCursor(6, 104); tft.print("RAW ADC");
}

void refreshPageEnvironment() {
  drawField(80, 20, 70, 14,
            sensorData.tempValid ? fmt1(sensorData.temperature) + " C" : "N/A",
            COL_VALUE, 1);
  drawField(80, 40, 70, 14,
            sensorData.humValid ? fmt1(sensorData.humidity) + " %" : "N/A",
            COL_VALUE, 1);
  drawField(80, 60, 70, 14,
            sensorData.soilTempValid ? fmt1(sensorData.soilTemperature) + " C" : "N/A",
            COL_VALUE, 1);
  drawField(80, 80, 70, 14,
            sensorData.soilValid ? fmt1(sensorData.soilMoisture) + " %" : "N/A",
            COL_VALUE, 1);
  drawField(60, 104, 100, 12, String(sensorData.soilRaw), COL_LABEL, 1);
}

// ---------- PAGE 3 : AIR ----------
void drawPageAir() {
  drawPageChrome("AIR / GAS MONITOR");
  tft.setTextSize(1); tft.setTextColor(COL_LABEL, COL_BG);
  tft.setCursor(6, 22);  tft.print("MQ2  (raw ADC)");
  tft.setCursor(6, 60);  tft.print("MQ135 (raw ADC)");
}

void refreshPageAir() {
  drawField(6, 34, 148, 20, String(sensorData.mq2),   COL_VALUE, 3);
  drawField(6, 72, 148, 20, String(sensorData.mq135), COL_VALUE, 3);
  drawField(6, 104, 148, 12,
            sensorData.gasValid ? "ACTIVE" : "NO SENSOR",
            sensorData.gasValid ? COL_OK : COL_ERR, 1);
}

// ---------- PAGE 4 : ROVER ----------
void drawPageRover() {
  drawPageChrome("ROVER STATUS");
  tft.setTextSize(1); tft.setTextColor(COL_LABEL, COL_BG);
  tft.setCursor(6, 20); tft.print("MOTOR");
  tft.setCursor(6, 40); tft.print("SPEED");
  tft.setCursor(6, 60); tft.print("DIST");
  tft.setCursor(6, 80); tft.print("SERVO");
  tft.setCursor(6, 100); tft.print("MISSION");
}

void refreshPageRover() {
  drawField(70, 18, 86, 14, sensorData.motorState, COL_VALUE, 1);
  drawField(70, 38, 86, 14, String(sensorData.speedPercent) + " %", COL_VALUE, 1);

  String distTxt = sensorData.obstacleValid
                   ? (String(sensorData.obstacleDistanceCm) + " cm")
                   : "N/A";
  uint16_t distCol = (sensorData.obstacleValid &&
                      sensorData.obstacleDistanceCm < OBSTACLE_STOP_DISTANCE_CM)
                     ? COL_ERR : COL_VALUE;
  drawField(70, 58, 86, 14, distTxt, distCol, 1);

  drawField(70, 78, 86, 14, String(sensorData.servoAngle) + " deg", COL_VALUE, 1);
  drawField(6, 112, 148, 14, sensorData.missionState, COL_OK, 1);
}

// ---------- PAGE 5 : SYSTEM ----------
void drawPageSystem() {
  drawPageChrome("SYSTEM STATUS");
}

void refreshPageSystem() {
  drawField(6, 18, 148, 10, "ESP32: OK", COL_OK, 1);
  drawField(6, 30, 148, 10,
            String("WIFI: AP  IP: ") + WiFi.softAPIP().toString(),
            COL_LABEL, 1);

  drawField(6, 44, 70, 10, sensorData.tempValid ? "DHT : OK" : "DHT : ERR",
            sensorData.tempValid ? COL_OK : COL_ERR, 1);
  drawField(80, 44, 70, 10,
            sensorData.soilTempValid ? "DS18: OK" : "DS18: ERR",
            sensorData.soilTempValid ? COL_OK : COL_ERR, 1);

  drawField(6, 56, 70, 10, sensorData.soilValid ? "SOIL: OK" : "SOIL: ERR",
            sensorData.soilValid ? COL_OK : COL_ERR, 1);
  drawField(80, 56, 70, 10, sensorData.gasValid ? "MQ  : OK" : "MQ  : ERR",
            sensorData.gasValid ? COL_OK : COL_ERR, 1);

  drawField(6, 72, 148, 10,
            "HEAP: " + String(ESP.getFreeHeap() / 1024) + " KB",
            COL_LABEL, 1);

  unsigned long s  = millis() / 1000;
  unsigned long hh = s / 3600;
  unsigned long mm = (s % 3600) / 60;
  unsigned long ss = s % 60;
  char upt[16];
  snprintf(upt, sizeof(upt), "%02lu:%02lu:%02lu", hh, mm, ss);
  drawField(6, 88, 148, 12, String("UPTIME: ") + upt, COL_LABEL, 1);
}

// Dispatch
void drawPageStatic(uint8_t page) {
  switch (page) {
    case PAGE_FACE:   drawFacePage();        break;
    case PAGE_HOME:   drawPageHome();        break;
    case PAGE_ENV:    drawPageEnvironment(); break;
    case PAGE_AIR:    drawPageAir();         break;
    case PAGE_ROVER:  drawPageRover();       break;
    case PAGE_SYSTEM: drawPageSystem();      break;
  }
}

void refreshPageDynamic(uint8_t page) {
  switch (page) {
    case PAGE_FACE:   /* nothing to refresh - static face */ break;
    case PAGE_HOME:   refreshPageHome();        break;
    case PAGE_ENV:    refreshPageEnvironment(); break;
    case PAGE_AIR:    refreshPageAir();         break;
    case PAGE_ROVER:  refreshPageRover();       break;
    case PAGE_SYSTEM: refreshPageSystem();      break;
  }
}

void tftScheduler() {
  unsigned long now = millis();

  // Full redraw when page changes
  if (currentPage != previousPageDrawn) {
    drawPageStatic(currentPage);
    previousPageDrawn = currentPage;
    tLastTFTRefresh = now;
    return;
  }

  // Periodic value refresh
  if (now - tLastTFTRefresh >= INT_TFT) {
    tLastTFTRefresh = now;
    refreshPageDynamic(currentPage);
  }
}

// Handles button + idle timeout + automatic return to face
void pageControllerService() {
  unsigned long now = millis();

  // ---- Push button ----
  if (buttonPressed()) {
    lastUserActivity = now;
    if (currentPage == PAGE_FACE) {
      // Face -> jump straight into Home
      currentPage = PAGE_HOME;
    } else {
      // Cycle through dashboard pages (skip Face in the cycle)
      currentPage++;
      if (currentPage > PAGE_SYSTEM) currentPage = PAGE_HOME;
    }
    previousPageDrawn = 255;  // force full redraw
    return;
  }

  // ---- Auto-return to Idle Face ----
  bool roverAtRest = (sensorData.motorState == "STOP");
  if (roverAtRest &&
      currentPage != PAGE_FACE &&
      (now - lastUserActivity >= IDLE_TIMEOUT_MS)) {
    currentPage = PAGE_FACE;
    previousPageDrawn = 255;
  }
}

//====================================================================
// 12. MOTOR FUNCTIONS
//====================================================================
void setMotorSpeedPercent(int pct) {
  pct = constrain(pct, 0, 100);
  sensorData.speedPercent = pct;
  int duty = map(pct, 0, 100, 0, MOTOR_MAX_DUTY);
  ledcWrite(PIN_ENA, duty);
  ledcWrite(PIN_ENB, duty);
}

void motorForward() {
  digitalWrite(PIN_IN1, HIGH); digitalWrite(PIN_IN2, LOW);
  digitalWrite(PIN_IN3, HIGH); digitalWrite(PIN_IN4, LOW);
  sensorData.motorState = "FWD";
  lastUserActivity = millis();
}

void motorBackward() {
  digitalWrite(PIN_IN1, LOW); digitalWrite(PIN_IN2, HIGH);
  digitalWrite(PIN_IN3, LOW); digitalWrite(PIN_IN4, HIGH);
  sensorData.motorState = "REV";
  lastUserActivity = millis();
}

void motorLeft() {
  digitalWrite(PIN_IN1, LOW); digitalWrite(PIN_IN2, HIGH);
  digitalWrite(PIN_IN3, HIGH); digitalWrite(PIN_IN4, LOW);
  sensorData.motorState = "LEFT";
  lastUserActivity = millis();
}

void motorRight() {
  digitalWrite(PIN_IN1, HIGH); digitalWrite(PIN_IN2, LOW);
  digitalWrite(PIN_IN3, LOW); digitalWrite(PIN_IN4, HIGH);
  sensorData.motorState = "RIGHT";
  lastUserActivity = millis();
}

void motorStop() {
  digitalWrite(PIN_IN1, LOW); digitalWrite(PIN_IN2, LOW);
  digitalWrite(PIN_IN3, LOW); digitalWrite(PIN_IN4, LOW);
  sensorData.motorState = "STOP";
}

void motorsInit() {
  pinMode(PIN_IN1, OUTPUT);
  pinMode(PIN_IN2, OUTPUT);
  pinMode(PIN_IN3, OUTPUT);
  pinMode(PIN_IN4, OUTPUT);

  ledcAttach(PIN_ENA, PWM_FREQ, PWM_RES_BITS);
  ledcAttach(PIN_ENB, PWM_FREQ, PWM_RES_BITS);

  setMotorSpeedPercent(60);
}

// ---- Ultrasonic ----
long readUltrasonicCm() {
  digitalWrite(PIN_TRIG, LOW);
  delayMicroseconds(2);
  digitalWrite(PIN_TRIG, HIGH);
  delayMicroseconds(10);
  digitalWrite(PIN_TRIG, LOW);

  long duration = pulseIn(PIN_ECHO, HIGH, 25000);
  if (duration == 0) return -1;
  return duration / 58;
}

void obstacleScheduler() {
  unsigned long now = millis();
  if (now - tLastObstacle >= INT_OBSTACLE) {
    tLastObstacle = now;
    long d = readUltrasonicCm();
    if (d < 0) {
      sensorData.obstacleValid = false;
    } else {
      sensorData.obstacleDistanceCm = d;
      sensorData.obstacleValid = true;
      if (autonomousModeActive && d < OBSTACLE_STOP_DISTANCE_CM) {
        motorStop();
        sensorData.missionState = "AVOIDING";
      }
    }
  }
}

//====================================================================
// 13. MISSION
//====================================================================
void setMission(const String &name) { sensorData.missionState = name; }
void missionScheduler() { /* extend here with route/waypoint logic */ }

//====================================================================
// 14. WEB API
//====================================================================
String buildSensorsJson() {
  String j = "{";
  j += "\"temperature\":"   + (sensorData.tempValid     ? String(sensorData.temperature, 1)     : String("null")) + ",";
  j += "\"humidity\":"      + (sensorData.humValid      ? String(sensorData.humidity, 1)        : String("null")) + ",";
  j += "\"soil_temperature\":" + (sensorData.soilTempValid ? String(sensorData.soilTemperature, 1) : String("null")) + ",";
  j += "\"soil_raw\":"      + String(sensorData.soilRaw) + ",";
  j += "\"soil_moisture\":" + (sensorData.soilValid     ? String(sensorData.soilMoisture, 1)    : String("null")) + ",";
  j += "\"mq2\":"           + String(sensorData.mq2) + ",";
  j += "\"mq135\":"         + String(sensorData.mq135) + ",";
  j += "\"motor_state\":\"" + sensorData.motorState + "\",";
  j += "\"speed\":"         + String(sensorData.speedPercent) + ",";
  j += "\"obstacle_distance\":" + (sensorData.obstacleValid ? String(sensorData.obstacleDistanceCm) : String("null")) + ",";
  j += "\"servo_angle\":"   + String(sensorData.servoAngle) + ",";
  j += "\"mission\":\""     + sensorData.missionState + "\",";
  j += "\"uptime\":"        + String(millis() / 1000) + ",";
  j += "\"free_heap\":"     + String(ESP.getFreeHeap());
  j += "}";
  return j;
}

void handleRoot() {
  String html =
    "<!DOCTYPE html><html><head><title>AgriSense</title>"
    "<meta name='viewport' content='width=device-width,initial-scale=1'>"
    "<style>body{font-family:sans-serif;background:#111;color:#eee;text-align:center}"
    "button{font-size:18px;padding:12px 20px;margin:6px;border-radius:8px;border:none;background:#2e7d32;color:#fff}</style>"
    "</head><body><h2>AgriSense Rover</h2>"
    "<div><button onclick=\"fetch('/forward')\">FORWARD</button></div>"
    "<div><button onclick=\"fetch('/left')\">LEFT</button>"
    "<button onclick=\"fetch('/stop')\">STOP</button>"
    "<button onclick=\"fetch('/right')\">RIGHT</button></div>"
    "<div><button onclick=\"fetch('/backward')\">BACKWARD</button></div>"
    "<p><a href='/sensors' style='color:#8bc34a'>/sensors JSON</a></p>"
    "</body></html>";
  server.send(200, "text/html", html);
}

void handleForward()  { motorForward();  server.send(200, "text/plain", "OK"); }
void handleBackward() { motorBackward(); server.send(200, "text/plain", "OK"); }
void handleLeft()     { motorLeft();     server.send(200, "text/plain", "OK"); }
void handleRight()    { motorRight();    server.send(200, "text/plain", "OK"); }
void handleStop()     { motorStop();     server.send(200, "text/plain", "OK"); }

void handleSpeed() {
  if (server.hasArg("value")) {
    setMotorSpeedPercent(server.arg("value").toInt());
    server.send(200, "text/plain", "OK");
  } else server.send(400, "text/plain", "Missing value");
}

void handleServo() {
  if (server.hasArg("angle")) {
    int a = constrain(server.arg("angle").toInt(), SERVO_MIN_ANGLE, SERVO_MAX_ANGLE);
    scanServo.write(a);
    sensorData.servoAngle = a;
    server.send(200, "text/plain", "OK");
  } else server.send(400, "text/plain", "Missing angle");
}

void handleSensors() { server.send(200, "application/json", buildSensorsJson()); }

void webServerInit() {
  server.on("/",         handleRoot);
  server.on("/forward",  handleForward);
  server.on("/backward", handleBackward);
  server.on("/left",     handleLeft);
  server.on("/right",    handleRight);
  server.on("/stop",     handleStop);
  server.on("/speed",    handleSpeed);
  server.on("/servo",    handleServo);
  server.on("/sensors",  handleSensors);
  server.begin();
}

//====================================================================
// 15. SETUP
//====================================================================
void sensorDataInit() {
  sensorData.temperature = 0;  sensorData.tempValid = false;
  sensorData.humidity = 0;     sensorData.humValid  = false;
  sensorData.soilTemperature = 0; sensorData.soilTempValid = false;
  sensorData.soilRaw = 0; sensorData.soilMoisture = 0; sensorData.soilValid = false;
  sensorData.mq2 = 0; sensorData.mq135 = 0; sensorData.gasValid = false;
  sensorData.motorState = "STOP";
  sensorData.speedPercent = 60;
  sensorData.obstacleDistanceCm = -1; sensorData.obstacleValid = false;
  sensorData.servoAngle = SERVO_HOME_ANGLE;
  sensorData.missionState = "IDLE";
  sensorData.timestamp = 0;
}

void drawBootScreen() {
  tft.fillScreen(COL_BG);
  tft.setTextColor(COL_TITLE, COL_BG);
  tft.setTextSize(2);
  tft.setCursor(20, 30);
  tft.print("AGRISENSE");
  tft.setTextSize(1);
  tft.setTextColor(COL_LABEL, COL_BG);
  tft.setCursor(8, 55);
  tft.print("SMART AGRICULTURE ROVER");
  tft.setCursor(8, 80);
  tft.setTextColor(COL_WARN, COL_BG);
  tft.print("INITIALIZING...");
}

void drawSystemReady() {
  tft.setCursor(8, 100);
  tft.setTextColor(COL_OK, COL_BG);
  tft.print("SYSTEM READY");
  delay(700);
}

void setup() {
  Serial.begin(115200);
  delay(50);
  Serial.println("AgriSense booting...");

  sensorDataInit();

  // ---- TFT ----
  tftSPI.begin(PIN_TFT_SCK, PIN_TFT_MISO, PIN_TFT_MOSI, PIN_TFT_CS);
  tft.initR(INITR_BLACKTAB);
  tft.setRotation(1);
  drawBootScreen();

  // ---- Sensors ----
  dht.begin();
  ds18b20.begin();
  pinMode(PIN_SOIL,  INPUT);
  pinMode(PIN_MQ2,   INPUT);
  pinMode(PIN_MQ135, INPUT);

  // ---- Motors ----
  motorsInit();
  motorStop();

  // ---- Servo ----
  ESP32PWM::allocateTimer(2);
  scanServo.setPeriodHertz(50);
  scanServo.attach(PIN_SERVO, 500, 2400);
  scanServo.write(SERVO_HOME_ANGLE);

  // ---- Ultrasonic ----
  pinMode(PIN_TRIG, OUTPUT);
  pinMode(PIN_ECHO, INPUT);

  // ---- Push button ----
  buttonBegin();

  // ---- Wi-Fi ----
  WiFi.mode(WIFI_AP);
  WiFi.softAP(AP_SSID, AP_PASS);
  Serial.print("AP IP: "); Serial.println(WiFi.softAPIP());
  webServerInit();

  drawSystemReady();

  // ---- Show idle face on boot ----
  currentPage = PAGE_FACE;
  previousPageDrawn = 255;
  lastUserActivity = millis();
  Serial.println("AgriSense ready.");
}

//====================================================================
// 16. LOOP
//====================================================================
void loop() {
  unsigned long now = millis();

  // ---- Priority tasks ----
  obstacleScheduler();
  server.handleClient();

  // ---- Push button + idle face timeout ----
  pageControllerService();

  // ---- Scheduled sensor updates ----
  if (now - tLastDHT  >= INT_DHT)  { tLastDHT  = now; updateDHT(); }
  if (now - tLastDS18 >= INT_DS18) { tLastDS18 = now; updateDS18B20(); }
  if (now - tLastSoil >= INT_SOIL) { tLastSoil = now; updateSoil(); }
  if (now - tLastGas  >= INT_GAS)  { tLastGas  = now; updateGas(); }

  sensorData.timestamp = now;

  missionScheduler();
  tftScheduler();
}