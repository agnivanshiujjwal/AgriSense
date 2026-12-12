/*********************************************************************
 *  AGRISENSE SMART AGRICULTURE ROVER — FIRMWARE v5.0 "AUTOPILOT"
 *  Target : ESP32-WROOM-32 (Arduino ESP32 Core 3.x)
 *  Display: ST7735 128x160 TFT (SPI)
 *
 *  HARDWARE IS LOCKED. NO PIN CHANGES vs previous version.
 *  TFT : SCK=16 MOSI=17 DC=22 CS=1 RST=18
 *  BTN : GPIO2 -> GND (INPUT_PULLUP, active LOW)
 *
 *  v5.0 changes
 *   + Autopilot: brake -> back up -> servo scan -> pick clearest
 *     direction -> turn -> resume. Loop-breaker + U-turn at dead ends.
 *   + Speed-aware slow-down when an obstacle is approaching.
 *   + Collision guard for manual driving, optional hold-to-drive
 *     with a server-side dead-man timer.
 *   + TFT: flicker-free canvas face (eye tracking, saccades, mood
 *     transitions, pop-in, sparkles, glitch, thinking dots),
 *     live sonar radar page, faster servo page, wipe transition
 *     with a leading edge.
 *   + Web dashboard redesigned (readable in direct sunlight).
 *   ! Fixed: duplicate handler definitions (compile error), handlers
 *     that were never registered, face never changing mood live,
 *     rage-tap being overridden by a running page transition.
 *********************************************************************/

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
// 1. PIN MAP (LOCKED — DO NOT CHANGE)
//====================================================================
#define PIN_ENA    19
#define PIN_IN1    27
#define PIN_IN2     4
#define PIN_IN3    15
#define PIN_IN4    23
#define PIN_ENB    21

#define PIN_SERVO  12

#define PIN_TRIG   25
#define PIN_ECHO   26

#define PIN_DHT11    13
#define PIN_DS18B20  14
#define PIN_SOIL     34
#define PIN_MQ2      32
#define PIN_MQ135    33

#define PIN_TFT_SCK   16
#define PIN_TFT_MOSI  17
#define PIN_TFT_DC    22
#define PIN_TFT_CS     1
#define PIN_TFT_RST   18
#define PIN_TFT_MISO  -1

#define BTN_PIN 2

//====================================================================
// 2. TFT + COLOR LANGUAGE
//====================================================================
SPIClass tftSPI(HSPI);
Adafruit_ST7735 tft(&tftSPI, PIN_TFT_CS, PIN_TFT_DC, PIN_TFT_RST);

#define C_BG        0x0000
#define C_PANEL     0x0861
#define C_PANEL_HI  0x10C2
#define C_BORDER    0x0A8F
#define C_ACCENT    0x05FF
#define C_ACCENT_HI 0x07FF
#define C_BLUE      0x031F
#define C_BLUE_DIM  0x018C
#define C_WHITE     0xFFFF
#define C_GREY      0x8410
#define C_GREY_DIM  0x4208
#define C_OK        0x07E0
#define C_WARN      0xFFE0
#define C_ERR       0xF800
#define C_ORANGE    0xFD20
#define C_GRID      0x2104
#define C_TRAIL1    0x0575
#define C_TRAIL2    0x0390
#define C_TRAIL3    0x0230

// Face palette
#define C_EYE_WHITE  0xFFFF
#define C_EYE_CYAN   0x07FF
#define C_EYE_AMBER  0xFD20
#define C_PUPIL      0x0000

//====================================================================
// 3. SENSOR CONFIG
//====================================================================
#define DHT_TYPE DHT11
DHT dht(PIN_DHT11, DHT_TYPE);
OneWire oneWire(PIN_DS18B20);
DallasTemperature ds18b20(&oneWire);

#define SOIL_DRY_RAW   3000
#define SOIL_WET_RAW   1200
#define TEMP_MIN      -20.0f
#define TEMP_MAX       80.0f
#define HUM_MIN         0.0f
#define HUM_MAX       100.0f
#define DS18_DISCONNECTED_VAL -127.0f

//====================================================================
// 4. MOTOR / SERVO CONFIG
//====================================================================
#define PWM_FREQ       2000
#define PWM_RES_BITS   8
#define MOTOR_MAX_DUTY 255

Servo scanServo;
#define SERVO_MIN_ANGLE  10
#define SERVO_MAX_ANGLE  170
#define SERVO_HOME_ANGLE 90

// Which way does a HIGH servo angle point? 1 = toward the rover's LEFT.
// If the radar / turns are mirrored on your build, flip this to 0.
#define SERVO_HIGH_IS_LEFT 1

//====================================================================
// 5. CENTRAL ROVER STATE MODEL
//====================================================================
struct RoverState {
  float temperature;      bool  tempValid;
  float humidity;         bool  humValid;
  float soilTemperature;  bool  soilTempValid;
  int   soilRaw;
  float soilMoisture;     bool  soilValid;
  int   mq2;
  int   mq135;
  bool  gasValid;
  long  obstacleDistanceCm;
  bool  obstacleValid;

  String motorState;
  int    speedPercent;
  int    speedDisplayed;
  int    servoAngle;

  String missionState;
  String moodString;
  uint8_t page;
  unsigned long timestamp;
};

RoverState R;
float speedExact = 60.0f;
int   curDutyPct = 0;

const int  ALERT_HUM_HIGH     = 85;
const int  ALERT_SOIL_LOW     = 25;
const long OBSTACLE_WARN_CM   = 20;
const int  MQ_ALERT_THRESHOLD = 2500;

//====================================================================
// 6. SCHEDULING
//====================================================================
unsigned long tLastDHT=0, tLastDS18=0, tLastSoil=0, tLastGas=0;
unsigned long tLastObstacle=0, tLastFaceAnim=0;
unsigned long tLastSpeedAnim=0;
unsigned long tLastTFTRefresh=0;

const unsigned long INT_DHT        = 2000;
const unsigned long INT_DS18       = 1500;
const unsigned long INT_SOIL       = 800;
const unsigned long INT_GAS        = 800;
const unsigned long INT_OBSTACLE   = 150;
const unsigned long INT_OBSTACLE_AUTO = 70;
const unsigned long INT_TFT        = 250;
const unsigned long INT_FACE_ANIM  = 20;
const unsigned long INT_SPEED_ANIM = 25;
const unsigned long INT_TFT_FAST   = 25;
const unsigned long INT_RADAR      = 45;

//====================================================================
// 7. PAGE SYSTEM
//====================================================================
#define PAGE_FACE   0
#define PAGE_HOME   1
#define PAGE_ENV    2
#define PAGE_AIR    3
#define PAGE_ROVER  4
#define PAGE_SERVO  5
#define PAGE_SYSTEM 6
#define TOTAL_PAGES 7

uint8_t currentPage       = PAGE_FACE;
uint8_t previousPageDrawn = 255;

bool          inTransition   = false;
unsigned long transitionStart= 0;
uint8_t       transitionFrom = 0;
uint8_t       transitionTo   = 0;
int           transitionCols = 0;
const unsigned long TRANSITION_MS = 220;
#define TRANSITION_COLS 8

//====================================================================
// 8. FACE / MOOD
//====================================================================
enum FaceMood {
  MOOD_IDLE,      // calm neutral
  MOOD_ACTIVE,    // driving
  MOOD_HAPPY,     // all good / just dodged something
  MOOD_SURPRISED, // obstacle close
  MOOD_ANGRY,     // rage taps
  MOOD_ERROR,     // sensor failure
  MOOD_SCAN       // thinking: scanning for a path
};
FaceMood      faceMood       = MOOD_IDLE;
unsigned long angryStartTime = 0;
unsigned long moodChangedAt  = 0;
unsigned long happyUntil     = 0;
unsigned long sensorFailSince= 0;
const unsigned long MOOD_HOLD_MS = 700;

bool          blinking        = false;
unsigned long nextBlinkTime   = 0;
const unsigned long BLINK_MIN_INTERVAL_MS = 2500;
const unsigned long BLINK_MAX_INTERVAL_MS = 6000;

bool          lastTouchState    = false;
bool          stableTouchState  = false;
unsigned long lastTouchChangeMs = 0;
const unsigned long TOUCH_DEBOUNCE_MS = 90;

#define RAGE_TAP_COUNT   7
const unsigned long RAGE_WINDOW_MS   = 4000UL;
const unsigned long RAGE_DURATION_MS = 3000UL;
unsigned long tapTimes[RAGE_TAP_COUNT];
uint8_t       tapIndex  = 0;
uint8_t       tapFilled = 0;

unsigned long lastUserActivity = 0;
const unsigned long IDLE_TIMEOUT_MS = 25000UL;

//====================================================================
// 9. WI-FI / WEB
//====================================================================
const char* AP_SSID = "AgriSense Rover";
const char* AP_PASS = "hello ujjwal";
WebServer server(80);

//====================================================================
// 9b. AUTOPILOT / RADAR CONFIG + STATE
//====================================================================
const long OBSTACLE_STOP_DISTANCE_CM = 20;   // brake at or below this
const long OBSTACLE_SLOW_DISTANCE_CM = 45;   // start easing off here
const long OBSTACLE_PANIC_CM         = 10;   // skip confirmation, brake now
const long GUARD_STOP_CM             = 12;   // manual collision guard
const long SCAN_NOECHO_CM            = 250;  // "no echo" counts as open space
const long SCAN_CLEAR_MIN_CM         = 30;   // below this = dead end

const uint8_t       AVOID_CONFIRM_HITS = 2;  // consecutive close readings
const unsigned long AVOID_BRAKE_MS     = 250;
const unsigned long AVOID_BACKUP_MS    = 350;
const unsigned long SCAN_SETTLE_MS     = 320;
const unsigned long AVOID_RECENTER_MS  = 250;
const unsigned long TURN_MS_PER_DEG    = 7;     // CALIBRATE on your chassis
const unsigned long UTURN_MS           = 1300;  // CALIBRATE: ~180 deg spin
const unsigned long TURN_MIN_MS        = 150;
const unsigned long TURN_MAX_MS        = 1200;
const int           TURN_MIN_DUTY_PCT  = 55;

#define SCAN_N 7
const int SCAN_ANGLES[SCAN_N] = {20, 45, 70, 90, 110, 135, 160};

enum AvoidState : uint8_t {
  AV_CRUISE = 0, AV_BRAKE, AV_BACKUP, AV_SCAN_MOVE,
  AV_SCAN_READ, AV_DECIDE, AV_TURN, AV_RECENTER
};

bool          autonomousModeActive = false;
bool          autoServoScanActive  = false;   // manual radar sweep
bool          guardActive          = true;
bool          holdModeActive       = false;
unsigned long tLastDriveCmd        = 0;

AvoidState    avoidState   = AV_CRUISE;
unsigned long avoidT       = 0;
uint8_t       scanIdx      = 0;
long          scanDist[SCAN_N];
int           turnDir      = 0;      // +1 left, -1 right
unsigned long turnDurMs    = 0;
uint8_t       closeHits    = 0;      // consecutive "object ahead" evidence
uint16_t      avoidCount   = 0;
uint8_t       recentAvoids = 0;
unsigned long lastAvoidMs  = 0;
char          lastTurn[8]  = "NONE";

int           autoScanDirection = 1;
const int     autoScanStep = 5;
unsigned long tLastAutoScan = 0;
const unsigned long INT_AUTO_SCAN = 70;

// Sonar memory: one bin per 10 degrees (10..170)
#define SWEEP_BINS       17
#define SWEEP_ANGLE_MIN  10
#define SWEEP_ANGLE_STEP 10
int16_t       sweepDist[SWEEP_BINS];
unsigned long sweepStamp[SWEEP_BINS];

//====================================================================
// FORWARD DECLARATIONS
//====================================================================
void  motorForward();
void  motorBackward();
void  motorLeft();
void  motorRight();
void  motorStop();
void  setMotorSpeedPercent(int pct);
long  readUltrasonicCm();

//====================================================================
// 10. SENSOR UPDATE FUNCTIONS
//====================================================================
void updateDHT() {
  float h = dht.readHumidity();
  float t = dht.readTemperature();
  if (isnan(h) || isnan(t) || t < TEMP_MIN || t > TEMP_MAX || h < HUM_MIN || h > HUM_MAX) {
    R.tempValid = false; R.humValid = false;
  } else {
    R.temperature = t; R.humidity = h;
    R.tempValid = true; R.humValid = true;
  }
}

void updateDS18B20() {
  ds18b20.requestTemperatures();
  float t = ds18b20.getTempCByIndex(0);
  if (t == DS18_DISCONNECTED_VAL || t < TEMP_MIN || t > TEMP_MAX) {
    R.soilTempValid = false;
  } else {
    R.soilTemperature = t;
    R.soilTempValid   = true;
  }
}

void updateSoil() {
  int raw = analogRead(PIN_SOIL);
  R.soilRaw = raw;
  float pct = ((float)(SOIL_DRY_RAW - raw) / (float)(SOIL_DRY_RAW - SOIL_WET_RAW)) * 100.0f;
  if (pct < 0) pct = 0;
  if (pct > 100) pct = 100;
  R.soilMoisture = pct;
  R.soilValid    = true;
}

void updateGas() {
  R.mq2   = analogRead(PIN_MQ2);
  R.mq135 = analogRead(PIN_MQ135);
  R.gasValid = true;
}

//====================================================================
// 11. BUTTON
//====================================================================
void touchSensorBegin() {
  randomSeed(analogRead(PIN_SOIL) ^ micros());
  pinMode(BTN_PIN, INPUT_PULLUP);
  lastTouchState = false;
  stableTouchState = false;
  lastTouchChangeMs = millis();
  lastUserActivity = millis();
  for (uint8_t i = 0; i < RAGE_TAP_COUNT; i++) tapTimes[i] = 0;
  tapIndex = 0; tapFilled = 0;
}

bool touchPressed() {
  bool reading = (digitalRead(BTN_PIN) == LOW);
  if (reading != lastTouchState) {
    lastTouchChangeMs = millis();
    lastTouchState = reading;
  }
  if ((millis() - lastTouchChangeMs) > TOUCH_DEBOUNCE_MS) {
    if (reading != stableTouchState) {
      stableTouchState = reading;
      if (stableTouchState) return true;
    }
  }
  return false;
}

bool registerTapAndCheckRage() {
  unsigned long now = millis();
  tapTimes[tapIndex] = now;
  tapIndex = (tapIndex + 1) % RAGE_TAP_COUNT;
  if (tapFilled < RAGE_TAP_COUNT) tapFilled++;
  if (tapFilled == RAGE_TAP_COUNT) {
    unsigned long oldest = tapTimes[tapIndex];
    if (now - oldest <= RAGE_WINDOW_MS) { tapFilled = 0; return true; }
  }
  return false;
}

//====================================================================
// 12. MOTORS / SERVO / ULTRASONIC PRIMITIVES
//====================================================================
void applyDutyPercent(int pct) {
  pct = constrain(pct, 0, 100);
  curDutyPct = pct;
  int duty = map(pct, 0, 100, 0, MOTOR_MAX_DUTY);
  ledcWrite(PIN_ENA, duty);
  ledcWrite(PIN_ENB, duty);
}

void setMotorSpeedPercent(int pct) {
  pct = constrain(pct, 0, 100);
  R.speedPercent = pct;
  applyDutyPercent(pct);
}

void motorForward()  { digitalWrite(PIN_IN1,HIGH);digitalWrite(PIN_IN2,LOW); digitalWrite(PIN_IN3,HIGH);digitalWrite(PIN_IN4,LOW); R.motorState="FWD";   lastUserActivity=millis(); }
void motorBackward() { digitalWrite(PIN_IN1,LOW); digitalWrite(PIN_IN2,HIGH);digitalWrite(PIN_IN3,LOW); digitalWrite(PIN_IN4,HIGH);R.motorState="REV";   lastUserActivity=millis(); }
void motorLeft()     { digitalWrite(PIN_IN1,LOW); digitalWrite(PIN_IN2,HIGH);digitalWrite(PIN_IN3,HIGH);digitalWrite(PIN_IN4,LOW); R.motorState="LEFT";  lastUserActivity=millis(); }
void motorRight()    { digitalWrite(PIN_IN1,HIGH);digitalWrite(PIN_IN2,LOW); digitalWrite(PIN_IN3,LOW); digitalWrite(PIN_IN4,HIGH);R.motorState="RIGHT"; lastUserActivity=millis(); }
void motorStop()     { digitalWrite(PIN_IN1,LOW); digitalWrite(PIN_IN2,LOW); digitalWrite(PIN_IN3,LOW); digitalWrite(PIN_IN4,LOW); R.motorState="STOP"; }

void motorsInit() {
  pinMode(PIN_IN1, OUTPUT); pinMode(PIN_IN2, OUTPUT);
  pinMode(PIN_IN3, OUTPUT); pinMode(PIN_IN4, OUTPUT);
  ledcAttach(PIN_ENA, PWM_FREQ, PWM_RES_BITS);
  ledcAttach(PIN_ENB, PWM_FREQ, PWM_RES_BITS);
  setMotorSpeedPercent(60);
  R.speedDisplayed = 60;
  speedExact = 60.0f;
}

void servoGoto(int a) {
  a = constrain(a, SERVO_MIN_ANGLE, SERVO_MAX_ANGLE);
  R.servoAngle = a;
  scanServo.write(a);
}

static void setMission(const char* s) {
  if (R.missionState != s) R.missionState = s;
}

static bool angleIsLeft(int a) {
  return SERVO_HIGH_IS_LEFT ? (a > 90) : (a < 90);
}

long readUltrasonicCm() {
  digitalWrite(PIN_TRIG, LOW);  delayMicroseconds(2);
  digitalWrite(PIN_TRIG, HIGH); delayMicroseconds(10);
  digitalWrite(PIN_TRIG, LOW);
  long duration = pulseIn(PIN_ECHO, HIGH, 25000);
  if (duration == 0) return -1;
  long d = duration / 58;
  if (d > 400) return -1;
  if (d < 2) d = 2;
  return d;
}

// Median of 3 (used while scanning). "No echo" counts as open space.
static long readMedianCm(bool &anyEcho) {
  long v[3];
  anyEcho = false;
  for (int i = 0; i < 3; i++) {
    long d = readUltrasonicCm();
    if (d >= 0) anyEcho = true;
    v[i] = (d < 0) ? SCAN_NOECHO_CM : d;
    delay(8);
  }
  if (v[0] > v[1]) { long t = v[0]; v[0] = v[1]; v[1] = t; }
  if (v[1] > v[2]) { long t = v[1]; v[1] = v[2]; v[2] = t; }
  if (v[0] > v[1]) { long t = v[0]; v[0] = v[1]; v[1] = t; }
  return v[1];
}

//====================================================================
// 12b. SONAR MEMORY + OBSTACLE SAMPLING
//====================================================================
static void sweepRecord(int angle, long d) {
  int bi = (angle - SWEEP_ANGLE_MIN + SWEEP_ANGLE_STEP / 2) / SWEEP_ANGLE_STEP;
  if (bi < 0) bi = 0;
  if (bi >= SWEEP_BINS) bi = SWEEP_BINS - 1;
  sweepDist[bi]  = (d < 0) ? 999 : (int16_t)min(d, 998L);
  sweepStamp[bi] = millis();
}

static void sweepClear() {
  for (int i = 0; i < SWEEP_BINS; i++) { sweepDist[i] = -1; sweepStamp[i] = 0; }
}

void sampleObstacle() {
  long d = readUltrasonicCm();
  tLastObstacle = millis();
  if (d < 0) {
    R.obstacleValid = false;
    closeHits = 0;
  } else {
    R.obstacleDistanceCm = d;
    R.obstacleValid = true;
    if (d < OBSTACLE_STOP_DISTANCE_CM) { if (closeHits < 250) closeHits++; }
    else closeHits = 0;
  }
  sweepRecord(R.servoAngle, d);
}

void obstacleScheduler() {
  unsigned long now = millis();
  if (autoServoScanActive && !autonomousModeActive) return;   // sweep samples itself
  if (autonomousModeActive &&
      (avoidState == AV_SCAN_MOVE || avoidState == AV_SCAN_READ ||
       avoidState == AV_DECIDE    || avoidState == AV_TURN)) return;
  unsigned long gap = autonomousModeActive ? INT_OBSTACLE_AUTO : INT_OBSTACLE;
  if (now - tLastObstacle < gap) return;
  sampleObstacle();
}

//====================================================================
// 12c. MANUAL RADAR SWEEP
//====================================================================
void setSweep(bool on) {
  if (on == autoServoScanActive) return;
  autoServoScanActive = on;
  if (on) autoScanDirection = 1;
  else    servoGoto(SERVO_HOME_ANGLE);
}

void autoServoScanService() {
  if (!autoServoScanActive || autonomousModeActive) return;
  unsigned long now = millis();
  if (now - tLastAutoScan < INT_AUTO_SCAN) return;
  tLastAutoScan = now;

  int a = R.servoAngle + autoScanDirection * autoScanStep;
  if (a >= SERVO_MAX_ANGLE) { a = SERVO_MAX_ANGLE; autoScanDirection = -1; }
  else if (a <= SERVO_MIN_ANGLE) { a = SERVO_MIN_ANGLE; autoScanDirection = 1; }
  servoGoto(a);
  sampleObstacle();
}

//====================================================================
// 12d. AUTOPILOT  (brake -> back up -> scan -> decide -> turn -> resume)
//====================================================================
void setAutonomous(bool on) {
  if (on == autonomousModeActive) return;
  autonomousModeActive = on;
  avoidState = AV_CRUISE;
  closeHits = 0;
  recentAvoids = 0;
  if (on) {
    autoServoScanActive = false;
    servoGoto(SERVO_HOME_ANGLE);
    applyDutyPercent(R.speedPercent);
    motorForward();
    setMission("CRUISING");
  } else {
    motorStop();
    servoGoto(SERVO_HOME_ANGLE);
    applyDutyPercent(R.speedPercent);
    setMission("STANDBY");
  }
}

static int cruiseDutyPct() {
  int base = R.speedPercent;
  if (!R.obstacleValid || R.obstacleDistanceCm >= OBSTACLE_SLOW_DISTANCE_CM) return base;
  long dd = constrain(R.obstacleDistanceCm, OBSTACLE_STOP_DISTANCE_CM, OBSTACLE_SLOW_DISTANCE_CM);
  int scale = (int)map(dd, OBSTACLE_STOP_DISTANCE_CM, OBSTACLE_SLOW_DISTANCE_CM, 55, 100);
  int p = base * scale / 100;
  if (p < 35) p = 35;
  if (p > base) p = base;
  return p;
}

static void beginScan(unsigned long now) {
  motorStop();
  for (int i = 0; i < SCAN_N; i++) scanDist[i] = SCAN_NOECHO_CM;
  scanIdx = 0;
  servoGoto(SCAN_ANGLES[0]);
  avoidState = AV_SCAN_MOVE;
  avoidT = now;
  closeHits = 0;
  setMission("SCANNING");
}

void autonomousAvoidanceService() {
  if (!autonomousModeActive) return;
  unsigned long now = millis();

  switch (avoidState) {

    case AV_CRUISE: {
      bool panic = R.obstacleValid && R.obstacleDistanceCm < OBSTACLE_PANIC_CM;
      if (closeHits >= AVOID_CONFIRM_HITS || panic) {
        motorStop();
        avoidState = AV_BRAKE;
        avoidT = now;
        setMission("BRAKING");
      } else {
        setMission("CRUISING");
        if (R.motorState != "FWD") motorForward();
        int p = cruiseDutyPct();
        if (p != curDutyPct) applyDutyPercent(p);
      }
      break;
    }

    case AV_BRAKE:
      if (now - avoidT >= AVOID_BRAKE_MS) {
        applyDutyPercent(max(R.speedPercent, TURN_MIN_DUTY_PCT));
        motorBackward();
        avoidState = AV_BACKUP;
        avoidT = now;
        setMission("BACKING UP");
      }
      break;

    case AV_BACKUP:
      if (now - avoidT >= AVOID_BACKUP_MS) beginScan(now);
      break;

    case AV_SCAN_MOVE:
      if (now - avoidT >= SCAN_SETTLE_MS) avoidState = AV_SCAN_READ;
      break;

    case AV_SCAN_READ: {
      bool echo;
      long d = readMedianCm(echo);
      scanDist[scanIdx] = d;
      R.obstacleDistanceCm = d;
      R.obstacleValid = echo;
      tLastObstacle = millis();
      sweepRecord(SCAN_ANGLES[scanIdx], echo ? d : -1);
      scanIdx++;
      if (scanIdx >= SCAN_N) {
        avoidState = AV_DECIDE;
      } else {
        servoGoto(SCAN_ANGLES[scanIdx]);
        avoidState = AV_SCAN_MOVE;
        avoidT = millis();
      }
      break;
    }

    case AV_DECIDE: {
      int bestI = 0;
      float bestScore = -1e9f;
      for (int i = 0; i < SCAN_N; i++) {
        float sc = (float)scanDist[i] - 0.25f * (float)abs(SCAN_ANGLES[i] - 90);
        if (sc > bestScore) { bestScore = sc; bestI = i; }
      }
      long bestD = scanDist[bestI];
      int  bestA = SCAN_ANGLES[bestI];

      if (now - lastAvoidMs < 7000UL) recentAvoids++; else recentAvoids = 0;
      lastAvoidMs = now;

      bool uturn = (bestD < SCAN_CLEAR_MIN_CM) || (recentAvoids >= 3);
      if (uturn) {
        turnDir = (random(0, 2) == 0) ? 1 : -1;
        turnDurMs = UTURN_MS;
        recentAvoids = 0;
        setMission("U-TURN");
        strcpy(lastTurn, "U-TURN");
      } else {
        bool left = angleIsLeft(bestA);
        turnDir = left ? 1 : -1;
        unsigned long dev = (unsigned long)abs(bestA - 90);
        turnDurMs = constrain(dev * TURN_MS_PER_DEG, TURN_MIN_MS, TURN_MAX_MS);
        setMission(left ? "TURNING LEFT" : "TURNING RIGHT");
        strcpy(lastTurn, left ? "LEFT" : "RIGHT");
      }
      servoGoto(SERVO_HOME_ANGLE);
      applyDutyPercent(max(R.speedPercent, TURN_MIN_DUTY_PCT));
      if (turnDir > 0) motorLeft(); else motorRight();
      avoidState = AV_TURN;
      avoidT = now;
      break;
    }

    case AV_TURN:
      if (now - avoidT >= turnDurMs) {
        motorStop();
        avoidState = AV_RECENTER;
        avoidT = now;
        setMission("CHECKING PATH");
      }
      break;

    case AV_RECENTER:
      if (now - avoidT >= AVOID_RECENTER_MS) {
        sampleObstacle();
        sampleObstacle();
        if (R.obstacleValid && R.obstacleDistanceCm < OBSTACLE_STOP_DISTANCE_CM) {
          avoidState = AV_BRAKE;      // still blocked: back up and rescan
          avoidT = now;
          setMission("BRAKING");
        } else {
          avoidCount++;
          happyUntil = now + 2500;
          closeHits = 0;
          applyDutyPercent(R.speedPercent);
          motorForward();
          avoidState = AV_CRUISE;
          setMission("CRUISING");
        }
      }
      break;
  }
}

//====================================================================
// 12e. SAFETY (manual guard + hold-to-drive dead-man)
//====================================================================
void safetyService() {
  unsigned long now = millis();

  if (holdModeActive && !autonomousModeActive && R.motorState != "STOP" &&
      (now - tLastDriveCmd) > 700) {
    motorStop();
    setMission("IDLE");
  }

  if (!autonomousModeActive && guardActive && R.motorState == "FWD" &&
      R.obstacleValid && R.obstacleDistanceCm < GUARD_STOP_CM &&
      abs(R.servoAngle - 90) <= 25) {
    motorStop();
    setMission("GUARD STOP");
  }
}

//====================================================================
// 13. TFT PRIMITIVES (anti-flicker)
//====================================================================
String fmt1(float v) { char b[16]; dtostrf(v, 0, 1, b); return String(b); }

void drawText(int16_t x, int16_t y, const String &s, uint16_t fg, uint8_t size) {
  tft.setTextSize(size);
  tft.setTextColor(fg, C_BG);
  tft.setCursor(x, y);
  tft.print(s);
}

void drawField(int16_t x, int16_t y, int16_t w, int16_t h,
               const String &s, uint16_t fg, uint8_t size) {
  (void)h;
  int maxChars = w / (6 * size);
  String padded = s;
  while ((int)padded.length() < maxChars) padded += ' ';
  if ((int)padded.length() > maxChars) padded = padded.substring(0, maxChars);
  drawText(x, y, padded, fg, size);
}

// Push a whole canvas to the panel in one burst (flicker-free animation)
static void pushCanvas(GFXcanvas16 *c, int16_t x, int16_t y) {
  if (!c || !c->getBuffer()) return;
  tft.startWrite();
  tft.setAddrWindow(x, y, c->width(), c->height());
  tft.writePixels(c->getBuffer(), (uint32_t)c->width() * c->height());
  tft.endWrite();
}

//====================================================================
// 14. PAGE CHROME
//====================================================================
void drawChromeMode(const char* mode, uint16_t col) {
  tft.fillRect(tft.width() - 78, 11, 76, 9, C_PANEL);
  if (mode && strlen(mode)) {
    int mw = strlen(mode) * 6;
    drawText(tft.width() - mw - 6, 12, mode, col, 1);
  }
}

void drawChrome(const char* title, const char* mode) {
  tft.fillRect(0, 0, tft.width(), 20, C_PANEL);
  tft.drawFastHLine(0, 0, tft.width(), C_BLUE);
  tft.fillRect(0, 0, 3, 20, C_ACCENT);

  drawText(8, 3, title, C_ACCENT, 1);

  String pc = String(currentPage) + "/" + String(TOTAL_PAGES - 1);
  int w = pc.length() * 6;
  drawText(tft.width() - w - 6, 3, pc, C_GREY, 1);

  drawChromeMode(mode, C_BLUE);
  tft.drawFastHLine(0, 20, tft.width(), C_BORDER);
}

void drawStatusBar() {
  tft.fillRect(0, tft.height() - 8, tft.width(), 8, C_PANEL);
  tft.drawFastHLine(0, tft.height() - 8, tft.width(), C_BORDER);

  struct { bool ok; uint16_t col; } dots[] = {
    { R.tempValid,     (uint16_t)(R.tempValid     ? C_ACCENT : C_ERR) },
    { R.humValid,      (uint16_t)(R.humValid      ? C_ACCENT : C_ERR) },
    { R.soilTempValid, (uint16_t)(R.soilTempValid ? C_ACCENT : C_ERR) },
    { R.soilValid,     (uint16_t)(R.soilValid     ? C_ACCENT : C_ERR) },
    { R.gasValid,      (uint16_t)(R.gasValid      ? C_ACCENT : C_ERR) },
    { R.obstacleValid, (uint16_t)(R.obstacleValid ? C_ACCENT : C_ERR) },
    { true,            (uint16_t)C_ACCENT },
  };
  int n = sizeof(dots) / sizeof(dots[0]);
  int spacing = tft.width() / (n + 1);
  for (int i = 0; i < n; i++) {
    int x = spacing * (i + 1);
    tft.fillCircle(x, tft.height() - 4, 2, dots[i].col);
  }
}

//====================================================================
// 15. ARC GAUGE — incremental, flicker-free
//====================================================================
#define ARC_CX      64
#define ARC_CY      82
#define ARC_R       52
#define ARC_SEGS    60
#define ARC_START   140.0f
#define ARC_END     400.0f

static void drawArcSegment(int i, uint16_t col) {
  float a0 = ARC_START + (ARC_END - ARC_START) * i / ARC_SEGS;
  float a1 = ARC_START + (ARC_END - ARC_START) * (i + 1) / ARC_SEGS;
  float rad0 = a0 * DEG_TO_RAD;
  float rad1 = a1 * DEG_TO_RAD;
  int rIn = ARC_R - 8;
  for (int rr = rIn; rr <= ARC_R; rr++) {
    tft.drawLine(ARC_CX + cos(rad0) * rr, ARC_CY + sin(rad0) * rr,
                 ARC_CX + cos(rad1) * rr, ARC_CY + sin(rad1) * rr, col);
  }
}

void drawGaugeStatic() {
  for (int i = 0; i < ARC_SEGS; i++) drawArcSegment(i, C_PANEL);

  for (int i = 0; i <= 10; i++) {
    float a = ARC_START + (ARC_END - ARC_START) * i / 10.0f;
    float rad = a * DEG_TO_RAD;
    int r1 = ARC_R - 12, r2 = ARC_R - 16;
    tft.drawLine(ARC_CX + cos(rad) * r1, ARC_CY + sin(rad) * r1,
                 ARC_CX + cos(rad) * r2, ARC_CY + sin(rad) * r2, C_GREY_DIM);
  }
}

static int sLastActiveSegs = 0;
static int sLastBigVal     = -999;

void drawBigGauge(float pct, const String &bigText, const String &unit) {
  if (pct < 0) pct = 0;
  if (pct > 100) pct = 100;
  int activeSegs = (int)(pct * ARC_SEGS / 100.0f + 0.5f);
  if (activeSegs < 0) activeSegs = 0;
  if (activeSegs > ARC_SEGS) activeSegs = ARC_SEGS;

  if (activeSegs != sLastActiveSegs) {
    int lo = min(sLastActiveSegs, activeSegs);
    int hi = max(sLastActiveSegs, activeSegs);
    for (int i = lo; i < hi; i++) {
      uint16_t col = (i < activeSegs) ? C_ACCENT : C_PANEL;
      drawArcSegment(i, col);
    }
    sLastActiveSegs = activeSegs;
  }

  int bigVal = bigText.toInt();
  if (bigVal != sLastBigVal) {
    sLastBigVal = bigVal;
    tft.fillRect(ARC_CX - 40, ARC_CY - 14, 80, 26, C_BG);

    tft.setTextSize(2);
    tft.setTextColor(C_WHITE, C_BG);
    int tw = bigText.length() * 12;
    tft.setCursor(ARC_CX - tw / 2, ARC_CY - 12);
    tft.print(bigText);

    int uw = unit.length() * 6;
    tft.setTextSize(1);
    tft.setTextColor(C_GREY, C_BG);
    tft.setCursor(ARC_CX - uw / 2, ARC_CY + 10);
    tft.print(unit);
  }
}

//====================================================================
// 16. FACE — ANIMATED EXPRESSIVE EYES (canvas rendered, flicker-free)
//====================================================================
#define FZ_W    120
#define FZ_H    64
#define FZ_Y    30
#define FZ_X    ((tft.width() - FZ_W) / 2)

#define EYE_W   32
#define EYE_H   46
#define EYE_GAP 16

#define MOUTH_Y 98
#define MOUTH_W 70
#define MOUTH_H 20

#define UI_ACCENT_LEN 6

GFXcanvas16 *faceCv  = nullptr;
GFXcanvas16 *radarCv = nullptr;

struct FaceAnim {
  float lookX, lookY, tLookX, tLookY;
  int   sx, sy;
  unsigned long nextSaccade;
  float open;
  uint8_t tPhase;            // 0 steady, 1 closing, 2 opening
  unsigned long tStart;
  unsigned long moodStart;
  FaceMood drawn;
};
FaceAnim FA = {0,0,0,0, 0,0, 0, 1.0f, 0, 0, 0, MOOD_IDLE};

String lastBadge;
int8_t badgeDot = -1;

const float BLINK_FRAMES[] = {1.0f, 0.75f, 0.45f, 0.20f, 0.10f, 0.20f, 0.45f, 0.75f, 1.0f};
const uint8_t BLINK_FRAME_COUNT = 9;
const unsigned long BLINK_FRAME_INTERVAL_MS = 30;
uint8_t       blinkFrameIndex = 0;
unsigned long blinkFrameNextMs = 0;

void scheduleNextBlink() {
  nextBlinkTime = millis() +
    (unsigned long)random(BLINK_MIN_INTERVAL_MS, BLINK_MAX_INTERVAL_MS);
  if (random(0, 100) < 15) nextBlinkTime = millis() + 220;   // occasional double-blink
}

static void drawUiAccents() {
  tft.drawFastHLine(4, 24, UI_ACCENT_LEN, C_ACCENT);
  tft.drawFastVLine(4, 24, UI_ACCENT_LEN, C_ACCENT);
  tft.drawFastHLine(tft.width() - 4 - UI_ACCENT_LEN, 24, UI_ACCENT_LEN, C_ACCENT);
  tft.drawFastVLine(tft.width() - 5, 24, UI_ACCENT_LEN, C_ACCENT);
  tft.drawFastHLine(4, 25, 2, C_BLUE);
  tft.drawFastHLine(tft.width() - 6, 25, 2, C_BLUE);
}

//--------------------------------------------------------------------
// Canvas helpers
//--------------------------------------------------------------------
static void starFx(GFXcanvas16 &c, int x, int y, int s, uint16_t col) {
  c.drawFastHLine(x - s, y, 2 * s + 1, col);
  c.drawFastVLine(x, y - s, 2 * s + 1, col);
  if (s > 2) {
    c.drawPixel(x - s / 2, y - s / 2, col); c.drawPixel(x + s / 2, y - s / 2, col);
    c.drawPixel(x - s / 2, y + s / 2, col); c.drawPixel(x + s / 2, y + s / 2, col);
  }
}

static void burstFx(GFXcanvas16 &c, int x, int y, int s, uint16_t col) {
  for (int i = 0; i < 8; i++) {
    float rad = (float)(i * 45) * DEG_TO_RAD;
    c.drawLine(x + (int)(cosf(rad) * 2), y + (int)(sinf(rad) * 2),
               x + (int)(cosf(rad) * s), y + (int)(sinf(rad) * s), col);
  }
}

static void paintEye(GFXcanvas16 &c, int x0, int cy, int w, int h, uint16_t col,
                     int pdx, int pdy, int pw, int ph, bool pupil, bool glint) {
  if (h < 3) h = 3;
  int y = cy - h / 2;
  int r = min(w / 2, h / 2);
  c.fillRoundRect(x0, y, w, h, r, col);

  if (pupil && h >= 16) {
    int lim = w / 2 - pw / 2 - 2;
    pdx = constrain(pdx, -lim, lim);
    int limy = h / 2 - ph / 2 - 2;
    pdy = constrain(pdy, -limy, limy);
    int pcx = x0 + w / 2 + pdx;
    int pcy = cy + pdy;
    c.fillRoundRect(pcx - pw / 2, pcy - ph / 2, pw, ph, pw / 2, C_PUPIL);
  }
  if (glint && h >= 18) {
    int hx = x0 + w * 24 / 100 + (pupil ? pdx / 3 : 0);
    int hy = y + h * 18 / 100;
    int hw = max(3, w * 24 / 100);
    int hh = max(3, h * 18 / 100);
    c.fillRoundRect(hx, hy, hw, hh, hw / 2, C_WHITE);
    int sx = x0 + w * 62 / 100 + (pupil ? pdx / 3 : 0);
    int sy = y + h * 64 / 100;
    int sw = max(2, w * 13 / 100);
    c.fillRoundRect(sx, sy, sw, sw, sw / 2, C_WHITE);
  }
}

//--------------------------------------------------------------------
// Mouths (drawn directly, only on mood change)
//--------------------------------------------------------------------
static void clearMouth() {
  tft.fillRect(tft.width() / 2 - MOUTH_W / 2 - 2, MOUTH_Y - 2, MOUTH_W + 4, MOUTH_H + 4, C_BG);
}

void drawSmileMouth(uint16_t col) {
  clearMouth();
  int cx = tft.width() / 2, half = 26, depth = 12;
  for (int xx = -half; xx <= half; xx++) {
    float u = (float)xx / half;
    int yy = MOUTH_Y + (int)(depth * u * u);
    tft.drawPixel(cx + xx, yy,     col);
    tft.drawPixel(cx + xx, yy + 1, col);
    tft.drawPixel(cx + xx, yy + 2, col);
  }
}

void drawNeutralMouth(uint16_t col) {
  clearMouth();
  int cx = tft.width() / 2, half = 20, yy = MOUTH_Y + 8;
  for (int xx = -half; xx <= half; xx++) {
    tft.drawPixel(cx + xx, yy,     col);
    tft.drawPixel(cx + xx, yy + 1, col);
  }
}

void drawSurprisedMouth(uint16_t col) {
  clearMouth();
  int cx = tft.width() / 2, cy = MOUTH_Y + 9;
  tft.drawCircle(cx, cy, 7, col);
  tft.drawCircle(cx, cy, 8, col);
  tft.fillCircle(cx, cy, 5, C_PANEL);
}

void drawFrownMouth(uint16_t col) {
  clearMouth();
  int cx = tft.width() / 2, half = 22, baseY = MOUTH_Y + 12, depth = 10;
  for (int xx = -half; xx <= half; xx++) {
    float u = (float)xx / half;
    int yy = baseY - (int)(depth * u * u);
    tft.drawPixel(cx + xx, yy,     col);
    tft.drawPixel(cx + xx, yy + 1, col);
    tft.drawPixel(cx + xx, yy + 2, col);
  }
}

void drawFaceChrome(const String &hint, uint16_t col) {
  tft.fillRect(0, tft.height() - 12, tft.width(), 12, C_BG);
  int w = hint.length() * 6;
  int x = (tft.width() - w) / 2;
  if (x < 2) x = 2;
  drawText(x, tft.height() - 10, hint, col, 1);
}

static void applyMoodStatics() {
  String hint;
  uint16_t hcol = C_ACCENT;
  switch (FA.drawn) {
    case MOOD_IDLE:      drawNeutralMouth(C_WHITE);       hint = "AGRISENSE - READY";    hcol = C_ACCENT;    break;
    case MOOD_ACTIVE:    drawSmileMouth(C_ACCENT_HI);
                         hint = autonomousModeActive ? "AUTOPILOT - CRUISING" : "ROVER ACTIVE";
                         hcol = C_ACCENT_HI; break;
    case MOOD_HAPPY:     drawSmileMouth(C_OK);            hint = "ALL SYSTEMS NOMINAL";  hcol = C_OK;        break;
    case MOOD_SURPRISED: drawSurprisedMouth(C_WARN);      hint = "OBSTACLE AHEAD";       hcol = C_WARN;      break;
    case MOOD_ANGRY:     drawFrownMouth(C_ERR);           hint = "MANUAL OVERRIDE";      hcol = C_ERR;       break;
    case MOOD_ERROR:     drawFrownMouth(C_ERR);           hint = "SYSTEM WARNING";       hcol = C_ERR;       break;
    case MOOD_SCAN:      drawNeutralMouth(C_ACCENT_HI);   hint = "SCANNING FOR PATH";    hcol = C_ACCENT_HI; break;
  }
  drawFaceChrome(hint, hcol);
}

//--------------------------------------------------------------------
// Where are the eyes looking?
//--------------------------------------------------------------------
static void updateLook(unsigned long now) {
  float tx = 0, ty = 0;
  bool wander = false;

  switch (FA.drawn) {
    case MOOD_SCAN: {
      float k = ((float)R.servoAngle - 90.0f) / 80.0f;
      if (SERVO_HIGH_IS_LEFT) k = -k;          // left => negative X
      tx = k * 12.0f;
      break;
    }
    case MOOD_ANGRY:
    case MOOD_ERROR:     break;
    case MOOD_SURPRISED: ty = -2; break;
    default:
      if      (R.motorState == "LEFT")  tx = -12;
      else if (R.motorState == "RIGHT") tx = 12;
      else if (R.motorState == "FWD")   ty = -4;
      else if (R.motorState == "REV")   ty = 5;
      else wander = true;
      break;
  }

  if (wander) {
    if (now >= FA.nextSaccade) {
      FA.sx = random(-12, 13);
      FA.sy = random(-4, 5);
      if (random(0, 100) < 35) { FA.sx = 0; FA.sy = 0; }
      FA.nextSaccade = now + (unsigned long)random(1200, 3400);
    }
    tx = FA.sx; ty = FA.sy;
  }
  FA.tLookX = tx; FA.tLookY = ty;
  FA.lookX += (FA.tLookX - FA.lookX) * 0.28f;
  FA.lookY += (FA.tLookY - FA.lookY) * 0.28f;
}

//--------------------------------------------------------------------
// Render one face frame into the canvas and push it
//--------------------------------------------------------------------
static void renderFace(unsigned long now) {
  if (!faceCv || !faceCv->getBuffer()) return;
  GFXcanvas16 &c = *faceCv;
  c.fillScreen(C_BG);

  float open = FA.open;
  if (blinking && blinkFrameIndex < BLINK_FRAME_COUNT) open = min(open, BLINK_FRAMES[blinkFrameIndex]);
  if (open < 0.05f) open = 0.05f;

  updateLook(now);
  int lx = (int)lroundf(FA.lookX);
  int ly = (int)lroundf(FA.lookY);
  float t = now / 1000.0f;

  const int xL = FZ_W / 2 - EYE_GAP / 2 - EYE_W;
  const int xR = FZ_W / 2 + EYE_GAP / 2;
  const int cy = FZ_H / 2;

  switch (FA.drawn) {

    case MOOD_IDLE:
    case MOOD_ACTIVE: {
      int h = max(4, (int)(EYE_H * open));
      int ex = lx / 3, ey = ly / 2;
      paintEye(c, xL + ex, cy + ey, EYE_W, h, C_EYE_WHITE, lx * 7 / 10, ly, 11, 16, true, true);
      paintEye(c, xR + ex, cy + ey, EYE_W, h, C_EYE_WHITE, lx * 7 / 10, ly, 11, 16, true, true);
      break;
    }

    case MOOD_HAPPY: {
      int bounce = (int)(sinf(t * 8.0f) * 2.0f);
      int span = max(2, (int)(14 * open));
      int botY = cy + 8 + bounce;
      int topY = botY - span;
      int ex = lx / 3;
      for (int th = 0; th < 4; th++) {
        c.drawLine(xL + ex + 3, botY + th, xL + ex + EYE_W / 2, topY + th, C_ACCENT_HI);
        c.drawLine(xL + ex + EYE_W / 2, topY + th, xL + ex + EYE_W - 3, botY + th, C_ACCENT_HI);
        c.drawLine(xR + ex + 3, botY + th, xR + ex + EYE_W / 2, topY + th, C_ACCENT_HI);
        c.drawLine(xR + ex + EYE_W / 2, topY + th, xR + ex + EYE_W - 3, botY + th, C_ACCENT_HI);
      }
      int s1 = 1 + (int)(2.0f * (0.5f + 0.5f * sinf(t * 6.0f)));
      int s2 = 1 + (int)(2.0f * (0.5f + 0.5f * sinf(t * 6.0f + 2.0f)));
      int s3 = 1 + (int)(2.0f * (0.5f + 0.5f * sinf(t * 6.0f + 4.0f)));
      starFx(c, 9, 14, s1, C_WARN);
      starFx(c, FZ_W - 10, 10, s2, C_WARN);
      starFx(c, FZ_W - 8, FZ_H - 12, s3, C_ACCENT_HI);
      break;
    }

    case MOOD_SURPRISED: {
      float k = (float)(now - FA.moodStart) / 320.0f;
      float sc = 1.12f;
      if (k < 1.0f) sc += 0.28f * (1.0f - k) * (1.0f - k);     // pop-in overshoot
      int w = (int)(EYE_W * sc);
      int h = max(4, (int)(EYE_H * sc * open));
      int dx = (w - EYE_W) / 2;
      paintEye(c, xL - dx, cy, w, h, C_EYE_WHITE, lx / 4, ly / 4, 8, 10, true, true);
      paintEye(c, xR - dx, cy, w, h, C_EYE_WHITE, lx / 4, ly / 4, 8, 10, true, true);
      // sweat drop sliding down
      int dy = (int)((now / 45) % 26);
      int dxp = FZ_W - 8;
      c.fillCircle(dxp, 6 + dy + 3, 3, C_EYE_CYAN);
      c.fillTriangle(dxp, 6 + dy - 4, dxp - 3, 6 + dy + 2, dxp + 3, 6 + dy + 2, C_EYE_CYAN);
      break;
    }

    case MOOD_ANGRY: {
      int sx = random(-2, 3), sy = random(-1, 2);        // rage shake
      int h = max(4, (int)(EYE_H * 0.92f * open));
      paintEye(c, xL + sx, cy + sy, EYE_W, h, C_ERR, 0, 0, 0, 0, false, false);
      paintEye(c, xR + sx, cy + sy, EYE_W, h, C_ERR, 0, 0, 0, 0, false, false);
      int top = cy + sy - h / 2;
      c.fillTriangle(xL + sx - 2, top - 2, xL + sx + EYE_W + 2, top - 2, xL + sx + EYE_W + 2, top + h * 42 / 100, C_BG);
      c.fillTriangle(xR + sx - 2, top - 2, xR + sx + EYE_W + 2, top - 2, xR + sx - 2,         top + h * 42 / 100, C_BG);
      int bs = 4 + (int)(3.0f * (0.5f + 0.5f * sinf(t * 14.0f)));
      burstFx(c, 9, 10, bs, C_ERR);
      burstFx(c, FZ_W - 9, 10, bs, C_ERR);
      break;
    }

    case MOOD_ERROR: {
      int h = max(4, (int)(EYE_H * 0.8f * open));
      paintEye(c, xL, cy, EYE_W, h, C_EYE_AMBER, 0, 0, 0, 0, false, false);
      paintEye(c, xR, cy, EYE_W, h, C_EYE_AMBER, 0, 0, 0, 0, false, false);
      if (h >= 22) {
        int cxl = xL + EYE_W / 2, cxr = xR + EYE_W / 2;
        for (int th = 0; th < 3; th++) {
          c.drawLine(cxl - 7 + th, cy - 7, cxl + 7 + th, cy + 7, C_BG);
          c.drawLine(cxl + 7 + th, cy - 7, cxl - 7 + th, cy + 7, C_BG);
          c.drawLine(cxr - 7 + th, cy - 7, cxr + 7 + th, cy + 7, C_BG);
          c.drawLine(cxr + 7 + th, cy - 7, cxr - 7 + th, cy + 7, C_BG);
        }
      }
      if (random(0, 100) < 12) {                          // glitch band
        int gy = cy - h / 2 + random(0, max(1, h - 4));
        c.fillRect(0, gy, FZ_W, 2 + random(0, 3), C_BG);
      }
      if (((now / 400) & 1) == 0) {
        c.drawTriangle(8, 22, 14, 10, 20, 22, C_ERR);
        c.drawTriangle(FZ_W - 20, 22, FZ_W - 14, 10, FZ_W - 8, 22, C_ERR);
      }
      break;
    }

    case MOOD_SCAN: {
      int h = max(4, (int)(EYE_H * 0.85f * open));
      int ex = lx / 2;
      paintEye(c, xL + ex, cy, EYE_W, h, C_EYE_CYAN, lx, 0, 10, 14, true, false);
      paintEye(c, xR + ex, cy, EYE_W, h, C_EYE_CYAN, lx, 0, 10, 14, true, false);
      int lid = h * 28 / 100;                              // focused, half-lidded
      c.fillRect(xL + ex - 1, cy - h / 2 - 1, EYE_W + 2, lid, C_BG);
      c.fillRect(xR + ex - 1, cy - h / 2 - 1, EYE_W + 2, lid, C_BG);
      for (int i = 0; i < 3; i++)                          // thinking dots
        c.fillCircle(FZ_W / 2 - 8 + i * 8, 4, 2, (((now / 250) % 3) == (unsigned long)i) ? C_ACCENT_HI : C_GREY_DIM);
      break;
    }
  }

  pushCanvas(faceCv, FZ_X, FZ_Y);
}

//--------------------------------------------------------------------
// "AUTOPILOT" / "RADAR SWEEP" badge above the face
//--------------------------------------------------------------------
static void drawAutoBadge(unsigned long now) {
  String lbl = autonomousModeActive ? "AUTOPILOT" : (autoServoScanActive ? "RADAR SWEEP" : "");
  int w = tft.width();
  if (lbl != lastBadge) {
    tft.fillRect(w / 2 - 48, 22, 96, 8, C_BG);
    lastBadge = lbl;
    badgeDot = -1;
    if (lbl.length()) {
      int tw = lbl.length() * 6;
      drawText((w - tw) / 2 + 5, 23, lbl, C_ACCENT_HI, 1);
    }
  }
  if (lbl.length()) {
    int8_t on = (((now / 500) & 1) == 0) ? 1 : 0;
    if (on != badgeDot) {
      badgeDot = on;
      int tw = lbl.length() * 6;
      tft.fillCircle((w - tw) / 2 - 1, 26, 2, on ? C_OK : C_GREY_DIM);
    }
  }
}

//--------------------------------------------------------------------
// drawFaceStatic — page entry (wake-up animation)
//--------------------------------------------------------------------
void drawFaceStatic() {
  tft.fillScreen(C_BG);
  drawUiAccents();
  unsigned long now = millis();
  FA.drawn = faceMood;
  FA.moodStart = now;
  FA.tPhase = 2; FA.tStart = now; FA.open = 0.05f;
  FA.lookX = FA.lookY = FA.tLookX = FA.tLookY = 0;
  FA.nextSaccade = now + 800;
  lastBadge = "~";
  badgeDot = -1;
  applyMoodStatics();
  blinking = false;
  scheduleNextBlink();
}

//--------------------------------------------------------------------
// Face animation tick (called every INT_FACE_ANIM on the face page)
//--------------------------------------------------------------------
void faceAnimationScheduler() {
  unsigned long now = millis();

  if (faceMood == MOOD_ANGRY && now - angryStartTime >= RAGE_DURATION_MS) {
    faceMood = MOOD_IDLE;
    moodChangedAt = now;
  }

  // Mood change -> close eyes, swap expression, open again
  if (FA.tPhase == 0 && faceMood != FA.drawn) { FA.tPhase = 1; FA.tStart = now; }

  if (FA.tPhase == 1) {
    float p = (float)(now - FA.tStart) / 110.0f;
    if (p >= 1.0f) {
      FA.drawn = faceMood;
      FA.moodStart = now;
      applyMoodStatics();
      FA.tPhase = 2; FA.tStart = now; FA.open = 0.05f;
    } else FA.open = 1.0f - 0.95f * p;
  } else if (FA.tPhase == 2) {
    float p = (float)(now - FA.tStart) / 160.0f;
    if (p >= 1.0f) { FA.tPhase = 0; FA.open = 1.0f; }
    else FA.open = 0.05f + 0.95f * p;
  }

  // Blinking
  if (!blinking && FA.tPhase == 0 && FA.drawn != MOOD_ANGRY && now >= nextBlinkTime) {
    blinking = true; blinkFrameIndex = 0; blinkFrameNextMs = now + BLINK_FRAME_INTERVAL_MS;
  }
  if (blinking && now >= blinkFrameNextMs) {
    blinkFrameIndex++;
    blinkFrameNextMs = now + BLINK_FRAME_INTERVAL_MS;
    if (blinkFrameIndex >= BLINK_FRAME_COUNT) { blinking = false; scheduleNextBlink(); }
  }

  renderFace(now);
  drawAutoBadge(now);
}

//====================================================================
// 17. DASHBOARD PAGES
//====================================================================
// ---- HOME ----
void drawPageHomeStatic() {
  tft.fillScreen(C_BG);
  drawChrome("PERFORMANCE", "AGRI MODE");
  drawGaugeStatic();
  sLastActiveSegs = 0;
  sLastBigVal     = -999;
  drawStatusBar();

  tft.fillRect(6, 116, 116, 28, C_PANEL);
  tft.drawRect(6, 116, 116, 28, C_BORDER);
  drawText(10, 120, "MOTOR",    C_GREY, 1);
  drawText(66, 120, "OBSTACLE", C_GREY, 1);
}

static void drawTileValue(int x, int y, int w, const String &s, uint16_t fg, uint8_t size) {
  int maxChars = w / (6 * size);
  String padded = s;
  while ((int)padded.length() < maxChars) padded += ' ';
  if ((int)padded.length() > maxChars) padded = padded.substring(0, maxChars);
  drawText(x, y, padded, fg, size);
}

static String lastMotorStr;
static String lastObsStr;
static int    lastAutoLbl = -1;

void drawPageHomeDynamic() {
  float pct = (float)R.speedDisplayed;
  String big = String(R.speedDisplayed);
  drawBigGauge(pct, big, "%");

  int am = autonomousModeActive ? 1 : 0;
  if (am != lastAutoLbl) {
    lastAutoLbl = am;
    drawChromeMode(am ? "AUTOPILOT" : "AGRI MODE", am ? C_OK : C_BLUE);
  }

  if (R.motorState != lastMotorStr) {
    lastMotorStr = R.motorState;
    drawTileValue(10, 130, 54, R.motorState,
                  R.motorState == "STOP" ? C_GREY : C_ACCENT_HI, 2);
  }

  String obsStr = R.obstacleValid ? String(R.obstacleDistanceCm) : String("N/A");
  if (obsStr != lastObsStr) {
    lastObsStr = obsStr;
    uint16_t col = !R.obstacleValid ? C_GREY
                 : (R.obstacleDistanceCm < OBSTACLE_WARN_CM ? C_ERR : C_ACCENT_HI);
    drawTileValue(66, 130, 54, obsStr, col, 2);
  }
}

// ---- ENVIRONMENT ----
void drawPageEnvStatic() {
  tft.fillScreen(C_BG);
  drawChrome("ENVIRONMENT", "TELEMETRY");
  drawText(8, 28,  "AIR TEMP",      C_GREY, 1);
  drawText(8, 52,  "HUMIDITY",      C_GREY, 1);
  drawText(8, 76,  "SOIL TEMP",     C_GREY, 1);
  drawText(8, 100, "SOIL MOISTURE", C_GREY, 1);

  tft.drawFastHLine(6, 44,  tft.width() - 12, C_PANEL_HI);
  tft.drawFastHLine(6, 68,  tft.width() - 12, C_PANEL_HI);
  tft.drawFastHLine(6, 92,  tft.width() - 12, C_PANEL_HI);
  tft.drawFastHLine(6, 116, tft.width() - 12, C_PANEL_HI);

  drawStatusBar();
}

void drawBar(int x, int y, int w, int h, float pct, uint16_t col) {
  if (pct < 0) pct = 0;
  if (pct > 100) pct = 100;
  tft.fillRect(x, y, w, h, C_PANEL);
  tft.drawRect(x, y, w, h, C_BORDER);
  int fill = (int)((w - 2) * pct / 100.0f);
  if (fill > 0) tft.fillRect(x + 1, y + 1, fill, h - 2, col);
}

static String lastEnv[4];

void drawPageEnvDynamic() {
  String s0 = R.tempValid     ? fmt1(R.temperature)     + " C" : String("N/A");
  String s1 = R.humValid      ? fmt1(R.humidity)        + " %" : String("N/A");
  String s2 = R.soilTempValid ? fmt1(R.soilTemperature) + " C" : String("N/A");
  String s3 = R.soilValid     ? fmt1(R.soilMoisture)    + " %" : String("N/A");
  int vw = tft.width() - 72;

  if (s0 != lastEnv[0]) { lastEnv[0] = s0;
    drawField(70, 28, vw, 16, s0, R.tempValid ? C_WHITE : C_ERR, 2); }
  if (s1 != lastEnv[1]) { lastEnv[1] = s1;
    drawField(70, 52, vw, 16, s1, R.humValid ? C_WHITE : C_ERR, 2); }
  if (s2 != lastEnv[2]) { lastEnv[2] = s2;
    drawField(70, 76, vw, 16, s2, R.soilTempValid ? C_WHITE : C_ERR, 2); }
  if (s3 != lastEnv[3]) { lastEnv[3] = s3;
    drawField(70, 100, vw, 16, s3, R.soilValid ? C_WHITE : C_ERR, 2); }

  if (R.humValid)  drawBar(6, 120, tft.width() - 12, 4, R.humidity,     C_ACCENT);
  if (R.soilValid) drawBar(6, 126, tft.width() - 12, 4, R.soilMoisture, C_BLUE);
}

// ---- AIR ----
void drawPageAirStatic() {
  tft.fillScreen(C_BG);
  drawChrome("AIR QUALITY", "RAW ADC");
  drawText(8, 30,  "MQ2",        C_GREY, 1);
  drawText(8, 68,  "MQ135",      C_GREY, 1);
  drawText(8, 106, "AIR STATUS", C_GREY, 1);
  drawStatusBar();
}

static int lastMq2=-1, lastMq135=-1;

void drawPageAirDynamic() {
  if (R.mq2 != lastMq2) {
    lastMq2 = R.mq2;
    drawField(8, 42, 112, 22, String(R.mq2), C_WHITE, 3);
    drawBar(8, 60, 112, 3, map(min(R.mq2, 4095), 0, 4095, 0, 100), C_ACCENT);
  }
  if (R.mq135 != lastMq135) {
    lastMq135 = R.mq135;
    drawField(8, 80, 112, 22, String(R.mq135), C_WHITE, 3);
    drawBar(8, 98, 112, 3, map(min(R.mq135, 4095), 0, 4095, 0, 100), C_BLUE);
  }

  static bool lastWarn = false;
  bool warn = (R.mq2 > MQ_ALERT_THRESHOLD) || (R.mq135 > MQ_ALERT_THRESHOLD);
  if (warn != lastWarn) {
    lastWarn = warn;
    tft.fillRect(8, 116, 112, 14, C_BG);
    drawText(8, 116, warn ? "ATTENTION" : "NORMAL", warn ? C_WARN : C_OK, 2);
  }
}

// ---- ROVER RADAR (live sonar, canvas rendered) ----
#define RDR_W 140
#define RDR_H 72
#define RDR_R 64
#define RADAR_MAX_CM 150
#define RDR_Y 36

static int  radarPrev[3] = {90, 90, 90};
static int  radarHead    = 90;
static String lastRoverKey;
static long lastRoverDist = -9999;
static int  lastRoverAng  = -1;

static void radarXY(int servoAng, float rad, int &x, int &y) {
  float a = (SERVO_HIGH_IS_LEFT ? servoAng : (180 - servoAng)) * DEG_TO_RAD;
  x = RDR_W / 2 + (int)lroundf(cosf(a) * rad);
  y = (RDR_H - 4) - (int)lroundf(sinf(a) * rad);
}

void drawPageRoverStatic() {
  tft.fillScreen(C_BG);
  drawChrome("OBSTACLE", "RADAR");
  radarPrev[0] = radarPrev[1] = radarPrev[2] = radarHead = R.servoAngle;
  lastRoverKey = "~";
  drawStatusBar();
}

void drawPageRoverDynamic() {
  if (!radarCv || !radarCv->getBuffer()) return;
  unsigned long now = millis();
  GFXcanvas16 &c = *radarCv;
  const int cx = RDR_W / 2, cy = RDR_H - 4;
  c.fillScreen(C_BG);

  // expanding sonar ping
  int pr = (int)((now / 22) % RDR_R);
  if (pr > 6) c.drawCircle(cx, cy, pr, (pr < RDR_R * 6 / 10) ? C_BLUE : C_GREY_DIM);

  // grid
  for (int k = 1; k <= 3; k++) c.drawCircle(cx, cy, RDR_R * k / 3, C_BLUE_DIM);
  c.fillRect(0, cy + 1, RDR_W, RDR_H - cy - 1, C_BG);
  c.drawFastHLine(0, cy, RDR_W, C_BLUE_DIM);
  for (int a = 0; a <= 180; a += 45) {
    int x, y; radarXY(a, RDR_R, x, y);
    c.drawLine(cx, cy, x, y, C_GRID);
  }

  // sonar memory: blips fade with age
  for (int i = 0; i < SWEEP_BINS; i++) {
    int d = sweepDist[i];
    if (d <= 0 || d > RADAR_MAX_CM) continue;
    unsigned long age = now - sweepStamp[i];
    if (age > 8000) continue;
    int lvl = (age < 1200) ? 0 : (age < 3500 ? 1 : 2);
    bool nearBlip = d < OBSTACLE_STOP_DISTANCE_CM;
    uint16_t col = nearBlip ? (lvl == 0 ? C_ERR : (lvl == 1 ? 0x9800 : 0x5000))
                            : (lvl == 0 ? C_ACCENT_HI : (lvl == 1 ? C_TRAIL1 : C_TRAIL2));
    float rr = (float)d * (RDR_R - 3) / RADAR_MAX_CM;
    int ang = SWEEP_ANGLE_MIN + i * SWEEP_ANGLE_STEP;
    int x1, y1, x2, y2;
    radarXY(ang - 5, rr, x1, y1);
    radarXY(ang + 5, rr, x2, y2);
    c.drawLine(x1, y1, x2, y2, col);
    radarXY(ang - 5, rr - 1, x1, y1);
    radarXY(ang + 5, rr - 1, x2, y2);
    c.drawLine(x1, y1, x2, y2, col);
    if (lvl == 0) { int x, y; radarXY(ang, rr, x, y); c.fillCircle(x, y, 2, col); }
  }

  // sweep head + fading trail
  if (R.servoAngle != radarHead) {
    radarPrev[2] = radarPrev[1]; radarPrev[1] = radarPrev[0];
    radarPrev[0] = radarHead; radarHead = R.servoAngle;
  }
  const uint16_t trailCol[3] = {C_TRAIL1, C_TRAIL2, C_TRAIL3};
  for (int i = 2; i >= 0; i--) {
    if (radarPrev[i] == radarHead) continue;
    int x, y; radarXY(radarPrev[i], RDR_R, x, y);
    c.drawLine(cx, cy, x, y, trailCol[i]);
  }
  { int x, y; radarXY(radarHead, RDR_R, x, y); c.drawLine(cx, cy, x, y, C_ACCENT_HI); }
  c.fillCircle(cx, cy, 3, C_ACCENT);

  // live reading at the servo's current angle
  bool warn = R.obstacleValid && R.obstacleDistanceCm < OBSTACLE_WARN_CM;
  if (R.obstacleValid && R.obstacleDistanceCm <= RADAR_MAX_CM) {
    float rr = (float)R.obstacleDistanceCm * (RDR_R - 3) / RADAR_MAX_CM;
    int x, y; radarXY(radarHead, rr, x, y);
    c.fillCircle(x, y, 3, warn ? C_ERR : C_WHITE);
    if (warn) c.drawCircle(x, y, 5 + (int)((now / 120) % 5), C_ORANGE);
  }

  pushCanvas(radarCv, (tft.width() - RDR_W) / 2, RDR_Y);

  // banner (only when it changes)
  String banner;
  if (autonomousModeActive) banner = R.missionState;
  else if (autoServoScanActive) banner = "RADAR SWEEP";
  else if (warn) banner = "WARNING  OBSTACLE";
  else banner = "STANDBY";
  String key = banner + (warn ? "!" : "");
  if (key != lastRoverKey) {
    lastRoverKey = key;
    tft.fillRect(6, 24, tft.width() - 12, 10, warn ? C_ERR : C_BG);
    drawText(10, 25, banner, warn ? C_WHITE : C_ACCENT, 1);
  }

  long dshow = R.obstacleValid ? R.obstacleDistanceCm : -1;
  if (dshow != lastRoverDist) {
    lastRoverDist = dshow;
    drawField(6, 111, 78, 8, dshow >= 0 ? "DIST " + String(dshow) + "cm" : String("DIST N/A"),
              warn ? C_ERR : C_ACCENT_HI, 1);
  }
  if (R.servoAngle != lastRoverAng) {
    lastRoverAng = R.servoAngle;
    drawField(tft.width() - 66, 111, 60, 8, "ANG " + String(R.servoAngle), C_GREY, 1);
  }
}

// ---- SERVO (incremental: no full-arc redraw) ----
void drawPageServoStatic() {
  tft.fillScreen(C_BG);
  drawChrome("SCAN SERVO", "POSITION");
  drawText(6, 30, "ANGLE", C_GREY, 1);
  drawText(6, 110, "0",   C_GREY_DIM, 1);
  drawText(tft.width() - 24, 110, "180", C_GREY_DIM, 1);
  drawStatusBar();
}

static int  lastServoAngle = -1;
static int  lastServoBase  = -1;

static void servoArcRange(int cx, int cy, int r, int a0, int a1, uint16_t col) {
  for (int a = a0; a <= a1; a++) {
    float rad = (180 + a) * DEG_TO_RAD;
    float cs = cosf(rad), sn = sinf(rad);
    tft.drawPixel(cx + cs * r,       cy + sn * r,       col);
    tft.drawPixel(cx + cs * (r - 1), cy + sn * (r - 1), col);
    tft.drawPixel(cx + cs * (r + 1), cy + sn * (r + 1), col);
  }
}

void drawPageServoDynamic() {
  if (R.servoAngle == lastServoAngle) return;

  int cx = tft.width() / 2;
  int cy = 100;
  int r  = 34;
  int newA = R.servoAngle;
  int oldA = lastServoAngle;

  drawField(6, 46, tft.width() - 12, 24, String(newA) + " DEG", C_WHITE, 3);

  if (lastServoBase < 0) {
    servoArcRange(cx, cy, r, 0, 180, C_GREY_DIM);
    lastServoBase = 0;
  }

  if (oldA >= 0) {
    float rad = (180 + oldA) * DEG_TO_RAD;
    tft.drawLine(cx, cy, cx + cosf(rad) * (r - 4), cy + sinf(rad) * (r - 4), C_BG);
  }
  if (oldA < 0)        servoArcRange(cx, cy, r, 0, newA, C_ACCENT);
  else if (newA > oldA) servoArcRange(cx, cy, r, oldA, newA, C_ACCENT);
  else                  servoArcRange(cx, cy, r, newA + 1, oldA, C_GREY_DIM);

  float rad = (180 + newA) * DEG_TO_RAD;
  tft.drawLine(cx, cy, cx + cosf(rad) * (r - 4), cy + sinf(rad) * (r - 4), C_WHITE);
  tft.fillCircle(cx, cy, 3, C_BLUE);
  lastServoAngle = newA;
}

// ---- SYSTEM ----
void drawPageSystemStatic() {
  tft.fillScreen(C_BG);
  drawChrome("SYSTEM", "DIAGNOSTICS");
  drawText(6, 26,  "ESP32",     C_GREY, 1);
  drawText(6, 40,  "TFT",       C_GREY, 1);
  drawText(6, 54,  "SENSORS",   C_GREY, 1);
  drawText(6, 68,  "WEB",       C_GREY, 1);
  drawText(6, 82,  "WIFI AP",   C_GREY, 1);
  drawText(6, 96,  "FREE HEAP", C_GREY, 1);
  drawText(6, 110, "UPTIME",    C_GREY, 1);
  drawStatusBar();
}

void drawPageSystemDynamic() {
  drawField(70, 26, 56, 10, "ONLINE", C_OK, 1);
  drawField(70, 40, 56, 10, "ONLINE", C_OK, 1);

  bool sensOk = R.tempValid && R.soilValid && R.gasValid;
  drawField(70, 54, 56, 10, sensOk ? "ONLINE" : "PARTIAL", sensOk ? C_OK : C_WARN, 1);

  drawField(70, 68, 56, 10, "ONLINE", C_OK, 1);
  drawField(70, 82, 56, 10, String(WiFi.softAPgetStationNum()) + " CLIENT", C_OK, 1);

  drawField(70, 96, 56, 10, String(ESP.getFreeHeap() / 1024) + " KB", C_ACCENT_HI, 1);

  unsigned long s = millis() / 1000;
  unsigned long hh = s / 3600, mm = (s % 3600) / 60, ss = s % 60;
  char b[16]; snprintf(b, sizeof(b), "%02lu:%02lu:%02lu", hh, mm, ss);
  drawField(70, 110, 56, 10, b, C_ACCENT_HI, 1);
}

//====================================================================
// 18. PAGE DISPATCH
//====================================================================
void drawPageStatic(uint8_t page) {
  lastMotorStr = ""; lastObsStr = ""; lastAutoLbl = -1;
  lastEnv[0] = lastEnv[1] = lastEnv[2] = lastEnv[3] = "";
  lastMq2 = lastMq135 = -1;
  lastRoverDist = -9999; lastRoverAng = -1;
  lastServoAngle = -1; lastServoBase = -1;

  switch (page) {
    case PAGE_FACE:   drawFaceStatic();       break;
    case PAGE_HOME:   drawPageHomeStatic();   break;
    case PAGE_ENV:    drawPageEnvStatic();    break;
    case PAGE_AIR:    drawPageAirStatic();    break;
    case PAGE_ROVER:  drawPageRoverStatic();  break;
    case PAGE_SERVO:  drawPageServoStatic();  break;
    case PAGE_SYSTEM: drawPageSystemStatic(); break;
  }
}

void refreshPageDynamic(uint8_t page) {
  switch (page) {
    case PAGE_HOME:   drawPageHomeDynamic();   break;
    case PAGE_ENV:    drawPageEnvDynamic();    break;
    case PAGE_AIR:    drawPageAirDynamic();    break;
    case PAGE_ROVER:  drawPageRoverDynamic();  break;
    case PAGE_SERVO:  drawPageServoDynamic();  break;
    case PAGE_SYSTEM: drawPageSystemDynamic(); break;
  }
}

//====================================================================
// 19. TRANSITIONS (column wipe with a glowing leading edge)
//====================================================================
void startTransition(uint8_t from, uint8_t to) {
  transitionFrom  = from;
  transitionTo    = to;
  transitionStart = millis();
  transitionCols  = 0;
  inTransition    = true;
}

void serviceTransition() {
  if (!inTransition) return;
  unsigned long elapsed = millis() - transitionStart;
  if (elapsed >= TRANSITION_MS) {
    inTransition = false;
    currentPage = transitionTo;
    previousPageDrawn = 255;
    return;
  }
  int w = tft.width();
  int colW = w / TRANSITION_COLS;
  int covered = (int)((long)elapsed * TRANSITION_COLS / TRANSITION_MS);
  int bandH = tft.height() - 30;
  for (int i = transitionCols; i < covered; i++) {
    tft.fillRect(i * colW, 22, colW, bandH, C_BG);
  }
  transitionCols = covered;
  int ex = covered * colW;
  if (ex < w) {
    tft.drawFastVLine(ex, 22, bandH, C_ACCENT_HI);
    if (ex + 1 < w) tft.drawFastVLine(ex + 1, 22, bandH, C_BLUE);
  }
}

//====================================================================
// 20. SPEED ANIMATION
//====================================================================
void speedAnimationScheduler() {
  unsigned long now = millis();
  if (now - tLastSpeedAnim < INT_SPEED_ANIM) return;
  tLastSpeedAnim = now;

  float target = (float)R.speedPercent;
  float diff   = target - speedExact;

  if (fabsf(diff) < 0.05f) {
    speedExact = target;
    R.speedDisplayed = R.speedPercent;
    return;
  }
  speedExact += diff * 0.18f;
  R.speedDisplayed = (int)(speedExact + 0.5f);
}

//====================================================================
// 21. TFT SCHEDULER
//====================================================================
void tftScheduler() {
  unsigned long now = millis();

  if (inTransition) { serviceTransition(); return; }

  if (currentPage != previousPageDrawn) {
    drawPageStatic(currentPage);
    previousPageDrawn = currentPage;
    tLastTFTRefresh = now;
    tLastFaceAnim   = now;
    return;
  }

  if (currentPage == PAGE_FACE) {
    if (now - tLastFaceAnim >= INT_FACE_ANIM) {
      tLastFaceAnim = now;
      faceAnimationScheduler();
    }
    return;
  }

  if (currentPage == PAGE_HOME) {
    if (now - tLastTFTRefresh >= INT_TFT_FAST) {
      tLastTFTRefresh = now;
      drawPageHomeDynamic();
    }
    return;
  }

  if (currentPage == PAGE_ROVER) {
    if (now - tLastTFTRefresh >= INT_RADAR) {
      tLastTFTRefresh = now;
      drawPageRoverDynamic();
    }
    return;
  }

  if (currentPage == PAGE_SERVO) {
    if (now - tLastTFTRefresh >= INT_TFT_FAST) {
      tLastTFTRefresh = now;
      drawPageServoDynamic();
    }
    return;
  }

  if (now - tLastTFTRefresh >= INT_TFT) {
    tLastTFTRefresh = now;
    refreshPageDynamic(currentPage);
  }
}

//====================================================================
// 22. PAGE CONTROLLER
//====================================================================
void pageControllerService() {
  unsigned long now = millis();

  if (touchPressed()) {
    lastUserActivity = now;

    if (registerTapAndCheckRage()) {
      faceMood = MOOD_ANGRY;
      moodChangedAt = now;
      angryStartTime = now;
      inTransition = false;              // don't let a running wipe override us
      currentPage = PAGE_FACE;
      previousPageDrawn = 255;
      return;
    }

    if (faceMood != MOOD_ANGRY) {
      uint8_t next;
      if (currentPage == PAGE_FACE) next = PAGE_HOME;
      else {
        next = currentPage + 1;
        if (next > PAGE_SYSTEM) next = PAGE_HOME;
      }
      startTransition(currentPage, next);
    }
    return;
  }

  bool roverAtRest = (R.motorState == "STOP");
  if (roverAtRest && currentPage != PAGE_FACE && faceMood != MOOD_ANGRY &&
      !inTransition && (now - lastUserActivity >= IDLE_TIMEOUT_MS)) {
    startTransition(currentPage, PAGE_FACE);
    lastUserActivity = now;
  }
}

//====================================================================
// 23. MOOD ENGINE
//====================================================================
static const char* moodName(FaceMood m) {
  switch (m) {
    case MOOD_IDLE:      return "IDLE";
    case MOOD_ACTIVE:    return "ACTIVE";
    case MOOD_HAPPY:     return "HAPPY";
    case MOOD_SURPRISED: return "SURPRISED";
    case MOOD_ANGRY:     return "ANGRY";
    case MOOD_ERROR:     return "ERROR";
    case MOOD_SCAN:      return "SCAN";
  }
  return "IDLE";
}

void moodScheduler() {
  unsigned long now = millis();
  if (faceMood == MOOD_ANGRY) { R.moodString = "ANGRY"; return; }

  // Sensor failure must persist before the face reacts (DHT11 hiccups)
  bool bad = !R.tempValid || !R.soilValid;
  if (!bad) sensorFailSince = 0;
  else if (sensorFailSince == 0) sensorFailSince = now;
  bool errorNow = bad && (now - sensorFailSince > 4000UL);

  bool avoidBusy = autonomousModeActive && (avoidState >= AV_SCAN_MOVE);
  bool sweeping  = autoServoScanActive && !autonomousModeActive;

  FaceMood want;
  if (errorNow)                                                 want = MOOD_ERROR;
  else if (avoidBusy || sweeping)                               want = MOOD_SCAN;
  else if (R.obstacleValid && R.obstacleDistanceCm < OBSTACLE_WARN_CM) want = MOOD_SURPRISED;
  else if (now < happyUntil)                                    want = MOOD_HAPPY;
  else if (R.motorState == "STOP")                              want = MOOD_IDLE;
  else if (R.speedPercent > R.speedDisplayed) { happyUntil = now + 1500; want = MOOD_HAPPY; }
  else                                                          want = MOOD_ACTIVE;

  if (want != faceMood && (now - moodChangedAt >= MOOD_HOLD_MS || want == MOOD_ERROR)) {
    faceMood = want;
    moodChangedAt = now;
  }
  R.moodString = moodName(faceMood);
}

//====================================================================
// 24. WEB API
//====================================================================
String buildSensorsJson() {
  String j;
  j.reserve(1100);
  j += "{";
  auto addF = [&](const char* k, float v, bool ok, int dec) {
    j += "\""; j += k; j += "\":";
    if (ok) j += String(v, dec); else j += "null";
    j += ",";
  };
  auto addI = [&](const char* k, long v) { j += "\""; j += k; j += "\":"; j += String(v); j += ","; };
  auto addS = [&](const char* k, const String &v) { j += "\""; j += k; j += "\":\""; j += v; j += "\","; };
  auto addB = [&](const char* k, bool v) { j += "\""; j += k; j += "\":"; j += (v ? "true" : "false"); j += ","; };

  addF("temperature",      R.temperature,     R.tempValid,     1);
  addF("humidity",         R.humidity,        R.humValid,      1);
  addF("soil_temperature", R.soilTemperature, R.soilTempValid, 1);
  addI("soil_raw", R.soilRaw);
  addF("soil_moisture",    R.soilMoisture,    R.soilValid,     1);
  addI("mq2", R.mq2);
  addI("mq135", R.mq135);
  addS("motor_state", R.motorState);
  addI("speed", R.speedPercent);
  addI("speed_displayed", R.speedDisplayed);
  if (R.obstacleValid) addI("obstacle_distance", R.obstacleDistanceCm);
  else j += "\"obstacle_distance\":null,";
  addI("servo_angle", R.servoAngle);
  addS("mission", R.missionState);
  addS("mood", R.moodString);
  addI("page", currentPage);
  addI("uptime", millis() / 1000);
  addI("free_heap", ESP.getFreeHeap());
  addB("valid_temp", R.tempValid);
  addB("valid_hum", R.humValid);
  addB("valid_soil", R.soilValid);
  addB("valid_soil_temp", R.soilTempValid);
  addB("valid_obstacle", R.obstacleValid);
  addB("auto", autonomousModeActive);
  addB("guard", guardActive);
  addB("hold", holdModeActive);
  addB("sweep_on", autoServoScanActive);
  addI("av", (long)avoidState);
  addI("avoid_count", avoidCount);
  addS("last_turn", String(lastTurn));
  addI("hl", SERVO_HIGH_IS_LEFT);
  addI("clients", WiFi.softAPgetStationNum());

  unsigned long now = millis();
  j += "\"sw\":[";
  for (int i = 0; i < SWEEP_BINS; i++) { if (i) j += ","; j += String((int)sweepDist[i]); }
  j += "],\"sa\":[";
  for (int i = 0; i < SWEEP_BINS; i++) {
    if (i) j += ",";
    unsigned long age = (sweepDist[i] < 0) ? 255UL : min((now - sweepStamp[i]) / 100UL, 255UL);
    j += String((unsigned long)age);
  }
  j += "],";
  addI("timestamp", now);
  if (j.endsWith(",")) j.remove(j.length() - 1);
  j += "}";
  return j;
}

//====================================================================
// 25. WEB DASHBOARD HTML
//   Designed for outdoor use: light, high-contrast field-notebook UI
//   with a dark instrument panel for the radar. No external assets
//   (the rover's access point has no internet).
//====================================================================
const char INDEX_HTML[] PROGMEM = R"HTMLPAGE(
<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1,viewport-fit=cover">
<meta name="theme-color" content="#eef0e8">
<title>AgriSense Rover</title>
<style>
:root{
  --paper:#eef0e8;--panel:#fbfcf7;--line:#d3d9c8;--line2:#b9c2ab;
  --ink:#16231a;--mute:#5a695d;--soft:#8a978c;
  --g:#1c7a49;--g2:#0f4a2b;--gbg:#dcefe2;
  --amber:#c98200;--abg:#fbefcf;--red:#c3352b;--rbg:#f9dedb;
  --ins:#0e1812;--ins2:#16241b;--ph:#7df0b0;--phd:#2f7a55;
  --serif:"Iowan Old Style","Palatino Linotype",Palatino,Georgia,serif;
  --sans:system-ui,-apple-system,"Segoe UI",Roboto,"Helvetica Neue",sans-serif;
  --mono:ui-monospace,SFMono-Regular,Menlo,Consolas,monospace;
}
*{box-sizing:border-box;margin:0;padding:0;-webkit-tap-highlight-color:transparent}
html{background:var(--paper)}
body{font:15px/1.45 var(--sans);color:var(--ink);background:var(--paper);min-height:100vh;
  padding:0 0 calc(40px + env(safe-area-inset-bottom));-webkit-font-smoothing:antialiased}
button,input{font:inherit;color:inherit}
:focus-visible{outline:3px solid var(--g);outline-offset:2px;border-radius:6px}
h1,h2{font-family:var(--serif);font-weight:700;letter-spacing:-.01em}
h2{font-size:1.25rem}
.num{font-family:var(--mono);font-variant-numeric:tabular-nums}

.bar{position:sticky;top:0;z-index:20;display:flex;align-items:center;justify-content:space-between;gap:12px;
  padding:calc(10px + env(safe-area-inset-top)) 18px 10px;background:rgba(238,240,232,.92);
  backdrop-filter:blur(10px);border-bottom:1px solid var(--line)}
.mark{display:flex;align-items:center;gap:12px;min-width:0}
.eyes{width:46px;height:26px;flex:none}
.eyes .e{fill:var(--ink);transition:fill .3s,height .3s,y .3s}
.eyes.m-HAPPY .e{fill:var(--g)}.eyes.m-SURPRISED .e{fill:var(--amber)}
.eyes.m-ANGRY .e,.eyes.m-ERROR .e{fill:var(--red)}.eyes.m-SCAN .e{fill:#1b9ab5}
.eyes{animation:blink 5s infinite}
@keyframes blink{0%,94%,100%{transform:scaleY(1)}97%{transform:scaleY(.1)}}
.eyes{transform-origin:center}
.mark h1{font-size:1.3rem;line-height:1.1}
.mark p{font-size:.84rem;color:var(--mute);white-space:nowrap;overflow:hidden;text-overflow:ellipsis}
.bar-r{display:flex;gap:8px;flex:none}
.tag{font:600 .78rem var(--mono);padding:5px 10px;border-radius:99px;background:var(--panel);border:1px solid var(--line2);color:var(--mute)}
.tag.live{color:var(--g2);background:var(--gbg);border-color:#a9d3b8}
.tag.dead{color:var(--red);background:var(--rbg);border-color:#e6aaa4}

main{max-width:1080px;margin:0 auto;padding:18px;display:grid;gap:22px}
section>h2{margin-bottom:10px}
.sub{color:var(--mute);font-size:.9rem}

#alerts{display:grid;gap:8px}
#alerts:empty{display:none}
.al{display:flex;gap:10px;align-items:center;padding:11px 14px;border-radius:12px;font-weight:600;
  background:var(--abg);border:1px solid #e6c775;color:#6b4700}
.al.err{background:var(--rbg);border-color:#e6aaa4;color:#8a1f17}
.al::before{content:"";width:9px;height:9px;border-radius:50%;background:currentColor;flex:none}

.scope{display:grid;grid-template-columns:1.15fr 1fr;gap:0;border-radius:22px;overflow:hidden;
  background:var(--ins);color:#dff5e8;box-shadow:0 1px 0 #fff inset,0 18px 40px -22px rgba(14,24,18,.7)}
.scope-l{padding:16px 16px 12px;background:radial-gradient(120% 100% at 50% 100%,#17301f,var(--ins) 70%);position:relative}
#radar{width:100%;aspect-ratio:2/1.08;display:block}
.ro{display:flex;justify-content:space-between;font:600 .85rem var(--mono);color:var(--ph);padding:2px 6px 0}
.ro b{color:#fff;font-weight:600}
.scope-r{padding:20px;display:grid;gap:16px;align-content:start;border-left:1px solid #22382a}
.ap-top{display:flex;justify-content:space-between;align-items:flex-start;gap:14px}
.ap-top h2{color:#fff;font-size:1.5rem}
.ap-top p{color:#9db8a7;font-size:.9rem;margin-top:2px}
.flow{list-style:none;display:flex;gap:0;position:relative}
.flow li{flex:1;text-align:center;font-size:.78rem;color:#6f8a79;padding-top:18px;position:relative}
.flow li::before{content:"";position:absolute;top:4px;left:50%;width:10px;height:10px;margin-left:-5px;border-radius:50%;
  background:#22382a;border:2px solid #2d4a38;z-index:1;transition:all .25s}
.flow li::after{content:"";position:absolute;top:8px;left:50%;width:100%;height:2px;background:#22382a}
.flow li:last-child::after{display:none}
.flow li.on{color:#fff;font-weight:700}
.flow li.on::before{background:var(--ph);border-color:var(--ph);box-shadow:0 0 0 5px rgba(125,240,176,.18)}
.kv{display:grid;grid-template-columns:1fr 1fr;gap:10px}
.kv div{background:var(--ins2);border:1px solid #22382a;border-radius:12px;padding:10px 12px}
.kv dt{font-size:.78rem;color:#8fa99a}
.kv dd{font:600 1.35rem var(--mono);color:#fff}
.opt{display:flex;justify-content:space-between;align-items:center;gap:14px;padding-top:12px;border-top:1px solid #22382a}
.opt b{display:block;font-weight:600;color:#fff}
.opt span{font-size:.82rem;color:#8fa99a}

.sw{position:relative;width:54px;height:32px;flex:none}
.sw input{position:absolute;inset:0;width:100%;height:100%;opacity:0;cursor:pointer;z-index:2;margin:0}
.sw i{position:absolute;inset:0;border-radius:99px;background:#46584c;transition:background .2s}
.sw i::after{content:"";position:absolute;left:3px;top:3px;width:26px;height:26px;border-radius:50%;background:#fff;
  transition:transform .2s;box-shadow:0 1px 3px rgba(0,0,0,.35)}
.sw input:checked+i{background:var(--g)}
.sw input:checked+i::after{transform:translateX(22px)}
.sw input:focus-visible+i{outline:3px solid var(--ph);outline-offset:2px}

.drive{display:grid;grid-template-columns:1fr auto 1fr;gap:20px;align-items:center;padding:20px;
  background:var(--panel);border:1px solid var(--line);border-radius:22px}
.spd .big{font:700 3.6rem/1 var(--mono);letter-spacing:-.04em}
.spd .big small{font-size:1.2rem;color:var(--mute);margin-left:4px}
.spd .mode{font-family:var(--serif);font-size:1.1rem;color:var(--g);margin:2px 0 14px}
input[type=range]{-webkit-appearance:none;appearance:none;width:100%;height:36px;background:transparent;cursor:pointer}
input[type=range]::-webkit-slider-runnable-track{height:8px;border-radius:99px;
  background:linear-gradient(90deg,var(--g) var(--p,50%),var(--line) var(--p,50%))}
input[type=range]::-moz-range-track{height:8px;border-radius:99px;background:var(--line)}
input[type=range]::-moz-range-progress{height:8px;border-radius:99px;background:var(--g)}
input[type=range]::-webkit-slider-thumb{-webkit-appearance:none;width:28px;height:28px;margin-top:-10px;border-radius:50%;
  background:#fff;border:3px solid var(--g);box-shadow:0 2px 6px rgba(0,0,0,.2)}
input[type=range]::-moz-range-thumb{width:22px;height:22px;border-radius:50%;background:#fff;border:3px solid var(--g)}
.rl{display:flex;justify-content:space-between;font-size:.8rem;color:var(--soft)}
.dpad{display:grid;grid-template-columns:repeat(3,76px);grid-template-rows:repeat(3,76px);gap:8px}
.k{border:1.5px solid var(--line2);background:#fff;border-radius:18px;font-weight:700;color:var(--g2);cursor:pointer;
  display:grid;place-items:center;font-size:1.5rem;touch-action:none;user-select:none;-webkit-user-select:none;
  transition:transform .08s,background .15s,border-color .15s}
.k:hover{border-color:var(--g)}
.k:active,.k.dn{transform:scale(.93);background:var(--gbg);border-color:var(--g)}
.k.stop{background:var(--rbg);border-color:#e0a49d;color:var(--red);font-size:.95rem;letter-spacing:.02em}
.k.f{grid-column:2;grid-row:1}.k.l{grid-column:1;grid-row:2}.k.s{grid-column:2;grid-row:2}
.k.r{grid-column:3;grid-row:2}.k.b{grid-column:2;grid-row:3}
.side{display:grid;gap:14px}
.row{display:flex;justify-content:space-between;align-items:center;gap:12px}
.row b{font-weight:600}.row span{font-size:.82rem;color:var(--mute);display:block}
.sw.lt i{background:#c3cbb8}
.sw.lt input:checked+i{background:var(--g)}
.pre{display:flex;gap:8px}
.pre button{flex:1;padding:9px 0;border-radius:12px;border:1.5px solid var(--line2);background:#fff;font-weight:600;cursor:pointer}
.pre button:hover{border-color:var(--g)}

.rows{background:var(--panel);border:1px solid var(--line);border-radius:22px;overflow:hidden}
.rw{display:grid;grid-template-columns:1.3fr 1fr 110px;gap:12px;align-items:center;padding:12px 18px;border-top:1px solid var(--line)}
.rw:first-child{border-top:0}
.rw .n{display:flex;align-items:center;gap:10px;font-weight:600}
.rw .n i{width:10px;height:10px;border-radius:50%;background:var(--g);flex:none}
.rw.warn .n i{background:var(--amber)}.rw.bad .n i{background:var(--red)}
.rw .v{font:600 1.35rem var(--mono);text-align:right}
.rw .v small{font-size:.8rem;color:var(--mute);margin-left:4px;font-weight:500}
.rw.warn .v{color:#8a5a00}.rw.bad .v{color:var(--red)}
.rw canvas{width:110px;height:30px;display:block}

.two{display:grid;grid-template-columns:1.4fr 1fr;gap:22px}
.box{background:var(--panel);border:1px solid var(--line);border-radius:22px;padding:18px}
#chart{width:100%;height:150px;display:block}
.lg{display:flex;flex-wrap:wrap;gap:6px 16px;margin-top:10px;font-size:.82rem;color:var(--mute)}
.lg span::before{content:"";display:inline-block;width:14px;height:3px;border-radius:2px;background:var(--c);margin-right:6px;vertical-align:middle}
.log{list-style:none;max-height:190px;overflow:auto;font-size:.88rem}
.log li{display:flex;gap:10px;padding:6px 0;border-top:1px solid var(--line)}
.log li:first-child{border-top:0}
.log time{font:.78rem var(--mono);color:var(--soft);flex:none;padding-top:2px}
.log li.w{color:#8a5a00}.log li.e{color:var(--red)}
.vit{display:flex;flex-wrap:wrap;gap:6px 22px;margin-top:12px;font-size:.84rem;color:var(--mute)}
.vit b{color:var(--ink);font-family:var(--mono);font-weight:600}

#toast{position:fixed;left:50%;bottom:calc(20px + env(safe-area-inset-bottom));transform:translate(-50%,30px);
  background:var(--ink);color:#fff;padding:10px 16px;border-radius:12px;font-weight:600;opacity:0;pointer-events:none;
  transition:.25s;z-index:50}
#toast.on{opacity:1;transform:translate(-50%,0)}

@media(max-width:860px){
  .scope{grid-template-columns:1fr}.scope-r{border-left:0;border-top:1px solid #22382a}
  .drive{grid-template-columns:1fr;justify-items:center}.spd,.side{width:100%}
  .dpad{grid-template-columns:repeat(3,84px);grid-template-rows:repeat(3,84px)}
  .two{grid-template-columns:1fr}
}
@media(max-width:480px){
  .rw{grid-template-columns:1fr auto;grid-template-rows:auto auto}.rw canvas{grid-column:1/-1;width:100%}
  .tag#upTag{display:none}
}
@media(prefers-reduced-motion:reduce){*{animation:none!important;transition:none!important}}
</style>
</head>
<body>
<header class="bar">
  <div class="mark">
    <svg class="eyes m-IDLE" id="eyes" viewBox="0 0 46 26" aria-hidden="true">
      <rect class="e" x="4" y="2" width="14" height="22" rx="7"/><rect class="e" x="28" y="2" width="14" height="22" rx="7"/>
    </svg>
    <div><h1>AgriSense</h1><p id="headline">Connecting to the rover</p></div>
  </div>
  <div class="bar-r"><span class="tag" id="linkTag">Offline</span><span class="tag" id="upTag">0:00:00</span></div>
</header>

<main>
  <div id="alerts" role="status" aria-live="polite"></div>

  <section class="scope" aria-label="Autopilot and radar">
    <div class="scope-l">
      <canvas id="radar" aria-label="Sonar radar"></canvas>
      <div class="ro"><span>Ahead <b id="rdD">--</b></span><span>Servo <b id="rdA">90°</b></span></div>
    </div>
    <div class="scope-r">
      <div class="ap-top">
        <div><h2>Autopilot</h2><p id="apSub">Off. You are driving.</p></div>
        <label class="sw"><input id="swAuto" type="checkbox" aria-label="Autopilot"><i></i></label>
      </div>
      <ol class="flow" id="flow"><li>Cruise</li><li>Brake</li><li>Back up</li><li>Scan</li><li>Turn</li></ol>
      <dl class="kv">
        <div><dt>Obstacles dodged</dt><dd id="stAvoid">0</dd></div>
        <div><dt>Last turn</dt><dd id="stTurn">--</dd></div>
      </dl>
      <div class="opt"><div><b>Collision guard</b><span>Stops forward driving before impact</span></div>
        <label class="sw"><input id="swGuard" type="checkbox" aria-label="Collision guard"><i></i></label></div>
      <div class="opt"><div><b>Radar sweep</b><span>Swing the sensor side to side</span></div>
        <label class="sw"><input id="swSweep" type="checkbox" aria-label="Radar sweep"><i></i></label></div>
    </div>
  </section>

  <section>
    <h2>Drive</h2>
    <div class="drive">
      <div class="spd">
        <div class="big"><span id="spd">60</span><small>%</small></div>
        <div class="mode" id="spdMode">Cruise</div>
        <input type="range" id="spdSlider" min="0" max="100" value="60" aria-label="Throttle">
        <div class="rl"><span>Park</span><span>Throttle</span><span>Full</span></div>
      </div>
      <div class="dpad" id="dpad">
        <button class="k f" data-c="forward" aria-label="Forward">&#9650;</button>
        <button class="k l" data-c="left" aria-label="Left">&#9664;</button>
        <button class="k s stop" data-c="stop" aria-label="Stop">Stop</button>
        <button class="k r" data-c="right" aria-label="Right">&#9654;</button>
        <button class="k b" data-c="backward" aria-label="Backward">&#9660;</button>
      </div>
      <div class="side">
        <div class="row"><div><b>Hold to drive</b><span>Rover stops when you let go</span></div>
          <label class="sw lt"><input id="swHold" type="checkbox" aria-label="Hold to drive"><i></i></label></div>
        <div>
          <div class="row" style="margin-bottom:2px"><b>Scan servo</b><span class="num" id="svOut">90°</span></div>
          <input type="range" id="svSlider" min="10" max="170" value="90" aria-label="Scan servo angle">
          <div class="pre"><button data-a="L">Left</button><button data-a="C">Center</button><button data-a="R">Right</button></div>
        </div>
        <p class="sub">Keys: W A S D or arrows to drive, space to stop.</p>
      </div>
    </div>
  </section>

  <section>
    <h2>Field readings</h2>
    <div class="rows" id="rows"></div>
  </section>

  <section class="two">
    <div class="box">
      <h2>Last few minutes</h2>
      <canvas id="chart"></canvas>
      <div class="lg">
        <span style="--c:#1b9ab5">Air temp</span><span style="--c:#1c7a49">Humidity</span>
        <span style="--c:#c98200">Soil moisture</span><span style="--c:#b0467a">Gas (MQ-2)</span>
      </div>
      <div class="vit">
        <div>Motor <b id="vMotor">--</b></div><div>Mood <b id="vMood">--</b></div>
        <div>Linked devices <b id="vCli">0</b></div><div>Free memory <b id="vHeap">--</b></div>
      </div>
    </div>
    <div class="box">
      <h2>Activity</h2>
      <ul class="log" id="log"><li><time>now</time><span>Waiting for the first reading</span></li></ul>
    </div>
  </section>
</main>
<div id="toast" role="status"></div>

<script>
(()=>{
const $=s=>document.querySelector(s);
const S={d:null,fail:0,angle:90,tAngle:90,dir:1,drag:false,hold:false};
const N=60, H={};
const TILES=[
 {k:'temperature',n:'Air temperature',u:'°C',c:'#1b9ab5',v:'valid_temp',w:v=>v>40},
 {k:'humidity',n:'Humidity',u:'%',c:'#1c7a49',v:'valid_hum',w:v=>v>85},
 {k:'soil_temperature',n:'Soil temperature',u:'°C',c:'#8a5a00',v:'valid_soil_temp'},
 {k:'soil_moisture',n:'Soil moisture',u:'%',c:'#c98200',v:'valid_soil',w:v=>v<25},
 {k:'mq2',n:'Gas, MQ-2',u:'raw',c:'#b0467a',w:v=>v>2500},
 {k:'mq135',n:'Air quality, MQ-135',u:'raw',c:'#6b57b8',w:v=>v>2500},
 {k:'obstacle_distance',n:'Obstacle ahead',u:'cm',c:'#c3352b',v:'valid_obstacle',w:v=>v<20}
];
const rows=$('#rows');
TILES.forEach(t=>{rows.insertAdjacentHTML('beforeend',
 `<div class="rw" id="r_${t.k}"><div class="n"><i></i>${t.n}</div><div class="v">--<small>${t.u}</small></div><canvas></canvas></div>`);
 H[t.k]=[];});
H.mqx=[];

function toast(m){const t=$('#toast');t.textContent=m;t.classList.add('on');clearTimeout(toast.t);toast.t=setTimeout(()=>t.classList.remove('on'),2200);}
const logEl=$('#log');let logFirst=true,lastKey={};
function log(msg,cls){
  if(logFirst){logEl.innerHTML='';logFirst=false;}
  const d=new Date(),p=n=>String(n).padStart(2,'0');
  const li=document.createElement('li');if(cls)li.className=cls;
  li.innerHTML=`<time>${p(d.getHours())}:${p(d.getMinutes())}:${p(d.getSeconds())}</time><span></span>`;
  li.lastChild.textContent=msg;logEl.prepend(li);
  while(logEl.children.length>40)logEl.lastChild.remove();
}
function send(p){return fetch(p,{cache:'no-store'}).then(r=>{if(!r.ok)throw 0;return r.text();}).catch(()=>{toast('Command failed');});}

function spark(cv,arr,col){
  const r=cv.getBoundingClientRect(),dpr=Math.min(devicePixelRatio||1,2);
  if(!r.width)return;
  const W=Math.round(r.width*dpr),Hh=Math.round(r.height*dpr);
  if(cv.width!==W||cv.height!==Hh){cv.width=W;cv.height=Hh;}
  const g=cv.getContext('2d');g.setTransform(dpr,0,0,dpr,0,0);g.clearRect(0,0,r.width,r.height);
  if(arr.length<2)return;
  let mn=Math.min(...arr),mx=Math.max(...arr);if(mx-mn<1e-6){mn-=1;mx+=1;}
  const pt=(v,i)=>[(i+N-arr.length)/(N-1)*r.width,r.height-3-(v-mn)/(mx-mn)*(r.height-6)];
  g.beginPath();arr.forEach((v,i)=>{const[x,y]=pt(v,i);i?g.lineTo(x,y):g.moveTo(x,y);});
  g.strokeStyle=col;g.lineWidth=2;g.lineJoin='round';g.stroke();
  const[lx,ly]=pt(arr[arr.length-1],arr.length-1);g.beginPath();g.arc(lx,ly,3,0,7);g.fillStyle=col;g.fill();
}
function chart(){
  const cv=$('#chart'),r=cv.getBoundingClientRect(),dpr=Math.min(devicePixelRatio||1,2);
  if(!r.width)return;
  cv.width=Math.round(r.width*dpr);cv.height=Math.round(r.height*dpr);
  const g=cv.getContext('2d');g.setTransform(dpr,0,0,dpr,0,0);
  g.strokeStyle='#d3d9c8';g.lineWidth=1;g.fillStyle='#8a978c';g.font='10px ui-monospace,monospace';
  for(let i=0;i<=4;i++){const y=4+(r.height-8)*i/4;g.beginPath();g.moveTo(26,y);g.lineTo(r.width,y);g.stroke();
    g.fillText(100-i*25,0,y+3);}
  const ser=[[H.temperature,'#1b9ab5',60],[H.humidity,'#1c7a49',100],[H.soil_moisture,'#c98200',100],[H.mqx,'#b0467a',100]];
  ser.forEach(([a,c,mx])=>{if(a.length<2)return;g.beginPath();
    a.forEach((v,i)=>{const x=26+(i+N-a.length)/(N-1)*(r.width-26),y=4+(r.height-8)*(1-Math.min(v/mx,1));i?g.lineTo(x,y):g.moveTo(x,y);});
    g.strokeStyle=c;g.lineWidth=2;g.lineJoin='round';g.stroke();});
}

function radar(ts){
  requestAnimationFrame(radar);
  if(radar.l&&ts-radar.l<32)return;radar.l=ts;
  const cv=$('#radar'),r=cv.getBoundingClientRect(),dpr=Math.min(devicePixelRatio||1,2);
  if(!r.width)return;
  const W=Math.round(r.width*dpr),Hh=Math.round(r.height*dpr);
  if(cv.width!==W||cv.height!==Hh){cv.width=W;cv.height=Hh;}
  const g=cv.getContext('2d');g.setTransform(dpr,0,0,dpr,0,0);g.clearRect(0,0,r.width,r.height);
  const w=r.width,h=r.height,cx=w/2,cy=h-14,R=Math.min(w/2-14,h-30),d=S.d,hl=d?d.hl!==0:true;
  const th=a=>-(hl?a:180-a)*Math.PI/180;
  const P=(a,q)=>[cx+Math.cos(th(a))*q,cy+Math.sin(th(a))*q];
  g.lineWidth=1;g.strokeStyle='rgba(125,240,176,.16)';g.fillStyle='rgba(125,240,176,.55)';g.font='10px ui-monospace,monospace';
  [1,2,3].forEach(k=>{g.beginPath();g.arc(cx,cy,R*k/3,Math.PI,2*Math.PI);g.stroke();g.fillText(50*k,cx+R*k/3-12,cy+12);});
  [0,45,90,135,180].forEach(a=>{const[x,y]=P(a,R);g.beginPath();g.moveTo(cx,cy);g.lineTo(x,y);g.stroke();});
  const pr=(ts/16)%R;g.strokeStyle=`rgba(125,240,176,${.3*(1-pr/R)})`;g.beginPath();g.arc(cx,cy,pr,Math.PI,2*Math.PI);g.stroke();
  const dA=S.tAngle-S.angle;if(Math.abs(dA)>.4)S.dir=Math.sign(dA);S.angle+=dA*.22;
  for(let i=0;i<14;i++){const a0=S.angle-S.dir*i*1.6,a1=S.angle-S.dir*(i+1)*1.6,[x1,y1]=P(a0,R),[x2,y2]=P(a1,R);
    g.beginPath();g.moveTo(cx,cy);g.lineTo(x1,y1);g.lineTo(x2,y2);g.closePath();g.fillStyle=`rgba(125,240,176,${.2*(1-i/14)})`;g.fill();}
  if(d&&d.sw){g.lineCap='round';g.lineWidth=6;
    d.sw.forEach((v,i)=>{if(v<=0||v>150)return;const age=d.sa[i]*100,al=Math.max(.12,1-age/9000);if(age>9000)return;
      const q=v/150*R,a=10+i*10,[x1,y1]=P(a-4,q),[x2,y2]=P(a+4,q);
      g.strokeStyle=v<20?`rgba(255,107,95,${al})`:`rgba(125,240,176,${al})`;g.beginPath();g.moveTo(x1,y1);g.lineTo(x2,y2);g.stroke();});g.lineCap='butt';}
  const[hx,hy]=P(S.angle,R);g.strokeStyle='#7df0b0';g.lineWidth=2;g.beginPath();g.moveTo(cx,cy);g.lineTo(hx,hy);g.stroke();
  if(d&&d.obstacle_distance!=null&&d.obstacle_distance<=150){const q=d.obstacle_distance/150*R,[x,y]=P(S.angle,q);
    g.fillStyle=d.obstacle_distance<20?'#ff6b5f':'#fff';g.beginPath();g.arc(x,y,4,0,7);g.fill();}
  g.fillStyle='#7df0b0';g.beginPath();g.arc(cx,cy,5,0,7);g.fill();
}

const VEC={FWD:'Driving forward',REV:'Reversing',LEFT:'Turning left',RIGHT:'Turning right',STOP:'Parked'};
const STEP=[0,1,2,3,3,3,4,4];
function note(key,val,msg,cls){if(lastKey[key]!==undefined&&lastKey[key]!==val)log(msg,cls);lastKey[key]=val;}
function render(d){
  S.d=d;
  const $t=(i,v)=>{const e=$(i);if(e.textContent!==String(v))e.textContent=v;};
  $('#linkTag').textContent='Live';$('#linkTag').className='tag live';
  const up=d.uptime,p=n=>String(n).padStart(2,'0');
  $t('#upTag',`${Math.floor(up/3600)}:${p(Math.floor(up%3600/60))}:${p(up%60)}`);
  let hd=d.auto?'Autopilot: '+d.mission.toLowerCase():(VEC[d.motor_state]||d.motor_state);
  if(d.obstacle_distance!=null)hd+=` · ${d.obstacle_distance} cm ahead`;
  $t('#headline',hd);
  $('#eyes').setAttribute('class','eyes m-'+d.mood);
  $t('#vMotor',d.motor_state);$t('#vMood',d.mood[0]+d.mood.slice(1).toLowerCase());$t('#vCli',d.clients);$t('#vHeap',Math.round(d.free_heap/1024)+' KB');

  S.tAngle=d.servo_angle;$t('#rdA',d.servo_angle+'°');$t('#rdD',d.obstacle_distance==null?'--':d.obstacle_distance+' cm');
  if(!S.drag)$('#svSlider').value=d.servo_angle;$t('#svOut',($('#svSlider').value)+'°');

  $('#swAuto').checked=d.auto;$('#swGuard').checked=d.guard;$('#swSweep').checked=d.sweep_on;
  if(!S.holdTouch){$('#swHold').checked=d.hold;S.hold=d.hold;}
  $t('#apSub',d.auto?d.mission.charAt(0)+d.mission.slice(1).toLowerCase():(d.sweep_on?'Off. Radar is sweeping.':'Off. You are driving.'));
  [...$('#flow').children].forEach((li,i)=>li.classList.toggle('on',d.auto&&STEP[d.av]===i));
  $t('#stAvoid',d.avoid_count);$t('#stTurn',d.last_turn==='NONE'?'--':d.last_turn[0]+d.last_turn.slice(1).toLowerCase());

  if(!S.dragSpd){$('#spdSlider').value=d.speed;}
  $t('#spd',d.speed);$('#spdSlider').style.setProperty('--p',d.speed+'%');
  $t('#spdMode',d.speed<1?'Parked':d.speed<34?'Eco':d.speed<67?'Cruise':d.speed<90?'Fast':'Full power');
  $('#svSlider').style.setProperty('--p',((($('#svSlider').value-10)/160)*100)+'%');

  const al=[];
  if(d.valid_obstacle&&d.obstacle_distance!=null&&d.obstacle_distance<20)al.push(['err',`Obstacle ${d.obstacle_distance} cm ahead`]);
  if(d.humidity!=null&&d.humidity>85)al.push(['',`High humidity, ${d.humidity}%`]);
  if(d.soil_moisture!=null&&d.soil_moisture<25)al.push(['',`Soil is dry, ${d.soil_moisture}%`]);
  if(!d.valid_temp||!d.valid_soil)al.push(['err','A sensor is not responding. Check wiring.']);
  if(d.mq2>2500||d.mq135>2500)al.push(['',`Air sensor reading is high (MQ-2 ${d.mq2}, MQ-135 ${d.mq135})`]);
  if(d.mission==='GUARD STOP')al.push(['',"Collision guard stopped the rover"]);
  const ak=al.map(a=>a[1]).join('|');
  if(ak!==lastKey.al){lastKey.al=ak;$('#alerts').innerHTML='';al.forEach(([c,m])=>{const e=document.createElement('div');e.className='al '+c;e.textContent=m;$('#alerts').append(e);});}

  TILES.forEach(t=>{
    const v=d[t.k],ok=t.v?d[t.v]!==false:true,e=$('#r_'+t.k);
    const bad=v==null||!ok,warn=!bad&&t.w&&t.w(v);
    e.className='rw'+(bad?' bad':warn?' warn':'');
    const vv=e.querySelector('.v');const txt=v==null?'--':v;
    vv.firstChild.textContent=txt;
    if(v!=null){const a=H[t.k];a.push(+v);if(a.length>N)a.shift();spark(e.querySelector('canvas'),a,t.c);}
  });
  H.mqx.push(d.mq2/4095*100);if(H.mqx.length>N)H.mqx.shift();chart();

  note('auto',d.auto,d.auto?'Autopilot engaged':'Autopilot off');
  note('mission',d.mission,'Mission: '+d.mission.toLowerCase());
  note('mood',d.mood,'Rover mood: '+d.mood.toLowerCase());
  note('avoid',d.avoid_count,'Obstacle dodged, turned '+d.last_turn.toLowerCase());
  note('guard',d.mission==='GUARD STOP',d.mission==='GUARD STOP'?'Collision guard stopped the rover':'Guard released','w');
}

let to;
async function poll(){
  const ac=new AbortController(),tm=setTimeout(()=>ac.abort(),2000);
  try{const r=await fetch('/sensors',{cache:'no-store',signal:ac.signal});render(await r.json());S.fail=0;}
  catch(e){if(++S.fail>=2){$('#linkTag').textContent='Offline';$('#linkTag').className='tag dead';$('#headline').textContent='No signal from the rover';}}
  finally{clearTimeout(tm);to=setTimeout(poll,document.hidden?2500:650);}
}

// controls
const bool=e=>e.target.checked?1:0;
$('#swAuto').addEventListener('change',e=>{send('/auto?value='+bool(e));setTimeout(()=>{clearTimeout(to);poll();},150);});
$('#swGuard').addEventListener('change',e=>send('/guard?value='+bool(e)));
$('#swSweep').addEventListener('change',e=>send('/autoscan?value='+bool(e)).then(()=>{clearTimeout(to);poll();}));
$('#swHold').addEventListener('change',e=>{S.hold=e.target.checked;S.holdTouch=true;send('/hold?value='+bool(e)).then(()=>S.holdTouch=false);});
let sd=null;
$('#spdSlider').addEventListener('pointerdown',()=>S.dragSpd=true);
$('#spdSlider').addEventListener('input',e=>{$('#spd').textContent=e.target.value;e.target.style.setProperty('--p',e.target.value+'%');
  clearTimeout(sd);sd=setTimeout(()=>send('/speed?value='+e.target.value),90);});
$('#spdSlider').addEventListener('change',e=>{send('/speed?value='+e.target.value);S.dragSpd=false;});
let vd=null;
$('#svSlider').addEventListener('pointerdown',()=>S.drag=true);
$('#svSlider').addEventListener('input',e=>{$('#svOut').textContent=e.target.value+'°';e.target.style.setProperty('--p',((e.target.value-10)/160*100)+'%');
  clearTimeout(vd);vd=setTimeout(()=>send('/servo?angle='+e.target.value),90);});
$('#svSlider').addEventListener('change',e=>{send('/servo?angle='+e.target.value);S.drag=false;});
document.querySelectorAll('.pre button').forEach(b=>b.addEventListener('click',()=>{
  const hl=S.d?S.d.hl!==0:true,m={L:hl?160:20,C:90,R:hl?20:160};send('/servo?angle='+m[b.dataset.a]);}));

let held=null,hold=null;
function press(c,btn){
  send('/'+c);
  if(S.hold&&c!=='stop'){clearInterval(hold);hold=setInterval(()=>send('/'+c),250);held=c;}
  if(btn)btn.classList.add('dn');
}
function release(btn){
  if(btn)btn.classList.remove('dn');
  if(held){clearInterval(hold);held=null;send('/stop');}
}
document.querySelectorAll('.k').forEach(b=>{
  b.addEventListener('pointerdown',e=>{e.preventDefault();b.setPointerCapture(e.pointerId);press(b.dataset.c,b);});
  ['pointerup','pointercancel','lostpointercapture'].forEach(ev=>b.addEventListener(ev,()=>release(b)));
});
const KM={w:'forward',arrowup:'forward',s:'backward',arrowdown:'backward',a:'left',arrowleft:'left',d:'right',arrowright:'right',' ':'stop'};
let kd=null;
addEventListener('keydown',e=>{if(e.repeat||e.target.tagName==='INPUT'&&e.target.type!=='checkbox')return;
  const c=KM[e.key.toLowerCase()];if(!c)return;e.preventDefault();kd=c;press(c,document.querySelector(`[data-c=${c}]`));});
addEventListener('keyup',e=>{const c=KM[e.key.toLowerCase()];if(!c||c!==kd)return;kd=null;release(document.querySelector(`[data-c=${c}]`));});
document.addEventListener('visibilitychange',()=>{if(!document.hidden){clearTimeout(to);poll();}else release(null);});
addEventListener('resize',chart);

requestAnimationFrame(radar);poll();
})();
</script>
</body>
</html>
)HTMLPAGE";

//====================================================================
// 26. HTTP HANDLERS
//====================================================================
void handleRoot() { server.send_P(200, "text/html", INDEX_HTML); }

static void driveCmd(void (*fn)()) {
  if (autonomousModeActive) setAutonomous(false);   // any manual command takes over
  tLastDriveCmd = millis();
  fn();
  setMission(R.motorState == "STOP" ? "IDLE" : "MANUAL");
  server.send(200, "text/plain", "OK");
}
void handleForward()  { driveCmd(motorForward);  }
void handleBackward() { driveCmd(motorBackward); }
void handleLeft()     { driveCmd(motorLeft);     }
void handleRight()    { driveCmd(motorRight);    }
void handleStop()     { driveCmd(motorStop);     }

void handleSpeed() {
  if (server.hasArg("value")) {
    setMotorSpeedPercent(server.arg("value").toInt());
    server.send(200, "text/plain", "OK");
  } else server.send(400, "text/plain", "Missing value");
}

void handleServo() {
  if (!server.hasArg("angle")) { server.send(400, "text/plain", "Missing angle"); return; }
  if (autonomousModeActive)    { server.send(409, "text/plain", "AUTOPILOT ACTIVE"); return; }
  if (autoServoScanActive) autoServoScanActive = false;
  servoGoto(server.arg("angle").toInt());
  server.send(200, "text/plain", "OK");
}

void handleSensors() {
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "application/json", buildSensorsJson());
}

void handleAuto() {
  if (!server.hasArg("value")) { server.send(400, "text/plain", "Missing value"); return; }
  setAutonomous(server.arg("value").toInt() != 0);
  server.send(200, "text/plain", autonomousModeActive ? "ON" : "OFF");
}

void handleAutoScan() {
  if (autonomousModeActive) { server.send(409, "text/plain", "AUTOPILOT ACTIVE"); return; }
  bool on = server.hasArg("value") ? (server.arg("value").toInt() != 0) : !autoServoScanActive;
  setSweep(on);
  server.send(200, "text/plain", autoServoScanActive ? "ON" : "OFF");
}

void handleGuard() {
  if (server.hasArg("value")) guardActive = (server.arg("value").toInt() != 0);
  server.send(200, "text/plain", guardActive ? "ON" : "OFF");
}

void handleHold() {
  if (server.hasArg("value")) holdModeActive = (server.arg("value").toInt() != 0);
  tLastDriveCmd = millis();
  server.send(200, "text/plain", holdModeActive ? "ON" : "OFF");
}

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
  server.on("/auto",     handleAuto);
  server.on("/autoscan", handleAutoScan);
  server.on("/guard",    handleGuard);
  server.on("/hold",     handleHold);
  server.begin();
}

//====================================================================
// 27. BOOT ANIMATION
//====================================================================
void stateInit() {
  R.temperature=0; R.tempValid=false;
  R.humidity=0;    R.humValid=false;
  R.soilTemperature=0; R.soilTempValid=false;
  R.soilRaw=0; R.soilMoisture=0; R.soilValid=false;
  R.mq2=0; R.mq135=0; R.gasValid=false;
  R.obstacleDistanceCm=-1; R.obstacleValid=false;
  R.motorState="STOP";
  R.speedPercent=60; R.speedDisplayed=60;
  R.servoAngle=SERVO_HOME_ANGLE;
  R.missionState="IDLE";
  R.moodString="IDLE";
  R.page=PAGE_FACE;
  R.timestamp=0;
  speedExact = 60.0f;
  sweepClear();
}

void bootStage1() {
  tft.fillScreen(C_BG);
  delay(120);
}

void bootStageEmblem() {
  int cx = tft.width() / 2;
  int cy = tft.height() / 2 - 4;

  for (int r = 4; r <= 40; r += 3) { tft.drawCircle(cx, cy, r, C_BLUE_DIM); delay(14); }
  for (int r = 4; r <= 34; r += 3) { tft.drawCircle(cx, cy, r, C_BLUE);     delay(14); }

  tft.drawCircle(cx, cy, 32, C_WHITE);
  tft.drawCircle(cx, cy, 31, C_WHITE);
  tft.drawCircle(cx, cy, 26, C_BLUE);

  for (int i = 0; i < 4; i++) {
    float a0 = i * 90 * DEG_TO_RAD;
    float a1 = (i + 1) * 90 * DEG_TO_RAD;
    uint16_t col = (i % 2 == 0) ? C_BLUE : C_ACCENT;
    for (float a = a0; a < a1; a += 0.05) {
      int x1 = cx + cos(a) * 25, y1 = cy + sin(a) * 25;
      int x2 = cx + cos(a) * 30, y2 = cy + sin(a) * 30;
      tft.drawLine(x1, y1, x2, y2, col);
    }
  }
  tft.fillCircle(cx, cy, 22, C_BG);
  tft.drawCircle(cx, cy, 22, C_WHITE);
  tft.setTextColor(C_WHITE, C_BG);
  tft.setTextSize(2);
  tft.setCursor(cx - 12, cy - 14); tft.print("AS");
  tft.setTextSize(1);
  tft.setCursor(cx - 18, cy + 6); tft.print("ROVER");

  for (int i = 0; i < 4; i++) {
    float a = (millis() % 360) * DEG_TO_RAD;
    tft.drawPixel(cx + cos(a) * 33, cy + sin(a) * 33, C_ACCENT_HI);
    delay(60);
  }
}

void bootStageBrand() {
  tft.fillRect(0, tft.height() - 34, tft.width(), 34, C_BG);
  tft.setTextColor(C_WHITE, C_BG);
  tft.setTextSize(2);
  int w = 10 * 12;
  tft.setCursor((tft.width() - w) / 2, tft.height() - 30);
  tft.print("AGRI SENSE");
  tft.setTextSize(1);
  tft.setTextColor(C_ACCENT, C_BG);
  int w2 = 24 * 6;
  tft.setCursor((tft.width() - w2) / 2, tft.height() - 12);
  tft.print("SMART AGRICULTURE ROVER");
  delay(900);
}

void bootInitLine(int y, const char* label, int delayMs) {
  tft.fillRect(6, y, tft.width() - 12, 8, C_BG);
  tft.setTextColor(C_GREY, C_BG);
  tft.setTextSize(1);
  tft.setCursor(6, y);
  tft.print(label);

  int barX = tft.width() - 30;
  for (int i = 0; i < 5; i++) tft.fillRect(barX + i * 5, y + 2, 3, 4, C_BLUE_DIM);
  delay(delayMs);

  tft.fillRect(barX, y + 1, 26, 6, C_BG);
  tft.setTextColor(C_OK, C_BG);
  tft.setCursor(barX + 2, y);
  tft.print("OK");
}

void bootStage6() {
  tft.fillScreen(C_BG);
  tft.setTextColor(C_ACCENT, C_BG);
  tft.setTextSize(1);
  tft.setCursor(6, 6);
  tft.print("SYSTEM BOOT");
  tft.drawFastHLine(6, 18, tft.width() - 12, C_BORDER);

  const char* items[] = {
    "MOTOR SYSTEM","SENSOR SYSTEM","ENVIRONMENT","AIR QUALITY",
    "ULTRASONIC","SERVO SYSTEM","TFT DISPLAY","WEB CONTROL"
  };
  for (int i = 0; i < 8; i++) bootInitLine(28 + i * 13, items[i], 110);
}

void bootStage7() {
  tft.fillRect(0, 124, tft.width(), 36, C_BG);
  tft.setTextColor(C_ACCENT_HI, C_BG);
  tft.setTextSize(2);
  tft.setCursor(14, 128);
  tft.print("SYSTEM READY");
  for (int i = 0; i < 3; i++) {
    tft.drawRect(0, 0, tft.width(), tft.height(), C_ACCENT); delay(60);
    tft.drawRect(0, 0, tft.width(), tft.height(), C_BG);     delay(60);
  }
  delay(400);
}

void bootSequence() {
  bootStage1();
  bootStageEmblem();
  bootStageBrand();
  bootStage6();
  bootStage7();
}

//====================================================================
// 28. SETUP
//====================================================================
void setup() {
  Serial.begin(115200);
  delay(50);
  Serial.println("\n[AGRISENSE] Booting v5.0 Autopilot...");

  stateInit();

  tftSPI.begin(PIN_TFT_SCK, PIN_TFT_MISO, PIN_TFT_MOSI, PIN_TFT_CS);
  tft.initR(INITR_BLACKTAB);
  tft.setRotation(1);

  // Off-screen canvases for flicker-free animation (~35 KB total)
  faceCv  = new GFXcanvas16(FZ_W, FZ_H);
  radarCv = new GFXcanvas16(RDR_W, RDR_H);

  dht.begin();
  ds18b20.begin();
  pinMode(PIN_SOIL,  INPUT);
  pinMode(PIN_MQ2,   INPUT);
  pinMode(PIN_MQ135, INPUT);

  motorsInit();
  motorStop();

  ESP32PWM::allocateTimer(2);
  scanServo.setPeriodHertz(50);
  scanServo.attach(PIN_SERVO, 500, 2400);
  scanServo.write(SERVO_HOME_ANGLE);

  pinMode(PIN_TRIG, OUTPUT);
  pinMode(PIN_ECHO, INPUT);

  touchSensorBegin();

  WiFi.mode(WIFI_AP);
  WiFi.softAP(AP_SSID, AP_PASS);
  Serial.print("[AGRISENSE] AP IP: ");
  Serial.println(WiFi.softAPIP());
  webServerInit();

  bootSequence();

  currentPage       = PAGE_FACE;
  previousPageDrawn = 255;
  faceMood          = MOOD_IDLE;
  lastUserActivity  = millis();

  Serial.println("[AGRISENSE] Ready.");
}

//====================================================================
// 29. LOOP
//====================================================================
void loop() {
  unsigned long now = millis();

  obstacleScheduler();
  autoServoScanService();
  autonomousAvoidanceService();
  safetyService();
  server.handleClient();
  pageControllerService();

  if (now - tLastDHT  >= INT_DHT)  { tLastDHT  = now; updateDHT(); }
  if (now - tLastDS18 >= INT_DS18) { tLastDS18 = now; updateDS18B20(); }
  if (now - tLastSoil >= INT_SOIL) { tLastSoil = now; updateSoil(); }
  if (now - tLastGas  >= INT_GAS)  { tLastGas  = now; updateGas(); }

  R.timestamp = now;

  speedAnimationScheduler();
  moodScheduler();
  tftScheduler();
}
