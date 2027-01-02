#include <Arduino.h>
#include <esp_system.h>
#include <EEPROM.h>
#include <ArduinoJson.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SH110X.h>
#include <SCServo.h>
#include <Preferences.h>
#include <WiFi.h>
#include <WiFi.h>
#include <WebServer.h>

// ================= WiFi AP =================
#define WIFI_SSID     "BrailleGo!"
#define WIFI_PASSWORD "braillego123"
WebServer server(80);

#ifndef LED_BUILTIN
#define LED_BUILTIN 2
#endif

const uint32_t WEBSITE_COMMAND_LED_FLASH_MS = 300;
uint32_t websiteCommandLedOffAt = 0;

void flashWebsiteCommandLed() {
  digitalWrite(LED_BUILTIN, HIGH);
  websiteCommandLedOffAt = millis() + WEBSITE_COMMAND_LED_FLASH_MS;
}

void updateWebsiteCommandLed() {
  if (websiteCommandLedOffAt != 0 &&
      (int32_t)(millis() - websiteCommandLedOffAt) >= 0) {
    digitalWrite(LED_BUILTIN, LOW);
    websiteCommandLedOffAt = 0;
  }
}

// ================= OLED =================
// 0.96" 128x64 SH1106 OLED.
// Physical colour split is typically around row 16.
// Keep rows 12..20 blank so no text sits across the yellow/blue boundary.
#define OLED_WIDTH    128
#define OLED_HEIGHT   64
#define OLED_SDA_PIN  21
#define OLED_SCL_PIN  22
#define OLED_ADDRESS  0x3C

Adafruit_SH1106G display(OLED_WIDTH, OLED_HEIGHT, &Wire, -1);
bool oledReady = false;

void oledCenteredTitle(const String& title) {
  if (!oledReady) return;

  // Built-in pixel font only.
  // Try full 2x size first. If the title is too wide, keep it double-height
  // but normal-width so it still looks large and always stays on one line.
  int16_t x1, y1;
  uint16_t w, h;

  display.setTextSize(2, 2);
  display.getTextBounds(title, 0, 0, &x1, &y1, &w, &h);

  if (w <= OLED_WIDTH) {
    int16_t x = (OLED_WIDTH - (int16_t)w) / 2;
    display.setCursor(x, 0);
    display.print(title);
  } else {
    display.setTextSize(1, 2);
    display.getTextBounds(title, 0, 0, &x1, &y1, &w, &h);
    int16_t x = (OLED_WIDTH - (int16_t)w) / 2;
    if (x < 0) x = 0;
    display.setCursor(x, 0);
    display.print(title);
  }
}

void oledStatus(const String& title,
                const String& line1 = "",
                const String& line2 = "") {
  if (!oledReady) return;

  display.clearDisplay();
  display.setTextColor(SH110X_WHITE);

  oledCenteredTitle(title);

  // Rows 16..21 intentionally blank across the yellow/blue boundary.
  display.setTextSize(1);

  if (line1.length()) {
    int16_t x1, y1;
    uint16_t w, h;
    display.getTextBounds(line1, 0, 0, &x1, &y1, &w, &h);
    int16_t x = (OLED_WIDTH - (int16_t)w) / 2;
    if (x < 0) x = 0;
    display.setCursor(x, 28);
    display.print(line1);
  }

  if (line2.length()) {
    int16_t x1, y1;
    uint16_t w, h;
    display.getTextBounds(line2, 0, 0, &x1, &y1, &w, &h);
    int16_t x = (OLED_WIDTH - (int16_t)w) / 2;
    if (x < 0) x = 0;
    display.setCursor(x, 46);
    display.print(line2);
  }

  display.display();
}

void oledIdle() {
  if (!oledReady) return;

  display.clearDisplay();
  display.setTextColor(SH110X_WHITE);

  oledCenteredTitle("BRAILLEGO");

  // Rows 16..21 intentionally blank.

  // IP always on ONE line with fixed, uniform pixel scaling.
  // No horizontal/vertical stretching.
  display.setTextSize(1);
  String ip = "192.168.4.1";
  int16_t x1, y1;
  uint16_t w, h;
  display.getTextBounds(ip, 0, 0, &x1, &y1, &w, &h);
  display.setCursor((OLED_WIDTH - (int16_t)w) / 2, 34);
  display.print(ip);

  display.display();
}

void oledDrawProgressBar(uint32_t current, uint32_t total) {
  if (!oledReady) return;
  if (total == 0) total = 1;
  if (current > total) current = total;

  const int x = 8;
  const int y = 34;
  const int w = 112;
  const int h = 14;

  display.drawRect(x, y, w, h, SH110X_WHITE);

  int innerW = w - 4;
  int fillW = (uint32_t)innerW * current / total;
  if (fillW > 0) {
    display.fillRect(x + 2, y + 2, fillW, h - 4, SH110X_WHITE);
  }
}

uint8_t currentCalibrationStep = 1;

void oledCalibrationProgress(uint8_t step) {
  if (!oledReady) return;

  currentCalibrationStep = constrain(step, 1, 7);

  display.clearDisplay();
  display.setTextColor(SH110X_WHITE);

  oledCenteredTitle("CALIBRATE");

  // Rows 16..21 intentionally blank.
  oledDrawProgressBar(currentCalibrationStep, 7);

  display.setTextSize(2);
  String stepText = String(currentCalibrationStep) + "/7";
  int16_t x1, y1;
  uint16_t w, h;
  display.getTextBounds(stepText, 0, 0, &x1, &y1, &w, &h);
  display.setCursor((OLED_WIDTH - (int16_t)w) / 2, 50);
  display.print(stepText);

  display.display();
}

void oledCalibrationSaving() {
  if (!oledReady) return;

  display.clearDisplay();
  display.setTextColor(SH110X_WHITE);

  oledCenteredTitle("CALIBRATE");

  // Rows 16..21 intentionally blank.
  display.setTextSize(2);
  String saving = "SAVING...";
  int16_t x1, y1;
  uint16_t w, h;
  display.getTextBounds(saving, 0, 0, &x1, &y1, &w, &h);
  display.setCursor((OLED_WIDTH - (int16_t)w) / 2, 30);
  display.print(saving);

  display.display();
}

void oledFlashCalibrationSaving() {
  oledCalibrationSaving();
  delay(220);
  oledCalibrationProgress(currentCalibrationStep);
}

void oledPrintProgress(uint32_t current, uint32_t total) {
  if (!oledReady) return;
  if (total == 0) total = 1;
  if (current > total) current = total;

  display.clearDisplay();
  display.setTextColor(SH110X_WHITE);

  oledCenteredTitle("PRINT");

  // Rows 16..21 intentionally blank.
  oledDrawProgressBar(current, total);

  uint32_t pct = (current * 100UL) / total;
  display.setTextSize(2);

  // Fixed buffer avoids repeated heap allocation during long/repeated prints.
  char pctText[8];
  snprintf(pctText, sizeof(pctText), "%lu%%", (unsigned long)pct);

  int16_t x1, y1;
  uint16_t w, h;
  display.getTextBounds(pctText, 0, 0, &x1, &y1, &w, &h);
  display.setCursor((OLED_WIDTH - (int16_t)w) / 2, 50);
  display.print(pctText);

  display.display();
}

void oledReturning() {
  if (!oledReady) return;

  display.clearDisplay();
  display.setTextColor(SH110X_WHITE);

  oledCenteredTitle("RETURNING");

  display.display();
}

// Adaptive print progress.
// "Work units" are based on actual active braille columns plus carriage advances.
// As real work completes, the estimate is recalculated from elapsed time.
// Between checkpoints the bar moves smoothly using the learned unit duration.
bool oledTimedPrintActive = false;
uint32_t oledPrintStartedMs = 0;
uint32_t oledLastTimedUpdateMs = 0;
uint32_t oledPrintLastCheckpointMs = 0;
uint32_t oledPrintEstimatedUnitMs = 600;
uint32_t oledPrintTotalUnits = 1;
uint32_t oledPrintCompletedUnits = 0;

void oledTimedPrintStart(uint32_t totalUnits, uint32_t initialUnitEstimateMs) {
  oledPrintStartedMs = millis();
  oledLastTimedUpdateMs = 0;
  oledPrintLastCheckpointMs = oledPrintStartedMs;
  oledPrintEstimatedUnitMs = max<uint32_t>(initialUnitEstimateMs, 100UL);
  oledPrintTotalUnits = max<uint32_t>(totalUnits, 1UL);
  oledPrintCompletedUnits = 0;
  oledTimedPrintActive = true;
  oledPrintProgress(0, oledPrintTotalUnits * 1000UL);
}

void oledTimedPrintUpdate();

void oledTimedPrintCheckpoint(uint32_t completedUnits) {
  if (!oledTimedPrintActive) return;

  uint32_t now = millis();
  completedUnits = min<uint32_t>(completedUnits, oledPrintTotalUnits);

  // Learn average real duration per completed unit from the entire job so far.
  if (completedUnits > 0) {
    uint32_t elapsed = now - oledPrintStartedMs;
    uint32_t observedUnitMs = max<uint32_t>(elapsed / completedUnits, 1UL);

    // Smooth the estimate so one unusually slow/fast action does not make the bar jump.
    oledPrintEstimatedUnitMs =
        ((oledPrintEstimatedUnitMs * 2UL) + observedUnitMs) / 3UL;
  }

  oledPrintCompletedUnits = completedUnits;
  oledPrintLastCheckpointMs = now;
  oledTimedPrintUpdate();
}

void oledTimedPrintStop() {
  oledTimedPrintActive = false;
}

void oledTimedPrintUpdate() {
  if (!oledTimedPrintActive || !oledReady) return;

  uint32_t now = millis();
  if (now - oledLastTimedUpdateMs < 100) return;
  oledLastTimedUpdateMs = now;

  // Base progress from genuinely completed work.
  uint32_t progressMilliUnits = oledPrintCompletedUnits * 1000UL;

  // Smoothly animate through the current estimated unit.
  if (oledPrintCompletedUnits < oledPrintTotalUnits) {
    uint32_t sinceCheckpoint = now - oledPrintLastCheckpointMs;
    uint32_t partial = min<uint32_t>(
        950UL,
        (sinceCheckpoint * 1000UL) / max<uint32_t>(oledPrintEstimatedUnitMs, 1UL)
    );
    progressMilliUnits += partial;
  }

  uint32_t totalMilliUnits = oledPrintTotalUnits * 1000UL;

  // Never claim 100% until the actual print loop is complete.
  if (progressMilliUnits >= totalMilliUnits) {
    progressMilliUnits = totalMilliUnits - 1;
  }

  oledPrintProgress(progressMilliUnits, totalMilliUnits);
}

// ================= SMALL SERVO ON GPIO 19 =================
// Small servo is driven directly from ESP32 GPIO19 using LEDC PWM.
// The existing calibration values are still stored as old PCA9685-style ticks.
// At 50 Hz, one old PCA9685 tick is approximately 20000us / 4096.
#define SMALL_SERVO_PIN             19
#define SMALL_SERVO_FREQ            50
#define SMALL_SERVO_LEDC_CHANNEL    0
#define SMALL_SERVO_LEDC_RESOLUTION 16
#define SMALL_SERVO_PERIOD_US       20000UL

#define COL_PATTERN_COUNT 7
const uint8_t COL_PATTERNS[COL_PATTERN_COUNT] = {
  0b111, 0b011, 0b101, 0b110, 0b001, 0b010, 0b100
};

#define COL_SERVO_DEFAULT_START 500
#define COL_SERVO_DEFAULT_END   115

uint16_t colServoStart = COL_SERVO_DEFAULT_START; // kept for old saved calibration compatibility
uint16_t colServoEnd   = COL_SERVO_DEFAULT_END;   // kept for old saved calibration compatibility

#define SMALL_SERVO_MIN_TICK 0
#define SMALL_SERVO_MAX_TICK 600

uint16_t interpolatedColTick(uint16_t startTick, uint16_t endTick, uint8_t idx) {
  idx = constrain(idx, 0, COL_PATTERN_COUNT - 1);
  if (idx == 0) return startTick;
  if (idx == COL_PATTERN_COUNT - 1) return endTick;

  const uint8_t segments = COL_PATTERN_COUNT - 1;
  long numerator = ((long)(segments - idx) * startTick) + ((long)idx * endTick);
  return (uint16_t)((numerator + (segments / 2)) / segments);
}

// Small servo now uses seven individually calibrated pattern positions.
// Nothing is calculated from endpoints during printing.
uint16_t colServoTicks[COL_PATTERN_COUNT] = {
  COL_SERVO_DEFAULT_START,
  interpolatedColTick(COL_SERVO_DEFAULT_START, COL_SERVO_DEFAULT_END, 1),
  interpolatedColTick(COL_SERVO_DEFAULT_START, COL_SERVO_DEFAULT_END, 2),
  interpolatedColTick(COL_SERVO_DEFAULT_START, COL_SERVO_DEFAULT_END, 3),
  interpolatedColTick(COL_SERVO_DEFAULT_START, COL_SERVO_DEFAULT_END, 4),
  interpolatedColTick(COL_SERVO_DEFAULT_START, COL_SERVO_DEFAULT_END, 5),
  COL_SERVO_DEFAULT_END
};

uint16_t colPatternTick(uint8_t idx) {
  idx = constrain(idx, 0, COL_PATTERN_COUNT - 1);
  return constrain(colServoTicks[idx], SMALL_SERVO_MIN_TICK, SMALL_SERVO_MAX_TICK);
}

int8_t colMaskToIndex(uint8_t mask) {
  for (uint8_t i = 0; i < COL_PATTERN_COUNT; i++) {
    if (COL_PATTERNS[i] == mask) return (int8_t)i;
  }
  return -1;
}

// ================= ST3215 =================
SMS_STS stServo;
HardwareSerial ServoSerial(2);
#define ST_SERVO_ID            1
#define ST_SERVO_DEFAULT_REST   1600
#define ST_SERVO_DEFAULT_PRESS  725
#define ST_SERVO_SPEED          3000
#define ST_SERVO_ACC            254
#define BIG_SERVO_DELAY_DEFAULT 933

uint16_t stServoRest       = ST_SERVO_DEFAULT_REST;
uint16_t stServoPress      = ST_SERVO_DEFAULT_PRESS;
uint16_t bigServoCalibTick = ST_SERVO_DEFAULT_REST;
uint16_t bigServoDelayMs   = BIG_SERVO_DELAY_DEFAULT;

// ================= CARRIAGE STEPPER =================
#define STEP_PIN     18
#define DIR_PIN      17
constexpr int STEP_DELAY_US = 1000;
#define EEPROM_SIZE  64
#define STEPS_PER_MM 250L

#define BRAILLE_COL_SPACING_DEFAULT  625L
#define BRAILLE_CHAR_SPACING_DEFAULT 1550L

long colSpacingSteps  = BRAILLE_COL_SPACING_DEFAULT;
long charSpacingSteps = BRAILLE_CHAR_SPACING_DEFAULT;

#define ADDR_MIN  0
#define ADDR_MAX  4
#define ADDR_POS  8
#define ADDR_FLAG 12
class RawStepper {
 public:
  RawStepper(uint8_t stepPin, uint8_t dirPin, bool invertDirection = false)
      : stepPin_(stepPin), dirPin_(dirPin), invertDirection_(invertDirection) {}

  void setMaxSpeed(float stepsPerSecond) {
    speed_ = max(1.0f, stepsPerSecond);
    pulseDelayUs_ = constrain((long)(500000.0f / speed_), 2L, 50000L);
  }

  void setDirectionInverted(bool inverted) {
    invertDirection_ = inverted;
    hasStepped_ = false;  // force DIR pin to be refreshed on next step
  }

  void moveTo(long target) {
    target_ = target;
    hasStepped_ = false;
  }

  long currentPosition() const { return position_; }
  long targetPosition() const { return target_; }
  long distanceToGo() const { return target_ - position_; }

  void setCurrentPosition(long position) {
    position_ = position;
    target_ = position;
    hasStepped_ = false;
  }

  void stop() {
    target_ = position_;
    hasStepped_ = false;
  }

  bool run() {
    long distance = target_ - position_;
    if (distance == 0) return false;

    bool forward = distance > 0;

    if (!hasStepped_ || forward != lastDirection_) {
      bool dirLevel = invertDirection_ ? !forward : forward;
      digitalWrite(dirPin_, dirLevel ? HIGH : LOW);
      delayMicroseconds(10);
      lastDirection_ = forward;
    }

    digitalWrite(stepPin_, HIGH);
    delayMicroseconds(pulseDelayUs_);
    digitalWrite(stepPin_, LOW);
    delayMicroseconds(pulseDelayUs_);
    position_ += forward ? 1 : -1;
    hasStepped_ = true;

    return true;
  }

 private:
  uint8_t stepPin_;
  uint8_t dirPin_;

  // Retained so the existing speed controls and web sliders remain compatible.
  float speed_ = 1.0f;
  long pulseDelayUs_ = STEP_DELAY_US;

  long position_ = 0;
  long target_ = 0;

  bool hasStepped_ = false;
  bool lastDirection_ = false;
  bool invertDirection_ = false;
};

// Rail direction is globally inverted for ALL rail movement:
// printing, calibration, manual jogs, endpoint tests, and startup wiggle.
RawStepper stepper(STEP_PIN, DIR_PIN, true);
long minPosition       = 0;
long maxPosition       = 0;
bool stepperCalibrated = false;

// ================= PAPER / LINE-FEED STEPPER =================
// Second DRV8825: STEP/STP -> GPIO32, DIR -> GPIO33.
#define PAPER_STEP_PIN          32
#define PAPER_DIR_PIN           33

// Both steppers run at a fixed 1500 steps/sec; no user-adjustable speed control.
#define RAIL_MAX_SPEED_DEFAULT  1500.0f
#define PAPER_MAX_SPEED_DEFAULT 1500.0f

// 250 steps = 1.0 mm with STEPS_PER_MM = 250.
#define PAPER_JOG_SMALL_STEPS   100L
#define PAPER_JOG_LARGE_STEPS   500L
#define LINE_HEIGHT_DEFAULT      1000L

long lineHeightSteps = LINE_HEIGHT_DEFAULT;
float railMaxSpeed = RAIL_MAX_SPEED_DEFAULT;
float paperMaxSpeed = PAPER_MAX_SPEED_DEFAULT;

RawStepper paperStepper(PAPER_STEP_PIN, PAPER_DIR_PIN);

// Both DRV8825 EN pins share GPIO13. EN is active LOW and remains enabled.
#define STEPPER_ENABLE_PIN 13
volatile bool emergencyStop = false;

// Must be declared before rail movement functions, because stepperJog()
// checks this to allow unrestricted movement while setting new endpoints.
bool calibrationMode = false;
bool railCalibrationActive = false;
bool railEndpointTestActive = false;

bool railMotionUnrestrained() {
  return (calibrationMode || railCalibrationActive) && !railEndpointTestActive;
}

// Web-visible print state. A new job is rejected while printBusy is true.
volatile bool printBusy = false;
String printStatus = "Ready";

void applyFullRailProfile() {
  stepper.setMaxSpeed(railMaxSpeed);
}

void applySavedStepperSpeeds() {
  railMaxSpeed = RAIL_MAX_SPEED_DEFAULT;
  paperMaxSpeed = PAPER_MAX_SPEED_DEFAULT;
  applyFullRailProfile();
  paperStepper.setMaxSpeed(paperMaxSpeed);
}

void confirmRailPosition(long target) {
  long actual = stepper.currentPosition();
  Serial.printf("Rail coordinate confirmation: requested=%ld actual=%ld %s\n",
                target, actual, (actual == target) ? "OK" : "MISMATCH");
}

void stepperHalt() {
  stepper.stop();
  stepper.setCurrentPosition(stepper.currentPosition());

  paperStepper.stop();
  paperStepper.setCurrentPosition(paperStepper.currentPosition());

  EEPROM.put(ADDR_POS, stepper.currentPosition());
  EEPROM.commit();
}

void safeDelay(int ms) {
  unsigned long start = millis();
  while (millis() - start < (unsigned long)ms) {
    server.handleClient();
    oledTimedPrintUpdate();
    if (emergencyStop) return;
  }
}

float stepsToMm(long steps) { return steps / (float)STEPS_PER_MM; }

void stepperSavePos() {
  EEPROM.put(ADDR_POS, stepper.currentPosition());
  EEPROM.commit();
}

void stepperSaveEEPROM() {
  EEPROM.put(ADDR_MIN, minPosition);
  EEPROM.put(ADDR_MAX, maxPosition);
  EEPROM.put(ADDR_POS, stepper.currentPosition());
  EEPROM.put(ADDR_FLAG, (int)1);
  EEPROM.commit();
}

void assumeRailAtStart() {
  minPosition = 0;
  maxPosition = 100000L;
  stepper.setCurrentPosition(minPosition);
  stepperCalibrated = true;

  Serial.println("Rail startup assumed at stepper_start position — wide safe range enabled.");
}

void stepperLoadEEPROM() {
  int flag;
  EEPROM.get(ADDR_FLAG, flag);

  if (flag == 1) {
    long savedLastPos;
    EEPROM.get(ADDR_MIN, minPosition);
    EEPROM.get(ADDR_MAX, maxPosition);
    EEPROM.get(ADDR_POS, savedLastPos);

    if (minPosition == maxPosition) {
      assumeRailAtStart();
      Serial.printf("Rail EEPROM endpoints invalid (%ld == %ld); assuming start position instead.\n",
                    minPosition, maxPosition);
      return;
    }

    // Printing starts from the saved stepper_start endpoint. The carriage is
    // physically placed there before power-up, so the first print begins with
    // ZERO rail movement.
    long printStart = minPosition;

    stepper.setCurrentPosition(printStart);
    stepperCalibrated = true;

    EEPROM.put(ADDR_POS, printStart);
    EEPROM.commit();

    Serial.printf(
        "Rail loaded — Start:%ld End:%ld SavedLastPos:%ld IGNORED; assuming carriage at PRINT START (%ld).\n",
        minPosition, maxPosition, savedLastPos, printStart);
  } else {
    assumeRailAtStart();
    Serial.println("Rail not calibrated. Assuming start position on power-up.");
  }
}


void stepperMoveWithServo(long target, uint16_t servoTick);

// Reload only the saved print calibration values that affect output.
// This is called before every print so the machine uses flash/EEPROM-saved
// calibration, not stale browser/display values.
// It deliberately does NOT reset the current stepper position from ADDR_POS,
  // because that would lie about where the carriage physically is.
Preferences prefs;

void loadSavedCalibrationForPrint() {
  prefs.begin("servo", true);
  bool servoCal = prefs.getBool("calibrated", false);
  if (servoCal) {
    colServoStart = prefs.getUShort("colStart", COL_SERVO_DEFAULT_START);
    colServoEnd   = prefs.getUShort("colEnd",   COL_SERVO_DEFAULT_END);

    for (uint8_t i = 0; i < COL_PATTERN_COUNT; i++) {
      char key[8];
      snprintf(key, sizeof(key), "col%d", i);
      uint16_t fallback = interpolatedColTick(colServoStart, colServoEnd, i);
      colServoTicks[i] = constrain(prefs.getUShort(key, fallback),
                                   SMALL_SERVO_MIN_TICK,
                                   SMALL_SERVO_MAX_TICK);
    }

    colServoStart    = colServoTicks[0];
    colServoEnd      = colServoTicks[COL_PATTERN_COUNT - 1];
    stServoRest      = prefs.getUShort("bigRest",   ST_SERVO_DEFAULT_REST);
    stServoPress     = prefs.getUShort("bigPress",  ST_SERVO_DEFAULT_PRESS);
    bigServoDelayMs  = prefs.getUShort("bigDelay",  BIG_SERVO_DELAY_DEFAULT);
    colSpacingSteps  = prefs.getLong("colSteps",    BRAILLE_COL_SPACING_DEFAULT);
    charSpacingSteps = prefs.getLong("charSteps",  BRAILLE_CHAR_SPACING_DEFAULT);
    lineHeightSteps  = prefs.getLong("lineSteps",  LINE_HEIGHT_DEFAULT);
    railMaxSpeed     = RAIL_MAX_SPEED_DEFAULT;
    paperMaxSpeed    = PAPER_MAX_SPEED_DEFAULT;
    applySavedStepperSpeeds();
  }
  prefs.end();

  int railFlag;
  EEPROM.get(ADDR_FLAG, railFlag);
  if (railFlag == 1) {
    EEPROM.get(ADDR_MIN, minPosition);
    EEPROM.get(ADDR_MAX, maxPosition);
    if (minPosition == maxPosition) {
      assumeRailAtStart();
      Serial.println("Print calibration: invalid rail range, assuming start position.");
    } else {
      stepperCalibrated = true;
    }
  } else {
    assumeRailAtStart();
    Serial.println("Print calibration: no rail range saved, assuming start position.");
  }

  Serial.printf("Print calibration loaded — Rail:%ld..%ld Col:%ld Char:%ld Ticks:",
                minPosition, maxPosition, colSpacingSteps, charSpacingSteps);
  for (uint8_t i = 0; i < COL_PATTERN_COUNT; i++) Serial.printf(" %d", colServoTicks[i]);
  Serial.println();
}

long railPrintDirection() {
  return (maxPosition >= minPosition) ? 1L : -1L;
}

bool railSafeRangeValid() {
  if (!stepperCalibrated) return false;
  return maxPosition != minPosition;
}

long safeRailStartPosition() {
  return minPosition;
}

long safeRailEndPosition() {
  return maxPosition;
}

long railSafeLow() {
  return min(safeRailStartPosition(), safeRailEndPosition());
}

long railSafeHigh() {
  return max(safeRailStartPosition(), safeRailEndPosition());
}

bool railTargetOK(long target) {
  if (!stepperCalibrated) return true;

  if (!railSafeRangeValid()) {
    Serial.println("Rail move rejected: calibrated endpoints are identical.");
    printStatus = "Rail calibration endpoints are identical";
    return false;
  }

  long low = railSafeLow();
  long high = railSafeHigh();

  if (target >= low && target <= high) return true;

  Serial.printf("Rail move rejected — target %ld outside endpoint range %ld..%ld (saved endpoints %ld..%ld)\n",
                target, low, high, minPosition, maxPosition);
  printStatus = "Rail endpoint limit: requested move was blocked";
  return false;
}

long clampRailTarget(long target) {
  if (!stepperCalibrated || !railSafeRangeValid()) return target;
  return constrain(target, railSafeLow(), railSafeHigh());
}

void stepperMoveRaw(long target);

bool printMoveWithServo(long target, uint16_t servoTick, bool moveServo = true) {
  if (!railTargetOK(target)) return false;

  // Guarantee every print move uses the full calibrated rail profile.
  applyFullRailProfile();

  if (moveServo) {
    stepperMoveWithServo(target, servoTick);
  } else {
    stepperMoveRaw(target);
  }
  return !emergencyStop;
}

void stepperMoveRaw(long target) {
  if (emergencyStop) return;

  // Always use the same maximum rail motion profile in action and calibration.
  applyFullRailProfile();

  // HARD RAIL SAFETY OUTSIDE RAIL CALIBRATION:
  // During rail calibration the old saved endpoints must NOT restrict travel,
  // because the purpose of calibration is to establish new endpoints.
  if (stepperCalibrated && !calibrationMode && !railCalibrationActive) {
    if (!railSafeRangeValid()) {
      printStatus = "Rail calibration endpoints are identical";
      return;
    }

    long clamped = clampRailTarget(target);
    if (clamped != target) {
      Serial.printf("Rail target clamped from %ld to %ld to protect SAVED endpoints.\n",
                    target, clamped);
      target = clamped;
    }
  }

  stepper.moveTo(target);
  while (stepper.distanceToGo() != 0) {
    server.handleClient();
    stepper.run();
    if (emergencyStop) break;
  }

  stepper.moveTo(stepper.currentPosition());

  stepperSavePos();
  confirmRailPosition(target);
  if (emergencyStop) stepperHalt();

  // Refresh OLED only after the rail has stopped, never during pulse generation.
  oledTimedPrintUpdate();

}

void smallServoWrite(uint16_t requestedTick);

void stepperMoveWithServo(long target, uint16_t servoTick) {
  if (emergencyStop) return;

  // Printing uses the identical maximum rail motion profile as calibration.
  applyFullRailProfile();

  if (!railTargetOK(target)) return;

  smallServoWrite(servoTick);
  stepper.moveTo(target);
  while (stepper.distanceToGo() != 0) {
    server.handleClient();
    stepper.run();
    if (emergencyStop) break;
  }

  stepper.moveTo(stepper.currentPosition());

  stepperSavePos();
  confirmRailPosition(target);
  if (emergencyStop) stepperHalt();

  // Refresh OLED only after the rail has stopped, never during pulse generation.
  oledTimedPrintUpdate();

}

void stepperJog(long steps) {
  if (emergencyStop) return;

  // Calibration/manual jogging uses the same maximum rail motion profile.
  applyFullRailProfile();

  long target = stepper.currentPosition() + steps;

  // HARD RAIL SAFETY EXCEPT WHILE SETTING NEW RAIL ENDPOINTS:
  // railCalibrationActive deliberately removes the old endpoint limits so the
  // carriage can be positioned beyond them while defining a new range.
  if (stepperCalibrated && !calibrationMode && !railCalibrationActive) {
    if (!railSafeRangeValid()) {
      printStatus = "Rail calibration endpoints are identical";
      return;
    }

    long requestedTarget = target;
    target = clampRailTarget(target);

    if (target != requestedTarget) {
      Serial.printf("Rail jog clamped from %ld to %ld to protect SAVED endpoints.\n",
                    requestedTarget, target);
    }
  }

  stepper.moveTo(target);
  while (stepper.distanceToGo() != 0) {
    server.handleClient();
    stepper.run();
    if (emergencyStop) break;
  }

  stepper.moveTo(stepper.currentPosition());

  stepperSavePos();
  confirmRailPosition(target);
  if (emergencyStop) stepperHalt();

  oledTimedPrintUpdate();

}


void paperStepperMoveTo(long target, bool serviceWeb = true) {
  if (emergencyStop) return;

  // Same blocking movement pattern as the rail stepper.
  // Only the motor object, target distance and configured speed are different.
  paperStepper.setMaxSpeed(paperMaxSpeed);

  paperStepper.moveTo(target);
  while (paperStepper.distanceToGo() != 0) {
    if (serviceWeb) server.handleClient();
    paperStepper.run();
    if (emergencyStop) break;
  }

  // Explicitly stop at the actual position, exactly as the rail movement does.
  paperStepper.moveTo(paperStepper.currentPosition());

  Serial.printf("Paper coordinate confirmation: requested=%ld actual=%ld %s\n",
                target,
                paperStepper.currentPosition(),
                (paperStepper.currentPosition() == target) ? "OK" : "MISMATCH");

  if (emergencyStop) stepperHalt();

  oledTimedPrintUpdate();
}

void paperStepperJog(long steps) {
  paperStepperMoveTo(paperStepper.currentPosition() + steps, false);
  Serial.printf("Paper stepper position: %ld\n", paperStepper.currentPosition());
}

// ================= GLOBAL STATE =================
volatile bool triggerOscillate = false;
String pendingText = "";
bool performativeMode = false;


uint8_t  calibSmallPatternIndex = 0;
uint16_t calibSmallTick = COL_SERVO_DEFAULT_START;

// ================= SMALL SERVO =================
uint32_t smallServoTickToMicros(uint16_t tick) {
  return ((uint32_t)tick * SMALL_SERVO_PERIOD_US) / 4096UL;
}

void smallServoWrite(uint16_t requestedTick) {
  uint16_t safeTick = constrain(requestedTick, SMALL_SERVO_MIN_TICK, SMALL_SERVO_MAX_TICK);
  uint32_t pulseUs = smallServoTickToMicros(safeTick);
  uint32_t duty = (pulseUs * ((1UL << SMALL_SERVO_LEDC_RESOLUTION) - 1)) / SMALL_SERVO_PERIOD_US;

#if defined(ESP_ARDUINO_VERSION_MAJOR) && ESP_ARDUINO_VERSION_MAJOR >= 3
  ledcWrite(SMALL_SERVO_PIN, duty);
#else
  ledcWrite(SMALL_SERVO_LEDC_CHANNEL, duty);
#endif
}

void littleServoRaw(uint16_t ticks) {
  smallServoWrite(ticks);
}

// ================= BIG SERVO =================
void bigServoOscillate() {
  if (performativeMode) {
    safeDelay(100);
  } else {
    stServo.WritePosEx(ST_SERVO_ID, stServoPress, ST_SERVO_SPEED, ST_SERVO_ACC);
    safeDelay(bigServoDelayMs);
    if (emergencyStop) {
      stServo.WritePosEx(ST_SERVO_ID, stServoRest, ST_SERVO_SPEED, ST_SERVO_ACC);
      return;
    }
    stServo.WritePosEx(ST_SERVO_ID, stServoRest, ST_SERVO_SPEED, ST_SERVO_ACC);
    safeDelay(1200);
  }
}

void bigServoOscillateRaw() {
  stServo.WritePosEx(ST_SERVO_ID, stServoPress, ST_SERVO_SPEED, ST_SERVO_ACC);
  safeDelay(bigServoDelayMs);
  if (emergencyStop) {
    stServo.WritePosEx(ST_SERVO_ID, stServoRest, ST_SERVO_SPEED, ST_SERVO_ACC);
    return;
  }
  stServo.WritePosEx(ST_SERVO_ID, stServoRest, ST_SERVO_SPEED, ST_SERVO_ACC);
  safeDelay(1200);
}

// ================= PRESS COLUMN =================
void pressColumn(uint8_t colMask) {
  if (colMask == 0 || emergencyStop) return;
  safeDelay(performativeMode ? 30 : 200);
  if (emergencyStop) return;
  bigServoOscillate();
}
// ================= CALIBRATION =================
void enterCalibrationMode() {
  calibrationMode = true;
  calibSmallPatternIndex = 0;
  calibSmallTick = colPatternTick(calibSmallPatternIndex);
  bigServoCalibTick = stServoRest;
  littleServoRaw(calibSmallTick);
  printStatus = "Calibration mode: open 192.168.4.1";
  oledCalibrationProgress(1);
}

void handleCalibrationCommand(String cmd) {
  cmd.trim();

  if (cmd == "exit_calib") {
    calibrationMode = false;
    railCalibrationActive = false;
    printStatus = "Ready";
    oledIdle();
    return;
  }

  if (cmd.startsWith("calib_step:")) {
    uint8_t step = (uint8_t)constrain(cmd.substring(11).toInt(), 1, 7);
    oledCalibrationProgress(step);
    return;
  }

  if (cmd == "save") {
    for (uint8_t i = 0; i < COL_PATTERN_COUNT; i++) {
      colServoTicks[i] = constrain(colServoTicks[i], SMALL_SERVO_MIN_TICK, SMALL_SERVO_MAX_TICK);
    }
    colServoStart = colServoTicks[0];
    colServoEnd   = colServoTicks[COL_PATTERN_COUNT - 1];

    prefs.begin("servo", false);
    prefs.putUShort("colStart", colServoStart);
    prefs.putUShort("colEnd",   colServoEnd);
    for (uint8_t i = 0; i < COL_PATTERN_COUNT; i++) {
      char key[8];
      snprintf(key, sizeof(key), "col%d", i);
      prefs.putUShort(key, colServoTicks[i]);
    }
    prefs.putUShort("bigRest",   stServoRest);
    prefs.putUShort("bigPress",  stServoPress);
    prefs.putUShort("bigDelay",  bigServoDelayMs);
    prefs.putLong("colSteps",    colSpacingSteps);
    prefs.putLong("charSteps",  charSpacingSteps);
    prefs.putLong("lineSteps",  lineHeightSteps);
    prefs.putFloat("railSpeed", RAIL_MAX_SPEED_DEFAULT);
    prefs.putFloat("paperSpeed", PAPER_MAX_SPEED_DEFAULT);
    prefs.putBool("calibrated", true);
    prefs.end();

    applySavedStepperSpeeds();

    calibrationMode = false;
    railCalibrationActive = false;
    printStatus = "Calibration saved";
    oledCalibrationSaving();
    Serial.printf("Saved — ColTicks:");
    for (uint8_t i = 0; i < COL_PATTERN_COUNT; i++) Serial.printf(" %d", colServoTicks[i]);
    Serial.printf(" BigRest:%d BigPress:%d BigDelay:%u Col:%ld Char:%ld Line:%ld\n",
                  stServoRest, stServoPress, bigServoDelayMs,
                  colSpacingSteps, charSpacingSteps, lineHeightSteps);
    delay(900);
    printStatus = "Ready";
    oledIdle();
    return;
  }

  if (cmd.startsWith("edit_pat:")) {
    calibSmallPatternIndex = (uint8_t)constrain(cmd.substring(9).toInt(), 0, COL_PATTERN_COUNT - 1);
    calibSmallTick = colPatternTick(calibSmallPatternIndex);
    littleServoRaw(calibSmallTick);
    Serial.printf("Editing pattern %d (%d%d%d) — tick: %d\n", calibSmallPatternIndex,
                  (COL_PATTERNS[calibSmallPatternIndex] >> 0) & 1,
                  (COL_PATTERNS[calibSmallPatternIndex] >> 1) & 1,
                  (COL_PATTERNS[calibSmallPatternIndex] >> 2) & 1,
                  calibSmallTick);
    return;
  }

  // Backwards-compatible aliases from the old endpoint UI.
  if (cmd == "edit_start") {
    handleCalibrationCommand("edit_pat:0");
    return;
  }

  if (cmd == "edit_end") {
    handleCalibrationCommand("edit_pat:6");
    return;
  }

  if (cmd.startsWith("small_abs:")) {
    uint16_t target = (uint16_t)constrain(cmd.substring(10).toInt(), SMALL_SERVO_MIN_TICK, SMALL_SERVO_MAX_TICK);

    // The edited pattern value, the displayed value, preview, and printing value
    // are all the same number. No endpoint interpolation is used.
    calibSmallTick = target;
    colServoTicks[calibSmallPatternIndex] = target;
    colServoStart = colServoTicks[0];
    colServoEnd   = colServoTicks[COL_PATTERN_COUNT - 1];

    littleServoRaw(target);
    Serial.printf("Pattern %d (%d%d%d) live tick: %d\n", calibSmallPatternIndex,
                  (COL_PATTERNS[calibSmallPatternIndex] >> 0) & 1,
                  (COL_PATTERNS[calibSmallPatternIndex] >> 1) & 1,
                  (COL_PATTERNS[calibSmallPatternIndex] >> 2) & 1,
                  target);
    return;
  }

  if (cmd == "small_save_pat") {
    oledCalibrationSaving();

    colServoTicks[calibSmallPatternIndex] =
        constrain(calibSmallTick, SMALL_SERVO_MIN_TICK, SMALL_SERVO_MAX_TICK);
    colServoStart = colServoTicks[0];
    colServoEnd   = colServoTicks[COL_PATTERN_COUNT - 1];

    // This Save button must really save to flash, not only RAM.
    prefs.begin("servo", false);
    char key[8];
    snprintf(key, sizeof(key), "col%d", calibSmallPatternIndex);
    prefs.putUShort(key, colServoTicks[calibSmallPatternIndex]);
    prefs.putUShort("colStart", colServoStart);
    prefs.putUShort("colEnd", colServoEnd);
    prefs.putBool("calibrated", true);
    prefs.end();

    littleServoRaw(colServoTicks[calibSmallPatternIndex]);
    Serial.printf("Pattern %d SAVED TO FLASH: %d\n",
                  calibSmallPatternIndex,
                  colServoTicks[calibSmallPatternIndex]);

    delay(220);
    oledCalibrationProgress(currentCalibrationStep);
    return;
  }

  if (cmd == "small_save_start") {
    calibSmallPatternIndex = 0;
    calibSmallTick = colPatternTick(0);
    handleCalibrationCommand("small_save_pat");
    return;
  }

  if (cmd == "small_save_end") {
    calibSmallPatternIndex = COL_PATTERN_COUNT - 1;
    calibSmallTick = colPatternTick(COL_PATTERN_COUNT - 1);
    handleCalibrationCommand("small_save_pat");
    return;
  }

  if (cmd.startsWith("preview_pat:")) {
    uint8_t idx = (uint8_t)constrain(cmd.substring(12).toInt(), 0, COL_PATTERN_COUNT - 1);
    uint16_t t = colPatternTick(idx);
    littleServoRaw(t);
    Serial.printf("Pattern %d (%d%d%d) -> tick %d\n", idx,
                  (COL_PATTERNS[idx] >> 0) & 1,
                  (COL_PATTERNS[idx] >> 1) & 1,
                  (COL_PATTERNS[idx] >> 2) & 1, t);
    return;
  }

  if (cmd == "small_test_all") {
    for (uint8_t i = 0; i < COL_PATTERN_COUNT; i++) {
      if (emergencyStop) break;
      uint16_t t = colPatternTick(i);
      littleServoRaw(t);
      Serial.printf("Pattern %d (%d%d%d) -> tick %d\n", i,
                    (COL_PATTERNS[i] >> 0) & 1,
                    (COL_PATTERNS[i] >> 1) & 1,
                    (COL_PATTERNS[i] >> 2) & 1, t);
      safeDelay(700);
    }
    littleServoRaw(colPatternTick(calibSmallPatternIndex));
    return;
  }

  if (cmd.startsWith("big_abs:")) {
    uint16_t target = (uint16_t)constrain(cmd.substring(8).toInt(), 0, 4095);
    bigServoCalibTick = target;
    stServo.WritePosEx(ST_SERVO_ID, bigServoCalibTick, ST_SERVO_SPEED, ST_SERVO_ACC);
    Serial.printf("Big servo tick: %d\n", bigServoCalibTick);
    return;
  }

  if (cmd == "big_set_rest") {
    oledCalibrationSaving();
    stServoRest = bigServoCalibTick;

    // Persist immediately because this is a Save/Set button.
    prefs.begin("servo", false);
    prefs.putUShort("bigRest", stServoRest);
    prefs.putBool("calibrated", true);
    prefs.end();

    Serial.printf("BigServoRest SAVED TO FLASH: %d\n", stServoRest);
    delay(220);
    oledCalibrationProgress(currentCalibrationStep);
    return;
  }

  if (cmd == "big_set_press") {
    oledCalibrationSaving();
    stServoPress = bigServoCalibTick;

    // Persist immediately because this is a Save/Set button.
    prefs.begin("servo", false);
    prefs.putUShort("bigPress", stServoPress);
    prefs.putBool("calibrated", true);
    prefs.end();

    Serial.printf("BigServoPress SAVED TO FLASH: %d\n", stServoPress);
    delay(220);
    oledCalibrationProgress(currentCalibrationStep);
    return;
  }

  if (cmd.startsWith("big_delay:")) {
    long requested = cmd.substring(10).toInt();
    bigServoDelayMs = (uint16_t)constrain(requested, 100L, 2000L);

    // Slider is itself a saved calibration control.
    prefs.begin("servo", false);
    prefs.putUShort("bigDelay", bigServoDelayMs);
    prefs.putBool("calibrated", true);
    prefs.end();

    Serial.printf("Big servo press delay SAVED TO FLASH: %u ms\n", bigServoDelayMs);
    return;
  }

  if (cmd == "big_goto_rest") {
    bigServoCalibTick = stServoRest;
    stServo.WritePosEx(ST_SERVO_ID, bigServoCalibTick, ST_SERVO_SPEED, ST_SERVO_ACC);
    return;
  }

  if (cmd == "big_goto_press") {
    bigServoCalibTick = stServoPress;
    stServo.WritePosEx(ST_SERVO_ID, bigServoCalibTick, ST_SERVO_SPEED, ST_SERVO_ACC);
    return;
  }

  if (cmd == "big_test") {
    bigServoOscillateRaw();
    return;
  }

  if (cmd.startsWith("stepper:")) {
    stepperJog(cmd.substring(8).toInt());
    return;
  }

  if (cmd.startsWith("paper:")) {
    paperStepperJog(cmd.substring(6).toInt());
    return;
  }

  if (cmd == "paper_pull") {
    paperStepperJog(lineHeightSteps);
    return;
  }

  if (cmd == "paper_eject") {
    paperStepperJog(lineHeightSteps * 10);
    return;
  }

  if (cmd == "stepper_start") {
    oledCalibrationSaving();

    // From this point until stepper_end, old saved rail endpoints are ignored
    // so new calibration endpoints can be established freely.
    railCalibrationActive = true;

    minPosition = stepper.currentPosition();
    stepperCalibrated = false;
    Serial.printf("Rail start: %ld\n", minPosition);
    delay(220);
    oledCalibrationProgress(currentCalibrationStep);
    return;
  }

  if (cmd == "stepper_end") {
    oledCalibrationSaving();
    maxPosition = stepper.currentPosition();
    stepperCalibrated = true;
    stepperSaveEEPROM();
    railCalibrationActive = false;
    Serial.printf("Rail end: %ld\n", maxPosition);
    delay(220);
    oledCalibrationProgress(currentCalibrationStep);
    return;
  }

  if (cmd == "rail_endpoint_test") {
    if (!stepperCalibrated || !railSafeRangeValid()) {
      printStatus = "Rail test unavailable: calibrate a wider rail range first";
      
      Serial.println(printStatus);
      return;
    }

    printBusy = true;
    railEndpointTestActive = true;
    digitalWrite(STEPPER_ENABLE_PIN, LOW);
    long endpointStart = minPosition;
    long endpointEnd   = maxPosition;

    printStatus = "Rail test: moving to end endpoint";
    stepperMoveRaw(endpointEnd);

    if (!emergencyStop) {
      printStatus = "Rail test: moving to start endpoint";
      stepperMoveRaw(endpointStart);
    }

    railEndpointTestActive = false;

    if (!emergencyStop) {
      printStatus = "Ready";
      printBusy = false;
      oledIdle();
    }
    return;
  }

  if (cmd.startsWith("col:")) {
    long delta = cmd.substring(4).toInt();
    colSpacingSteps = max(1L, colSpacingSteps + delta);
    if (colSpacingSteps >= charSpacingSteps) charSpacingSteps = charSpacingSteps - 1;
    Serial.printf("Col spacing: %ld steps (%.2fmm)\n", colSpacingSteps, stepsToMm(colSpacingSteps));
    return;
  }

  if (cmd.startsWith("char:")) {
    long delta = cmd.substring(5).toInt();
    charSpacingSteps = max(1L, charSpacingSteps + delta);
    if (charSpacingSteps <= colSpacingSteps) charSpacingSteps = colSpacingSteps + 1;
    Serial.printf("Char spacing: %ld steps (%.2fmm)\n", charSpacingSteps, stepsToMm(charSpacingSteps));
    return;
  }

  if (cmd.startsWith("line:")) {
    long delta = cmd.substring(5).toInt();
    lineHeightSteps = max(1L, lineHeightSteps + delta);
    Serial.printf("Line height: %ld steps\n", lineHeightSteps);
    return;
  }

  if (cmd == "line_test_one") {
    // The paper feed is intentionally one-way. These line-height tests advance
    // the paper forward only and never retract back to the starting position.
    paperStepperJog(lineHeightSteps);
    safeDelay(500);
    return;
  }

  if (cmd == "line_test_five") {
    for (int i = 0; i < 5; i++) {
      if (emergencyStop) break;
      paperStepperJog(lineHeightSteps);
      safeDelay(100);
    }
    safeDelay(500);
    return;
  }

  // Within-cell tests move exactly one calibrated column spacing out and back.
  // Use this for the left-column/right-column distance inside the same braille cell.
  if (cmd == "within_cell_test_one") {
    long start = stepper.currentPosition();
    long testTarget = start + (railPrintDirection() * colSpacingSteps);
    Serial.printf("Within-cell test: %ld steps (%0.2fmm), %ld -> %ld\n",
                  colSpacingSteps, stepsToMm(colSpacingSteps), start, testTarget);
    stepperMoveRaw(testTarget);
    safeDelay(500);
    stepperMoveRaw(start);
    return;
  }

  if (cmd == "within_cell_test") {
    long start = stepper.currentPosition();
    for (int i = 0; i < 10; i++) {
      if (emergencyStop) break;
      stepperMoveRaw(stepper.currentPosition() + (railPrintDirection() * colSpacingSteps));
      safeDelay(100);
    }
    safeDelay(500);
    stepperMoveRaw(start);
    return;
  }

  // Character spacing tests move from one braille cell to the next and back.
  if (cmd == "spacing_test_one") {
    long start = stepper.currentPosition();
    long testTarget = start + (railPrintDirection() * charSpacingSteps);
    Serial.printf("Character spacing test: %ld steps (%0.2fmm), %ld -> %ld\n",
                  charSpacingSteps, stepsToMm(charSpacingSteps), start, testTarget);
    stepperMoveRaw(testTarget);
    safeDelay(500);
    stepperMoveRaw(start);
    return;
  }

  if (cmd == "spacing_test") {
    long start = stepper.currentPosition();
    for (int i = 0; i < 10; i++) {
      if (emergencyStop) break;
      stepperMoveRaw(stepper.currentPosition() + (railPrintDirection() * charSpacingSteps));
      if (i < 9) safeDelay(100);
    }
    safeDelay(500);
    stepperMoveRaw(start);
    return;
  }
}

// ================= BRAILLE =================
uint8_t dotMask(int d) { return 1 << (d - 1); }

uint8_t brailleMap(char c) {
  c = tolower(c);
  switch (c) {
    case 'a': return dotMask(1);
    case 'b': return dotMask(1)|dotMask(2);
    case 'c': return dotMask(1)|dotMask(4);
    case 'd': return dotMask(1)|dotMask(4)|dotMask(5);
    case 'e': return dotMask(1)|dotMask(5);
    case 'f': return dotMask(1)|dotMask(2)|dotMask(4);
    case 'g': return dotMask(1)|dotMask(2)|dotMask(4)|dotMask(5);
    case 'h': return dotMask(1)|dotMask(2)|dotMask(5);
    case 'i': return dotMask(2)|dotMask(4);
    case 'j': return dotMask(2)|dotMask(4)|dotMask(5);
    case 'k': return dotMask(1)|dotMask(3);
    case 'l': return dotMask(1)|dotMask(2)|dotMask(3);
    case 'm': return dotMask(1)|dotMask(3)|dotMask(4);
    case 'n': return dotMask(1)|dotMask(3)|dotMask(4)|dotMask(5);
    case 'o': return dotMask(1)|dotMask(3)|dotMask(5);
    case 'p': return dotMask(1)|dotMask(2)|dotMask(3)|dotMask(4);
    case 'q': return dotMask(1)|dotMask(2)|dotMask(3)|dotMask(4)|dotMask(5);
    case 'r': return dotMask(1)|dotMask(2)|dotMask(3)|dotMask(5);
    case 's': return dotMask(2)|dotMask(3)|dotMask(4);
    case 't': return dotMask(2)|dotMask(3)|dotMask(4)|dotMask(5);
    case 'u': return dotMask(1)|dotMask(3)|dotMask(6);
    case 'v': return dotMask(1)|dotMask(2)|dotMask(3)|dotMask(6);
    case 'w': return dotMask(2)|dotMask(4)|dotMask(5)|dotMask(6);
    case 'x': return dotMask(1)|dotMask(3)|dotMask(4)|dotMask(6);
    case 'y': return dotMask(1)|dotMask(3)|dotMask(4)|dotMask(5)|dotMask(6);
    case 'z': return dotMask(1)|dotMask(3)|dotMask(5)|dotMask(6);
    case ' ': return 0;
    default:  return 0;
  }
}

uint8_t leftColumn(uint8_t p)  { return p & 0b000111; }
uint8_t rightColumn(uint8_t p) { return (p >> 3) & 0b000111; }

// ================= PROCESS MESSAGE =================
void processMessage(const String& text) {
  Serial.printf(
      "PRINT BEGIN: freeHeap=%u minFreeHeap=%u maxAlloc=%u\n",
      (unsigned)ESP.getFreeHeap(),
      (unsigned)ESP.getMinFreeHeap(),
      (unsigned)ESP.getMaxAllocHeap());

  loadSavedCalibrationForPrint();

  if (!stepperCalibrated || !railSafeRangeValid()) {
    printStatus = "Cannot print: valid saved rail endpoints are required";
    oledStatus("ERROR", "CAL RAIL", "");
    printBusy = false;
    return;
  }

  applyFullRailProfile();

  const long effectiveCol  = performativeMode ? colSpacingSteps  * 3 : colSpacingSteps;
  const long effectiveChar = performativeMode ? charSpacingSteps * 3 : charSpacingSteps;

  // Print from the saved stepper_start endpoint toward stepper_end.
  const long printStart = minPosition;
  const long printDir = (maxPosition >= minPosition) ? 1L : -1L;

  const long safeLow  = railSafeLow();
  const long safeHigh = railSafeHigh();
  const long usableRailSteps = labs(maxPosition - minPosition);

  if (usableRailSteps < effectiveCol || effectiveChar <= 0 || effectiveCol <= 0) {
    printStatus = "Cannot print: rail/spacing calibration is invalid";
    oledStatus("ERROR", "CHECK", "CALIBRATION");
    printBusy = false;
    return;
  }

  // IMPORTANT STARTUP CONTRACT:
  // On power-up the machine assumes the carriage is physically at printStart.
  // Do NOT command a rail move here. The first character begins immediately.
  if (stepper.currentPosition() != printStart) {
    Serial.printf(
        "Print start logical position corrected from %ld to saved stepper_start %ld "
        "(NO MOTOR MOVE).\n",
        stepper.currentPosition(), printStart);
    stepper.setCurrentPosition(printStart);
  }

  // Safe maximum line length. The last character may still require its second
  // braille column, so reserve effectiveCol beyond the final character origin.
  int maxCharsPerLine =
      (int)((usableRailSteps - effectiveCol) / effectiveChar) + 1;
  maxCharsPerLine = max(maxCharsPerLine, 1);

  Serial.printf(
      "Print safety — saved endpoints:%ld..%ld printStart:%ld dir:%ld "
      "usable:%ld maxChars:%d savedLineHeight:%ld\n",
      safeLow, safeHigh, printStart, printDir,
      usableRailSteps, maxCharsPerLine, lineHeightSteps);

  struct LineRange {
    int start;
    int end;  // exclusive
  };

  constexpr int MAX_PRINT_LINES = 96;
  LineRange lines[MAX_PRINT_LINES];
  int lineCount = 0;

  auto addLine = [&](int startIndex, int endIndex) -> bool {
    while (startIndex < endIndex && text[startIndex] == ' ') startIndex++;
    while (endIndex > startIndex && text[endIndex - 1] == ' ') endIndex--;

    if (lineCount >= MAX_PRINT_LINES) {
      printStatus = "Too many wrapped lines";
      oledStatus("ERROR", "TOO MANY", "LINES");
      return false;
    }

    lines[lineCount].start = startIndex;
    lines[lineCount].end = endIndex;
    lineCount++;
    return true;
  };

  // ------------------------------------------------------------
  // PRE-WRAP
  // ';' = forced newline.
  // Automatic wrapping occurs at spaces only.
  // Words are never split.
  // ------------------------------------------------------------
  int segmentStart = 0;

  while (segmentStart <= text.length()) {
    int semicolonPos = text.indexOf(';', segmentStart);
    bool forcedBreak = (semicolonPos >= 0);
    int segmentEnd = forcedBreak ? semicolonPos : text.length();

    int cursor = segmentStart;
    while (cursor < segmentEnd && text[cursor] == ' ') cursor++;

    if (cursor >= segmentEnd) {
      // Preserve an explicitly empty forced line.
      if (!addLine(segmentEnd, segmentEnd)) {
        printBusy = false;
        return;
      }
    } else {
      int currentLineStart = -1;
      int currentLineEnd = -1;

      while (cursor < segmentEnd) {
        while (cursor < segmentEnd && text[cursor] == ' ') cursor++;
        if (cursor >= segmentEnd) break;

        int wordStart = cursor;
        while (cursor < segmentEnd && text[cursor] != ' ') cursor++;
        int wordEnd = cursor;
        int wordLength = wordEnd - wordStart;

        if (wordLength > maxCharsPerLine) {
          String badWord = text.substring(wordStart, wordEnd);
          printStatus = "Word too long for rail";
          oledStatus("ERROR", "WORD TOO", "LONG");
          Serial.printf(
              "Cannot print word '%s': %d chars but saved rail safely holds %d.\n",
              badWord.c_str(), wordLength, maxCharsPerLine);
          printBusy = false;
          return;
        }

        if (currentLineStart < 0) {
          currentLineStart = wordStart;
          currentLineEnd = wordEnd;
        } else {
          int proposedLength = wordEnd - currentLineStart;

          if (proposedLength <= maxCharsPerLine) {
            currentLineEnd = wordEnd;
          } else {
            if (!addLine(currentLineStart, currentLineEnd)) {
              printBusy = false;
              return;
            }

            currentLineStart = wordStart;
            currentLineEnd = wordEnd;
          }
        }
      }

      if (currentLineStart >= 0) {
        if (!addLine(currentLineStart, currentLineEnd)) {
          printBusy = false;
          return;
        }
      }
    }

    if (!forcedBreak) break;
    segmentStart = semicolonPos + 1;
  }

  if (lineCount == 0) {
    printStatus = "Ready";
    printBusy = false;
    pendingText.remove(0);
    oledIdle();
    return;
  }

  Serial.printf("Prepared %d safe line(s).\n", lineCount);

  // Central print move helper.
  // printMoveWithServo() rejects anything outside SAVED endpoints before
  // generating a single rail pulse.
  auto movePrintRailBy =
      [&](long distance, uint16_t servoTick, bool moveServo = false) -> bool {
    long current = stepper.currentPosition();
    long delta = printDir * distance;

    // Overflow-safe target calculation for these small machine coordinates.
    long target = current + delta;

    if (target < safeLow || target > safeHigh) {
      Serial.printf(
          "PRINT ABORT: target %ld outside SAVED endpoints %ld..%ld "
          "(current=%ld distance=%ld dir=%ld).\n",
          target, safeLow, safeHigh, current, distance, printDir);
      printStatus = "Print blocked by rail endpoint";
      return false;
    }

    return printMoveWithServo(target, servoTick, moveServo);
  };

  // Progress estimate.
  uint32_t totalWorkUnits = 0;
  int printableCharacterCount = 0;

  for (int lineIndex = lineCount - 1; lineIndex >= 0; lineIndex--) {
    for (int sourceIndex = lines[lineIndex].end - 1;
         sourceIndex >= lines[lineIndex].start;
         sourceIndex--) {
      uint8_t p = brailleMap(text[sourceIndex]);

      printableCharacterCount++;
      totalWorkUnits++;  // column-position action
      if (leftColumn(p)  != 0) totalWorkUnits++;
      if (rightColumn(p) != 0) totalWorkUnits++;
      if (p != 0) totalWorkUnits++;

      if (sourceIndex > lines[lineIndex].start) {
        totalWorkUnits++;  // advance to next character
      }
    }

    if (lineIndex > 0) {
      totalWorkUnits += 2;  // return home + paper feed
    }
  }

  if (totalWorkUnits == 0) totalWorkUnits = 1;

  uint32_t completedWorkUnits = 0;
  int printedCharacters = 0;
  bool printFailed = false;

  oledTimedPrintStart(totalWorkUnits, performativeMode ? 180UL : 700UL);
  littleServoRaw(colPatternTick(0));

  // Invert the line-print order: first prepared line prints first.
  for (int lineIndex = 0;
       lineIndex < lineCount && !emergencyStop && !printFailed;
       lineIndex++) {

    // EVERY line starts from the saved stepper_start endpoint.
    // First printed line: NO rail command at all.
    // Later lines: newline handling has already returned there and verified it.
    if (stepper.currentPosition() != printStart) {
      Serial.printf(
          "PRINT ABORT: line %d did not begin at saved stepper_start. expected=%ld actual=%ld\n",
          lineIndex + 1, printStart, stepper.currentPosition());
      printStatus = "Line did not start at print home";
      printFailed = true;
      break;
    }

    Serial.printf("Starting line %d/%d from SAVED stepper_start %ld\n",
                  lineIndex + 1, lineCount, printStart);

    // Characters are consumed in source order while the rail travels from the
    // saved stepper_start endpoint toward stepper_end.
    for (int sourceIndex = lines[lineIndex].start;
         sourceIndex < lines[lineIndex].end;
         sourceIndex++) {

      if (emergencyStop || printFailed) break;

      char c = text[sourceIndex];
      uint8_t pattern = brailleMap(c);

      printedCharacters++;
      printStatus = "Printing character " + String(printedCharacters) +
                    "/" + String(max(printableCharacterCount, 1));
      Serial.println(printStatus);

      if (pattern == 0) {
        // Blank cell / space.
        if (sourceIndex > lines[lineIndex].start) {
          if (!movePrintRailBy(effectiveChar, colPatternTick(0))) {
            printFailed = true;
            break;
          }

          completedWorkUnits++;
          oledTimedPrintCheckpoint(completedWorkUnits);
        }
        continue;
      }

      uint8_t left  = leftColumn(pattern);
      uint8_t right = rightColumn(pattern);

      // Printing from stepper_start preserves the source left-to-right geometry.
      // Print source LEFT column first, then cross the cell to source RIGHT.
      {
        int8_t idx = (left != 0) ? colMaskToIndex(left) : -1;
        uint16_t tick =
            (idx >= 0) ? colPatternTick((uint8_t)idx) : colPatternTick(0);

        if (!movePrintRailBy(0, tick, left != 0)) {
          printFailed = true;
          break;
        }
      }

      completedWorkUnits++;
      oledTimedPrintCheckpoint(completedWorkUnits);

      if (emergencyStop || printFailed) break;

      if (left != 0) {
        pressColumn(left);

        if (emergencyStop) break;

        completedWorkUnits++;
        oledTimedPrintCheckpoint(completedWorkUnits);
      }

      if (emergencyStop || printFailed) break;

      {
        int8_t idx = (right != 0) ? colMaskToIndex(right) : -1;
        uint16_t tick =
            (idx >= 0) ? colPatternTick((uint8_t)idx) : colPatternTick(0);

        if (!movePrintRailBy(effectiveCol, tick, right != 0)) {
          printFailed = true;
          break;
        }
      }

      completedWorkUnits++;
      oledTimedPrintCheckpoint(completedWorkUnits);

      if (emergencyStop || printFailed) break;

      if (right != 0) {
        pressColumn(right);

        if (emergencyStop) break;

        completedWorkUnits++;
        oledTimedPrintCheckpoint(completedWorkUnits);
      }

      if (emergencyStop || printFailed) break;

      // No pointless trailing move after the last character on this line.
      if (sourceIndex < lines[lineIndex].end - 1) {
        long remainingCellTravel = effectiveChar - effectiveCol;

        if (remainingCellTravel < 0) {
          printStatus = "Invalid character/column spacing";
          Serial.println("PRINT ABORT: effectiveChar is smaller than effectiveCol.");
          printFailed = true;
          break;
        }

        if (!movePrintRailBy(remainingCellTravel, colPatternTick(0))) {
          printFailed = true;
          break;
        }

        completedWorkUnits++;
        oledTimedPrintCheckpoint(completedWorkUnits);
      }
    }

    if (emergencyStop || printFailed) break;

    // ----------------------------------------------------------
    // NEW LINE
    // Finish line -> return to saved stepper_start -> verify home
    // -> feed exactly ONE SAVED line height -> continue.
    // ----------------------------------------------------------
    if (lineIndex < lineCount - 1) {
      printStatus = "Returning to print start for new line";

      if (!printMoveWithServo(printStart, colPatternTick(0))) {
        printFailed = true;
        break;
      }

      if (stepper.currentPosition() != printStart) {
        Serial.printf(
            "PRINT ABORT: newline return failed. expected=%ld actual=%ld\n",
            printStart, stepper.currentPosition());
        printStatus = "Rail did not return to print start";
        printFailed = true;
        break;
      }

      completedWorkUnits++;
      oledTimedPrintCheckpoint(completedWorkUnits);

      if (emergencyStop) break;

      printStatus = "Feeding new line";

      const long nextPaperTarget =
          paperStepper.currentPosition() + lineHeightSteps;

      paperStepperMoveTo(nextPaperTarget, true);

      if (emergencyStop) break;

      if (paperStepper.currentPosition() != nextPaperTarget) {
        Serial.printf(
            "PRINT ABORT: paper line feed failed. expected=%ld actual=%ld\n",
            nextPaperTarget, paperStepper.currentPosition());
        printStatus = "Paper line feed failed";
        printFailed = true;
        break;
      }

      completedWorkUnits++;
      oledTimedPrintCheckpoint(completedWorkUnits);

      safeDelay(40);
    }
  }

  oledTimedPrintStop();

  // Always put the embossing servos back to rest when a job leaves the loop.
  littleServoRaw(colPatternTick(0));
  stServo.WritePosEx(ST_SERVO_ID, stServoRest, ST_SERVO_SPEED, ST_SERVO_ACC);

  if (emergencyStop) {
    printStatus = "EMERGENCY STOP: press Resume before sending again";
    oledStatus("STOP", "EMERGENCY", "");
    return;
  }

  if (printFailed) {
    // Safety failure: do NOT pretend the job succeeded and do NOT move farther
    // unless the saved start is itself safely reachable.
    if (railTargetOK(printStart) &&
        stepper.currentPosition() != printStart) {
      printMoveWithServo(printStart, colPatternTick(0));
    }

    printBusy = false;
    pendingText.remove(0);
    oledStatus("ERROR", "PRINT", "ABORTED");
    Serial.printf("Print aborted safely. Rail now at %ld; saved range %ld..%ld\n",
                  stepper.currentPosition(), safeLow, safeHigh);
    return;
  }

  // Successful job: return safely to the saved stepper_start endpoint.
  printStatus = "Returning rail";
  oledReturning();

  if (stepper.currentPosition() != printStart) {
    if (!printMoveWithServo(printStart, colPatternTick(0))) {
      printBusy = false;
      pendingText.remove(0);
      printStatus = "Finished, but rail return failed";
      oledStatus("ERROR", "RETURN", "FAILED");
      return;
    }
  }

  if (stepper.currentPosition() != printStart) {
    printBusy = false;
    pendingText.remove(0);
    printStatus = "Finished, rail not at print start";
    oledStatus("ERROR", "RAIL HOME", "FAILED");
    return;
  }

  oledPrintProgress(1000, 1000);
  safeDelay(300);

  printStatus = "Ready";
  printBusy = false;

  Serial.printf(
      "PRINT END: freeHeap=%u minFreeHeap=%u maxAlloc=%u\n",
      (unsigned)ESP.getFreeHeap(),
      (unsigned)ESP.getMinFreeHeap(),
      (unsigned)ESP.getMaxAllocHeap());

  // Keep the reserved capacity for the next print; remove content only.
  pendingText.remove(0);
  oledIdle();

  Serial.printf(
      "Print complete. Rail safely at stepper_start %ld inside endpoints %ld..%ld\n",
      printStart, safeLow, safeHigh);

}

// ================= WEB SERVER HTML =================
const char INDEX_HTML[] PROGMEM = R"HTMLEOF(
<!DOCTYPE html>
<html>
<head>
  <meta charset="UTF-8">
  <meta name="viewport" content="width=device-width, initial-scale=1.0">
  <title>BrailleGo!</title>
  <style>
    * { box-sizing: border-box; margin: 0; padding: 0; }
    body {
      font-family: -apple-system, BlinkMacSystemFont, 'Segoe UI', sans-serif;
      background: #0f0f0f; color: #fff;
      min-height: 100vh; display: flex; flex-direction: column;
      align-items: center; padding: 12px;
    }
    h1 { font-size: 2rem; font-weight: 700; margin: 24px 0 4px; }
    .tagline { color: #888; font-size: 0.9rem; margin-bottom: 32px; }
    .card {
      background: #1a1a1a; border: 1px solid #2a2a2a;
      border-radius: 16px; padding: 12px;
      width: 100%; max-width: 460px; margin-bottom: 9px;
    }
    .card-title { font-size: 0.7rem; color: #555; text-transform: uppercase; letter-spacing: 1px; margin-bottom: 14px; }
    textarea {
      width: 100%; background: #111; border: 1px solid #333;
      border-radius: 10px; color: #fff; font-size: 1rem;
      padding: 14px; resize: vertical; min-height: 90px;
      outline: none; font-family: inherit;
    }
    textarea:focus { border-color: #555; }
    textarea::placeholder { color: #444; }
    .btn {
      width: 100%; padding: 13px; border-radius: 10px; border: none;
      font-size: 0.95rem; font-weight: 600; cursor: pointer;
      margin-top: 10px; transition: opacity 0.15s;
    }
    .btn:active { opacity: 0.6; }
    .btn-primary   { background: #fff; color: #000; }
    .btn-secondary { background: #222; border: 1px solid #333; color: #aaa; }
    .btn-danger    { background: #3a1010; border: 1px solid #5a2020; color: #f88; }
    .btn-success   { background: #103a10; border: 1px solid #205a20; color: #8f8; }
    .btn-blue      { background: #101a3a; border: 1px solid #203a6a; color: #88aaff; }
    .btn-estop     { background: #ff0000; color: #fff; border: 2px solid #ff4444; font-size: 1.05rem; }
    .btn-row { display: flex; gap: 8px; margin-top: 10px; }
    .jog-row { display: flex; gap: 8px; margin-top: 10px; }
    .jog-row .btn { margin-top: 0; flex: 1; }
    .btn-row .btn { margin-top: 0; flex: 1; padding: 11px 6px; font-size: 0.85rem; }
    .status { margin-top: 12px; padding: 10px 14px; border-radius: 8px; font-size: 0.85rem; text-align: center; display: none; }
    .status.show { display: block; }
    .ok   { background: #1a2e1a; color: #4caf50; border: 1px solid #2a4a2a; }
    .err  { background: #2e1a1a; color: #f44336; border: 1px solid #4a2a2a; }
    .info { background: #1a1a2e; color: #64b5f6; border: 1px solid #2a2a4a; }
    .warn { background: #2e2a1a; color: #ffb74d; border: 1px solid #4a3a2a; }
    .divider { border: none; border-top: 1px solid #222; margin: 18px 0; }
    .step-indicator { display: flex; gap: 8px; margin-bottom: 9px; }
    .step { flex: 1; height: 4px; border-radius: 2px; background: #333; }
    .step.active { background: #fff; }
    .step.done   { background: #4caf50; }
    .step-title  { font-weight: 600; margin-bottom: 10px; font-size: 0.95rem; }
    .hint { color: #777; font-size: 0.82rem; margin-bottom: 14px; line-height: 1.6; }
    .val-display {
      background: #111; border: 1px solid #333; border-radius: 8px;
      padding: 13px; font-size: 1.3rem; font-weight: 700;
      text-align: center; margin: 10px 0; color: #fff; letter-spacing: 2px;
    }
    .section-label { font-size: 0.72rem; color: #555; text-transform: uppercase; letter-spacing: 1px; margin: 14px 0 6px; }
    #calibSection input[type="range"] { display: block; width: 100%; margin: 10px 0; }
    .endpoint-tabs { display: flex; gap: 8px; margin-bottom: 14px; }
    .tab {
      flex: 1; padding: 13px; border-radius: 8px; border: 1px solid #333;
      background: #111; color: #666; font-size: 0.85rem; font-weight: 600;
      cursor: pointer; text-align: center; transition: all 0.15s;
    }
    .tab.active { background: #1a1a3a; border-color: #4466cc; color: #88aaff; }
    .tick-sub { font-size: 0.7rem; color: #555; margin-top: 2px; }
    .pat-grid { display: grid; grid-template-columns: repeat(7,1fr); gap: 7px; margin: 10px 0; }
    .pat-cell {
      background: #111; border: 1px solid #2a2a2a; border-radius: 6px;
      padding: 6px 2px; text-align: center; cursor: pointer; transition: background 0.15s;
    }
    .pat-cell:hover { background: #222; }
    .pat-cell.active { background: #1a1a3a; border-color: #4466cc; }
    .pat-cell .dots { font-size: 0.8rem; font-weight: 700; color: #fff; display: block; }
    .pat-cell .tick { font-size: 0.65rem; color: #555; display: block; margin-top: 2px; }
    .toggle-row { display: flex; align-items: center; gap: 8px; margin-top: 14px; }
    .toggle-label { font-size: 0.9rem; color: #aaa; flex: 1; }
    .ios-toggle { position: relative; width: 51px; height: 31px; flex-shrink: 0; }
    .ios-toggle input { opacity: 0; width: 0; height: 0; }
    .ios-slider { position: absolute; inset: 0; background: #3a3a3a; border-radius: 31px; cursor: pointer; transition: background 0.2s; }
    .ios-slider:before { content: ''; position: absolute; width: 27px; height: 27px; left: 2px; top: 2px; background: #fff; border-radius: 50%; transition: transform 0.2s; box-shadow: 0 2px 4px rgba(0,0,0,0.4); }
    .ios-toggle input:checked + .ios-slider { background: #34c759; }
    .ios-toggle input:checked + .ios-slider:before { transform: translateX(20px); }
  
    /* Balanced vertical layout: shorter than original, but not cramped */
    body { padding-top: 14px !important; padding-bottom: 14px !important; }
    .container { max-width: 760px; }
    .card { padding: 15px !important; margin-bottom: 12px !important; }
    h1 { margin: 7px 0 13px !important; line-height: 1.12; }
    h2, h3 { margin: 7px 0 10px !important; line-height: 1.12; }
    .section-label { margin: 8px 0 5px !important; }
    .btn-row { gap: 7px !important; margin: 6px 0 !important; }
    button, .btn { padding-top: 10px !important; padding-bottom: 10px !important; }
    textarea { min-height: 90px !important; height: 90px !important; }

  </style>
</head>
<body>
  <h1>BrailleGo!</h1>
  <p class="tagline">Language at your fingertips</p>

  <div class="card" id="sendCard">
    <div class="card-title">Send Message</div>
    <textarea id="msg" placeholder="Type your message here..."></textarea>
    <button class="btn btn-primary" id="sendBtn" onclick="sendText()">Print</button>
    <div class="toggle-row">
      <label class="toggle-label" for="perfToggle">Performative mode (no big servo, wider spacing)</label>
      <label class="ios-toggle">
        <input type="checkbox" id="perfToggle" onchange="togglePerformative(this.checked)">
        <span class="ios-slider"></span>
      </label>
    </div>
    <hr class="divider">
    <div class="btn-row">
      <button class="btn btn-secondary" onclick="pullPaper()">Pull Paper</button>
      <button class="btn btn-secondary" onclick="ejectPaper()">Eject Paper</button>
    </div>
    <button class="btn btn-estop" onclick="eStop()">&#9940; EMERGENCY STOP</button>
    <button class="btn btn-secondary" id="resumeBtn" style="display:none" onclick="eStopReset()">Resume</button>
    <hr class="divider">
    <button class="btn btn-secondary" onclick="showCalib()">Calibration</button>
  </div>

  <div class="card" id="calibCard" style="display:none">
    <div class="card-title">Calibration Wizard</div>
    <div class="step-indicator">
      <div class="step" id="s1"></div>
      <div class="step" id="s2"></div>
      <div class="step" id="s3"></div>
      <div class="step" id="s4"></div>
      <div class="step" id="s5"></div>
      <div class="step" id="s6"></div>
      <div class="step" id="s7"></div>
    </div>
    <div id="calibSection"></div>
    <hr class="divider">
    <button class="btn btn-secondary" id="calibBackBtn" onclick="prevStep()">Back</button>
    <button class="btn btn-secondary" style="margin-top:8px" onclick="hideCalib()">Exit Calibration</button>
  </div>

  <script>
    var calibStep = 0;
    var stepperPos = 0;

    var S = {
      colTicks:     [500, 436, 372, 308, 243, 179, 115],
      editingPat:   0,
      bigRest:      1600,
      bigPress:     725,
      bigTick:      1600,
      bigDelay:     933,
      colSteps:     625,
      charSteps:    1550,
      lineSteps:    1000
    };

    var COL_PATTERNS = ['111','011','101','110','001','010','100'];

    function applyState(data) {
      if (Array.isArray(data.colTicks) && data.colTicks.length === 7) {
        S.colTicks = data.colTicks.slice(0, 7);
      } else {
        S.colTicks[0] = data.colStart;
        S.colTicks[6] = data.colEnd;
      }
      S.editingPat = typeof data.smallPatternIndex === 'number' ? data.smallPatternIndex : 0;
      S.bigRest = data.bigRest;
      S.bigPress = data.bigPress;
      S.bigDelay = (typeof data.bigDelay === 'number') ? data.bigDelay : 933;
      S.bigTick = S.bigRest;
      S.colSteps = data.colSteps;
      S.charSteps = data.charSteps;
      S.lineSteps = data.lineSteps;
      if (typeof data.performative === 'boolean') {
        var perf = document.getElementById('perfToggle');
        if (perf) perf.checked = data.performative;
      }
    }

    function loadState(done) {
      var xhr = new XMLHttpRequest();
      xhr.open('GET', '/state', true);
      xhr.onload = function() {
        if (xhr.status === 200) {
          try { applyState(JSON.parse(xhr.responseText)); } catch(e) {}
        }
        if (done) done();
      };
      xhr.onerror = function() { if (done) done(); };
      xhr.send();
    }

    function patternTick(idx) {
      return S.colTicks[Math.max(0, Math.min(6, idx))];
    }

    function currentTick() { return patternTick(S.editingPat); }

    function smallNudge(delta) {
      var next = Math.max(0, Math.min(600, currentTick() + delta));
      S.colTicks[S.editingPat] = next;
      updateTickDisplay();
      calibCmd('small_abs:' + next);
    }

    function updateTickDisplay() {
      var el = document.getElementById('tickDisplay');
      if (el) el.textContent = currentTick();
      refreshPatternGrid();
    }

    function selectPattern(idx) {
      S.editingPat = Math.max(0, Math.min(6, idx));
      updateTickDisplay();
      calibCmd('edit_pat:' + S.editingPat);
      refreshPatternGrid();
}

    function saveCurrentPattern() {
      calibCmd('small_save_pat');
      setCalibStatus('Pattern saved to flash', 'ok');
      refreshPatternGrid();
    }

    function buildPatternGrid(editMode) {
      var html = '<div class="pat-grid">';
      for (var i = 0; i < COL_PATTERNS.length; i++) {
        var active = editMode && i === S.editingPat ? ' active' : '';
        var action = editMode ? 'selectPattern(' + i + ')' : 'previewPattern(' + i + ')';
        html += '<div class="pat-cell' + active + '" onclick="' + action + '">';
        html += '<span class="dots">' + COL_PATTERNS[i] + '</span>';
        html += '<span class="tick" id="ptick' + i + '">' + patternTick(i) + '</span>';
        html += '</div>';
      }
      html += '</div>';
      return html;
    }

    function refreshPatternGrid() {
      for (var i = 0; i < COL_PATTERNS.length; i++) {
        var el = document.getElementById('ptick' + i);
        if (el) el.textContent = patternTick(i);
      }
      var cells = document.querySelectorAll('.pat-cell');
      for (var j = 0; j < cells.length; j++) {
        if (cells[j].className.indexOf('active') !== -1) cells[j].className = cells[j].className.replace(' active', '');
        if (j === S.editingPat && document.getElementById('tickDisplay')) cells[j].className += ' active';
      }
    }

    function previewPattern(idx) {
      calibCmd('preview_pat:' + idx);
}

    function testAllPatterns() {
calibCmd('small_test_all');
}

    var steps = [
      {
        title: "Step 1 of 7 — Small Servo: Individual Pattern Positions",
        hint: "Select each braille column pattern, nudge it until that exact pattern lines up, then save it. These seven values are used directly during printing; no endpoints or inner positions are calculated.",
        body: function() {
          return '<div class="section-label">Select pattern to calibrate</div>' +
            buildPatternGrid(true) +
            '<div class="val-display" id="tickDisplay">' + currentTick() + '</div>' +
            '<div class="btn-row">' +
            '<button class="btn btn-danger" onclick="smallNudge(-10)">-10</button>' +
            '<button class="btn btn-danger" onclick="smallNudge(-1)">-1</button>' +
            '<button class="btn btn-success" onclick="smallNudge(1)">+1</button>' +
            '<button class="btn btn-success" onclick="smallNudge(10)">+10</button>' +
            '</div>' +
            '<button class="btn btn-blue" style="margin-top:10px" onclick="saveCurrentPattern()">Save This Pattern</button>' +
            '<button class="btn btn-secondary" style="margin-top:8px" onclick="testAllPatterns()">Sweep All 7</button>' +
            '<button class="btn btn-primary" style="margin-top:8px" onclick="nextStep()">Next</button>';
        }
      },
      {
        title: "Step 2 of 7 — Big Servo: Rest Position",
        hint: "Set the REST position — where the rack sits when not pressing. The pin must be fully clear of the paper.",
        body: function() {
          return '<div class="val-display" id="bigVal">' + S.bigRest + '</div>' +
            '<div class="btn-row">' +
            '<button class="btn btn-danger" onclick="bigNudge(-100)">-100</button>' +
            '<button class="btn btn-danger" onclick="bigNudge(-10)">-10</button>' +
            '<button class="btn btn-success" onclick="bigNudge(10)">+10</button>' +
            '<button class="btn btn-success" onclick="bigNudge(100)">+100</button>' +
            '</div>' +
            '<button class="btn btn-blue" style="margin-top:10px" onclick="saveRestPos()">Set as Rest</button>' +
            '<div class="section-label">Press dwell delay</div>' +
            '<div class="val-display" id="bigDelayVal">' + S.bigDelay + ' ms</div>' +
            '<input type="range" min="100" max="2000" step="10" value="' + S.bigDelay + '" oninput="setBigDelay(this.value)">' +
            '<button class="btn btn-primary" style="margin-top:8px" onclick="nextStep()">Next</button>';
        }
      },
      {
        title: "Step 3 of 7 — Big Servo: Press Position",
        hint: "Move to the PRESS position — rack pushes pin into paper. Test the full oscillation to confirm a clean press and return.",
        body: function() {
          return '<div class="val-display" id="bigVal">' + S.bigPress + '</div>' +
            '<div class="btn-row">' +
            '<button class="btn btn-danger" onclick="bigNudge(-100)">-100</button>' +
            '<button class="btn btn-danger" onclick="bigNudge(-10)">-10</button>' +
            '<button class="btn btn-success" onclick="bigNudge(10)">+10</button>' +
            '<button class="btn btn-success" onclick="bigNudge(100)">+100</button>' +
            '</div>' +
            '<button class="btn btn-blue" style="margin-top:10px" onclick="savePressPos()">Set as Press</button>' +
            '<div class="section-label">Press dwell delay</div>' +
            '<div class="val-display" id="bigDelayVal">' + S.bigDelay + ' ms</div>' +
            '<input type="range" min="100" max="2000" step="10" value="' + S.bigDelay + '" oninput="setBigDelay(this.value)">' +
            '<button class="btn btn-secondary" style="margin-top:8px" onclick="calibCmd(\'big_test\')">Test Oscillation</button>' +
            '<button class="btn btn-primary" style="margin-top:8px" onclick="nextStep()">Next</button>';
        }
      },
      {
        title: "Step 4 of 7 — Rail: Start and End",
        hint: "Jog carriage to the leftmost endpoint, Set Start. Jog to the rightmost endpoint, Set End.",
        body: function() {
          return '<div class="val-display" id="posDisplay">0 steps | 0.0 mm</div>' +
            '<div class="jog-row">' +
            '<button class="btn btn-danger" onclick="jog(-1)">-1</button>' +
            '<button class="btn btn-danger" onclick="jog(-10)">-10</button>' +
            '<button class="btn btn-danger" onclick="jog(-100)">-100</button>' +
            '<button class="btn btn-danger" onclick="jog(-500)">-500</button>' +
            '</div>' +
            '<div style="height:14px"></div>' +
            '<div class="jog-row">' +
            '<button class="btn btn-success" onclick="jog(1)">+1</button>' +
            '<button class="btn btn-success" onclick="jog(10)">+10</button>' +
            '<button class="btn btn-success" onclick="jog(100)">+100</button>' +
            '<button class="btn btn-success" onclick="jog(500)">+500</button>' +
            '</div>' +
            '<div style="height:14px"></div>' +
            '<div class="btn-row">' +
            '<button class="btn btn-danger" onclick="setRailStart()">Set Start</button>' +
            '<button class="btn btn-success" onclick="setRailEnd()">Set End</button>' +
            '</div>' +
                  '<button class="btn btn-secondary" style="margin-top:10px" onclick="railEndpointTest()">Test Rail: End-to-End Sweep</button>' +
            '<button class="btn btn-primary" style="margin-top:12px" onclick="nextStep()">Next</button>';
        }
      },
      {
        title: "Step 5 of 7 — Stepper Spacing",
        hint: "Column spacing is the movement inside one braille cell. Character spacing is the movement from one cell to the next. The X1 and X10 tests now exist for both, so you can test within-cell movement separately from character advance.",
        body: function() {
          return '<div class="section-label">Column Spacing (within cell)</div>' +
            '<div class="val-display" id="colVal">' + S.colSteps + ' steps | ' + (S.colSteps/250).toFixed(2) + ' mm</div>' +
            '<div class="btn-row">' +
            '<button class="btn btn-danger" onclick="colNudge(-50)">-50</button>' +
            '<button class="btn btn-danger" onclick="colNudge(-10)">-10</button>' +
            '<button class="btn btn-danger" onclick="colNudge(-1)">-1</button>' +
            '<button class="btn btn-success" onclick="colNudge(1)">+1</button>' +
            '<button class="btn btn-success" onclick="colNudge(10)">+10</button>' +
            '<button class="btn btn-success" onclick="colNudge(50)">+50</button>' +
            '</div>' +
            '<button class="btn btn-secondary" style="margin-top:8px" onclick="withinCellTestOne()">Within-cell Test X1</button>' +
            '<div class="section-label">Character Spacing (cell to cell)</div>' +
            '<div class="val-display" id="charVal">' + S.charSteps + ' steps | ' + (S.charSteps/250).toFixed(2) + ' mm</div>' +
            '<div class="btn-row">' +
            '<button class="btn btn-danger" onclick="charNudge(-50)">-50</button>' +
            '<button class="btn btn-danger" onclick="charNudge(-10)">-10</button>' +
            '<button class="btn btn-danger" onclick="charNudge(-1)">-1</button>' +
            '<button class="btn btn-success" onclick="charNudge(1)">+1</button>' +
            '<button class="btn btn-success" onclick="charNudge(10)">+10</button>' +
            '<button class="btn btn-success" onclick="charNudge(50)">+50</button>' +
            '</div>' +
            '<button class="btn btn-secondary" style="margin-top:8px" onclick="spacingTestOne()">Character Test X1</button>' +
            '<button class="btn btn-secondary" style="margin-top:8px" onclick="spacingTest()">Character Test X10</button>' +
            '<div class="section-label">Jog carriage (make room for tests)</div>' +
            '<div class="jog-row">' +
            '<button class="btn btn-danger" onclick="jog(-1)">-1</button>' +
            '<button class="btn btn-danger" onclick="jog(-10)">-10</button>' +
            '<button class="btn btn-danger" onclick="jog(-100)">-100</button>' +
            '<button class="btn btn-danger" onclick="jog(-500)">-500</button>' +
            '</div>' +
            '<div style="height:14px"></div>' +
            '<div class="jog-row">' +
            '<button class="btn btn-success" onclick="jog(1)">+1</button>' +
            '<button class="btn btn-success" onclick="jog(10)">+10</button>' +
            '<button class="btn btn-success" onclick="jog(100)">+100</button>' +
            '<button class="btn btn-success" onclick="jog(500)">+500</button>' +
            '</div>' +
            '<button class="btn btn-primary" style="margin-top:12px" onclick="nextStep()">Next</button>';
        }
      },
      {
        title: "Step 6 of 7 — Line Height",
        hint: "Set the vertical paper movement between braille lines. Use X1 for one line advance and X5 to check repeated spacing; each test advances the paper forward only without retracting.",
        body: function() {
          return '<div class="section-label">Line Height</div>' +
            '<div class="val-display" id="lineVal">' + S.lineSteps + ' steps</div>' +
            '<div class="btn-row">' +
            '<button class="btn btn-danger" onclick="lineNudge(-100)">-100</button>' +
            '<button class="btn btn-danger" onclick="lineNudge(-10)">-10</button>' +
            '<button class="btn btn-danger" onclick="lineNudge(-1)">-1</button>' +
            '<button class="btn btn-success" onclick="lineNudge(1)">+1</button>' +
            '<button class="btn btn-success" onclick="lineNudge(10)">+10</button>' +
            '<button class="btn btn-success" onclick="lineNudge(100)">+100</button>' +
            '</div>' +
            '<button class="btn btn-secondary" style="margin-top:8px" onclick="lineTestOne()">Line-height Test X1</button>' +
            '<button class="btn btn-secondary" style="margin-top:8px" onclick="lineTestFive()">Line-height Test X5</button>' +
            '<div class="section-label">Jog roll</div>' +
            '<div class="btn-row">' +
            '<button class="btn btn-danger" onclick="rollJog(-500)">-500</button>' +
            '<button class="btn btn-danger" onclick="rollJog(-100)">-100</button>' +
            '<button class="btn btn-success" onclick="rollJog(100)">+100</button>' +
            '<button class="btn btn-success" onclick="rollJog(500)">+500</button>' +
            '</div>' +
            '<button class="btn btn-primary" style="margin-top:12px" onclick="nextStep()">Next</button>';
        }
      },
      {
        title: "Step 7 of 7 — Final Test and Save",
        hint: "Run a final check on each component then save everything to flash.",
        body: function() {
          return '<button class="btn btn-secondary" onclick="testAllPatterns()">Test Small Servo (all 7 patterns)</button>' +
            '<button class="btn btn-secondary" style="margin-top:8px" onclick="calibCmd(\'big_test\')">Test Big Servo (full oscillation)</button>' +
            '<button class="btn btn-secondary" style="margin-top:8px" onclick="withinCellTestOne()">Test Within-cell X1</button>' +
            '<button class="btn btn-secondary" style="margin-top:8px" onclick="spacingTestOne()">Test Character X1</button>' +
            '<button class="btn btn-secondary" style="margin-top:8px" onclick="lineTestOne()">Test Line Height X1</button>' +
            '<button class="btn btn-secondary" style="margin-top:8px" onclick="railEndpointTest()">Test Rail End-to-End Sweep</button>' +
            '<button class="btn btn-primary" style="margin-top:14px" onclick="saveCalib()">Save All and Finish</button>';
        }
      }
    ];

    function updateStepIndicator() {
      for (var i = 0; i < steps.length; i++) {
        var el = document.getElementById('s' + (i + 1));
        if (el) el.className = 'step' + (i < calibStep ? ' done' : i === calibStep ? ' active' : '');
      }
    }

    function renderStep() {
      var s = steps[calibStep];
      document.getElementById('calibSection').innerHTML =
        '<div class="step-title">' + s.title + '</div>' +
        '<p class="hint">' + s.hint + '</p>' +
        s.body();
      updateStepIndicator();

      var backBtn = document.getElementById('calibBackBtn');
      if (backBtn) {
        backBtn.disabled = (calibStep === 0);
        backBtn.style.opacity = (calibStep === 0) ? '0.4' : '1';
      }

      calibCmd('calib_step:' + (calibStep + 1));
    }

    function showCalib() {
      document.getElementById('sendCard').style.display = 'none';
      document.getElementById('calibCard').style.display = 'block';
      calibStep = 0;
      stepperPos = 0;
      S.editingPat = 0;
      loadState(function() {
        S.editingPat = 0;
        S.bigTick = S.bigRest;
        renderStep();
        calibCmd('edit_pat:0');
      });
    }

    function hideCalib() {
      calibCmd('exit_calib');
      document.getElementById('sendCard').style.display = 'block';
      document.getElementById('calibCard').style.display = 'none';
    }

    function nextStep() {
      if (calibStep >= steps.length - 1) return;

      calibStep++;

      if (calibStep === 1) {
        S.bigTick = S.bigRest;
        calibCmd('big_goto_rest');
      } else if (calibStep === 2) {
        S.bigTick = S.bigPress;
        calibCmd('big_goto_press');
      }

      renderStep();
    }

    function prevStep() {
      // Back means ONE calibration stage only. It never exits calibration.
      if (calibStep <= 0) {
        calibStep = 0;
        renderStep();
        return;
      }

      calibStep--;

      if (calibStep === 1) {
        S.bigTick = S.bigRest;
        calibCmd('big_goto_rest');
      } else if (calibStep === 2) {
        S.bigTick = S.bigPress;
        calibCmd('big_goto_press');
      }

      renderStep();
    }

    function bigNudge(delta) {
      S.bigTick = Math.max(0, Math.min(4095, S.bigTick + delta));
      var el = document.getElementById('bigVal');
      if (el) el.textContent = S.bigTick;
      calibCmd('big_abs:' + S.bigTick);
    }

    function setBigDelay(value) {
      S.bigDelay = Math.max(100, Math.min(2000, parseInt(value, 10) || 933));
      var el = document.getElementById('bigDelayVal');
      if (el) el.textContent = S.bigDelay + ' ms';
      calibCmd('big_delay:' + S.bigDelay);
    }

    function saveRestPos() {
      S.bigRest = S.bigTick;
      calibCmd('big_set_rest');
      setCalibStatus('Rest position saved to flash', 'ok');
    }

    function savePressPos() {
      S.bigPress = S.bigTick;
      calibCmd('big_set_press');
      setCalibStatus('Press position saved to flash', 'ok');
    }

    function jog(s) {
      calibCmd('stepper:' + s);
      stepperPos += s;
      var el = document.getElementById('posDisplay');
      if (el) el.textContent = stepperPos + ' steps | ' + (stepperPos / 250).toFixed(1) + ' mm';
    }

    function setRailStart() {
      calibCmd('stepper_start');
      var el = document.getElementById('railStatus');
      if (el) { el.textContent = 'Start set at ' + stepperPos + ' steps'; el.className = 'status show ok'; }
    }

    function setRailEnd() {
      calibCmd('stepper_end');
      var el = document.getElementById('railStatus');
      if (el) { el.textContent = 'End set — rail saved!'; el.className = 'status show ok'; }
    }

    function colNudge(delta) {
      S.colSteps = Math.max(1, S.colSteps + delta);
      if (S.colSteps >= S.charSteps) S.colSteps = S.charSteps - 1;
      var el = document.getElementById('colVal');
      if (el) el.textContent = S.colSteps + ' steps | ' + (S.colSteps / 250).toFixed(2) + ' mm';
      calibCmd('col:' + delta);
    }

    function charNudge(delta) {
      S.charSteps = Math.max(1, S.charSteps + delta);
      if (S.charSteps <= S.colSteps) S.charSteps = S.colSteps + 1;
      var el = document.getElementById('charVal');
      if (el) el.textContent = S.charSteps + ' steps | ' + (S.charSteps / 250).toFixed(2) + ' mm';
      calibCmd('char:' + delta);
    }

    function withinCellTestOne() {
calibCmd('within_cell_test_one');
    }

    function spacingTestOne() {
calibCmd('spacing_test_one');
    }

    function spacingTest() {
calibCmd('spacing_test');
    }

    function lineNudge(delta) {
      S.lineSteps = Math.max(1, S.lineSteps + delta);
      var el = document.getElementById('lineVal');
      if (el) el.textContent = S.lineSteps + ' steps';
      calibCmd('line:' + delta);
    }

    function lineTestOne() {
calibCmd('line_test_one');
    }

    function lineTestFive() {
calibCmd('line_test_five');
    }

    function rollJog(steps) {
  calibCmd('paper:' + steps);
    }

    function railEndpointTest() {
calibCmd('rail_endpoint_test');
    }

    function saveCalib() {
calibCmd('save');
      setTimeout(function() { setCalibStatus('All settings saved!', 'ok'); }, 500);
      setTimeout(hideCalib, 2500);
    }

    function calibCmd(cmd) {
      var xhr = new XMLHttpRequest();
      xhr.open('POST', '/calibcmd', true);
      xhr.setRequestHeader('Content-Type', 'application/json');
      xhr.onload = function() {
        if (xhr.status !== 200) setCalibStatus('Command failed', 'err');
      };
      xhr.onerror = function() { setCalibStatus('Connection error', 'err'); };
      xhr.send(JSON.stringify({ cmd: cmd }));
    }

    function setCalibStatus(msg, type) {
      // Calibration status text intentionally disabled.
    }

    function togglePerformative(val) {
      var xhr = new XMLHttpRequest();
      xhr.open('POST', '/setmode', true);
      xhr.setRequestHeader('Content-Type', 'application/json');
      xhr.send(JSON.stringify({ performative: val }));
    }

    function pullPaper() {
      calibCmd('paper_pull');
    }

    function ejectPaper() {
      calibCmd('paper_eject');
    }

    function eStop() {
      var xhr = new XMLHttpRequest();
      xhr.open('POST', '/estop', true);
      xhr.send();
      document.getElementById('resumeBtn').style.display = 'block';
    }

    function eStopReset() {
      var xhr = new XMLHttpRequest();
      xhr.open('POST', '/estop_reset', true);
      xhr.send();
      document.getElementById('resumeBtn').style.display = 'none';
    }

    var printPollTimer = null;

    function applyPrintState(data) {
      var box = document.getElementById('msg');
      var button = document.getElementById('sendBtn');
      var busy = !!data.busy;

      button.disabled = busy;
      button.style.opacity = busy ? '0.45' : '1';
      button.style.cursor = busy ? 'not-allowed' : 'pointer';
      box.readOnly = busy;
    }

    function pollPrintStatus() {
      var xhr = new XMLHttpRequest();
      xhr.open('GET', '/printstatus', true);
      xhr.onload = function() {
        if (xhr.status === 200) {
          try { applyPrintState(JSON.parse(xhr.responseText)); } catch(e) {}
        }
      };
      xhr.send();
    }

    function sendText() {
      var box = document.getElementById('msg');
      var text = box.value.trim();
      if (!text) { alert('Enter a message first.'); return; }

      document.getElementById('sendBtn').disabled = true;
      box.readOnly = true;

      var xhr = new XMLHttpRequest();
      xhr.open('POST', '/send', true);
      xhr.setRequestHeader('Content-Type', 'application/json');
      xhr.onload = function() {
        if (xhr.status === 200) {
          pollPrintStatus();
        } else if (xhr.status === 409) {
          pollPrintStatus();
        } else {
          box.readOnly = false;
          document.getElementById('sendBtn').disabled = false;
          alert('Error sending message.');
        }
      };
      xhr.onerror = function() {
        box.readOnly = false;
        document.getElementById('sendBtn').disabled = false;
        alert('Connection error.');
      };
      xhr.send(JSON.stringify({ text: text }));
    }

    document.addEventListener('DOMContentLoaded', function() {
      loadState();
      pollPrintStatus();
      printPollTimer = setInterval(pollPrintStatus, 750);
      document.getElementById('msg').addEventListener('keydown', function(e) {
        if (e.key === 'Enter' && (e.ctrlKey || e.metaKey)) sendText();
      });
    });
  </script>
</body>
</html>
)HTMLEOF";

// ================= HTTP HANDLERS =================
void handleState() {
  JsonDocument doc;
  doc["colStart"] = colServoStart;
  doc["colEnd"] = colServoEnd;

  JsonArray ticks = doc["colTicks"].to<JsonArray>();
  for (uint8_t i = 0; i < COL_PATTERN_COUNT; i++) ticks.add(colServoTicks[i]);

  doc["smallPatternIndex"] = calibSmallPatternIndex;
  doc["bigRest"] = stServoRest;
  doc["bigPress"] = stServoPress;
  doc["bigDelay"] = bigServoDelayMs;
  doc["colSteps"] = colSpacingSteps;
  doc["charSteps"] = charSpacingSteps;
  doc["lineSteps"] = lineHeightSteps;
  doc["performative"] = performativeMode;
  doc["calibrationMode"] = calibrationMode;
  doc["stepperCalibrated"] = stepperCalibrated;
  doc["stepperPos"] = stepper.currentPosition();
  doc["printBusy"] = printBusy;
  doc["printStatus"] = printStatus;

  String out;
  serializeJson(doc, out);
  server.send(200, "application/json", out);
}

void handleRoot() { server.send(200, "text/html", INDEX_HTML); }

void handleSend() {
  flashWebsiteCommandLed();

  if (printBusy || triggerOscillate || emergencyStop) {
    server.send(409, "application/json", "{\"ok\":false,\"error\":\"printer_busy\"}");
    return;
  }

  if (server.hasArg("plain")) {
    JsonDocument doc;
    if (!deserializeJson(doc, server.arg("plain"))) {
      const char* text = doc["text"] | "";
      if (strlen(text) > 0) {
        pendingText = String(text);
        printBusy = true;
        printStatus = "Preparing print...";

        Serial.printf(
            "PRINT REQUEST accepted: chars=%u freeHeap=%u minFreeHeap=%u maxAlloc=%u\n",
            (unsigned)pendingText.length(),
            (unsigned)ESP.getFreeHeap(),
            (unsigned)ESP.getMinFreeHeap(),
            (unsigned)ESP.getMaxAllocHeap());

        oledPrintProgress(0, 1);

        // Give Wi-Fi/web handling and the power rail a brief clean boundary
        // before a new motor/servo job starts.
        delay(40);

        triggerOscillate = true;
        server.send(200, "application/json", "{\"ok\":true}");
        return;
      }
    }
  }
  server.send(400, "application/json", "{\"ok\":false}");
}

void handlePrintStatus() {
  // This endpoint is polled throughout printing. Avoid JsonDocument + String
  // allocation here because hundreds of allocations per job can fragment heap.
  char escapedStatus[180];
  size_t w = 0;

  for (size_t i = 0; i < printStatus.length() && w < sizeof(escapedStatus) - 2; i++) {
    char c = printStatus[i];

    if ((c == '"' || c == '\\') && w < sizeof(escapedStatus) - 3) {
      escapedStatus[w++] = '\\';
      escapedStatus[w++] = c;
    } else if ((unsigned char)c >= 0x20) {
      escapedStatus[w++] = c;
    }
  }
  escapedStatus[w] = '\0';

  char out[300];
  snprintf(out, sizeof(out),
           "{\"busy\":%s,\"status\":\"%s\",\"emergencyStop\":%s,"
           "\"freeHeap\":%u,\"minFreeHeap\":%u}",
           printBusy ? "true" : "false",
           escapedStatus,
           emergencyStop ? "true" : "false",
           (unsigned)ESP.getFreeHeap(),
           (unsigned)ESP.getMinFreeHeap());

  server.send(200, "application/json", out);
}

void handleCalibCmd() {
  flashWebsiteCommandLed();

  if (server.hasArg("plain")) {
    JsonDocument doc;
    if (!deserializeJson(doc, server.arg("plain"))) {
      const char* cmd = doc["cmd"] | "";
      if (strlen(cmd) > 0) {
        if (printBusy) {
          server.send(409, "application/json", "{\"ok\":false,\"error\":\"motion_busy\"}");
          return;
        }

        String command(cmd);

        // IMPORTANT:
        // Pull Paper / Eject Paper are available on the HOME page. They use the
        // same command endpoint as the calibration wizard, but they are NOT
        // calibration operations. The old code set calibrationMode=true for
        // every command received here. After a home-page paper jog that left
        // calibrationMode stuck true, and loop() deliberately refuses to start
        // queued prints while calibrationMode is true.
        //
        // Preserve the existing mode for home-page paper rolling. Real
        // calibration commands still enter calibration mode, and exit_calib
        // remains responsible for leaving it.
        const bool homePagePaperCommand =
            (command == "paper_pull" || command == "paper_eject");

        if (!homePagePaperCommand && command != "exit_calib") {
          calibrationMode = true;
        }

        handleCalibrationCommand(command);
        server.send(200, "application/json", "{\"ok\":true}");
        return;
      }
    }
  }
  server.send(400, "application/json", "{\"ok\":false}");
}

void handleSetMode() {
  flashWebsiteCommandLed();

  if (server.hasArg("plain")) {
    JsonDocument doc;
    if (!deserializeJson(doc, server.arg("plain"))) {
      performativeMode = doc["performative"] | false;
      Serial.printf("Performative mode: %s\n", performativeMode ? "ON" : "OFF");
      server.send(200, "application/json", "{\"ok\":true}");
      return;
    }
  }
  server.send(400, "application/json", "{\"ok\":false}");
}

void handleEStop() {
  flashWebsiteCommandLed();

  emergencyStop = true;
  stepperHalt();
  // Keep the drivers enabled; emergencyStop prevents further motion commands.
  digitalWrite(STEPPER_ENABLE_PIN, LOW);
  printStatus = "EMERGENCY STOP: press Resume before sending again";
  oledStatus("STOP", "EMERGENCY", "");
  server.send(200, "application/json", "{\"ok\":true}");
}

void handleEStopReset() {
  flashWebsiteCommandLed();

  emergencyStop = false;
  digitalWrite(STEPPER_ENABLE_PIN, LOW);
  printBusy = false;
  triggerOscillate = false;
  pendingText.remove(0);
  printStatus = "Ready";
  oledIdle();
  server.send(200, "application/json", "{\"ok\":true}");
}
void handleNotFound()   { server.send(404, "text/plain", "Not found"); }

// ================= SERIAL COMMANDS =================
void handleSerialRailCommand(String line) {
  if (line.length() == 0) return;
  switch (line[0]) {
    case 'f': stepperJog(100);  break;
    case 'b': stepperJog(-100); break;
    case 'F': stepperJog(500);  break;
    case 'B': stepperJog(-500); break;
    case 's':
      minPosition = stepper.currentPosition();
      Serial.printf("START:%ld\n", minPosition);
      break;
    case 'e':
      maxPosition = stepper.currentPosition();
      stepperCalibrated = true;
      stepperSaveEEPROM();
      break;
    case 'r':
      EEPROM.put(ADDR_FLAG, (int)0); EEPROM.commit();
      minPosition = 0; maxPosition = 0;
      stepperCalibrated = false;
      stepper.setCurrentPosition(0);
      Serial.println("Rail reset.");
      break;
    case 'p':
      Serial.printf("Pos:%ld (%.1fmm)\n",
                    stepper.currentPosition(), stepsToMm(stepper.currentPosition()));
      break;
    case 'x':
      stepperHalt();
      break;

    // Second DRV8825 / paper stepper controls.
    case 'u': paperStepperJog(PAPER_JOG_SMALL_STEPS);  break;
    case 'd': paperStepperJog(-PAPER_JOG_SMALL_STEPS); break;
    case 'U': paperStepperJog(PAPER_JOG_LARGE_STEPS);  break;
    case 'D': paperStepperJog(-PAPER_JOG_LARGE_STEPS); break;
    case 'q':
      Serial.printf("PaperPos:%ld\n", paperStepper.currentPosition());
      break;

    case 'h':
      Serial.println("Carriage: f/b=100 F/B=500 s=start e=end r=reset p=pos");
      Serial.println("Paper:    u/d=100 U/D=500 q=position x=stop both");
      break;
  }
}

// ================= STARTUP STEPPER WIGGLE =================
// After the little servo moves to its home position, make both steppers move
// exactly one physical step away from their current position and one step back.
// This leaves both logical positions unchanged.
void startupStepperWiggle() {
  if (emergencyStop) return;

  Serial.println("Startup stepper wiggle: 1 step out, 1 step back.");

  // Rail: move one step toward the calibrated end, then return to start.
  long railStart = stepper.currentPosition();
  long railOneStep = railStart + railPrintDirection();

  // Even the 1-step startup twitch must remain inside SAVED endpoints.
  if (stepperCalibrated && railSafeRangeValid()) {
    railOneStep = clampRailTarget(railOneStep);
  }

  stepper.moveTo(railOneStep);
  while (stepper.distanceToGo() != 0) {
    stepper.run();
  }

  stepper.moveTo(railStart);
  while (stepper.distanceToGo() != 0) {
    stepper.run();
  }

  // Paper: move one step forward, then return to exactly the same position.
  long paperStart = paperStepper.currentPosition();

  paperStepper.moveTo(paperStart + 1);
  while (paperStepper.distanceToGo() != 0) {
    paperStepper.run();
  }

  paperStepper.moveTo(paperStart);
  while (paperStepper.distanceToGo() != 0) {
    paperStepper.run();
  }

  // Explicitly re-assert the unchanged coordinates.
  stepper.setCurrentPosition(railStart);
  paperStepper.setCurrentPosition(paperStart);

  Serial.println("Startup stepper wiggle complete.");
}

// ================= RESET DIAGNOSTICS =================
const char* resetReasonName(esp_reset_reason_t reason) {
  switch (reason) {
    case ESP_RST_UNKNOWN:   return "UNKNOWN";
    case ESP_RST_POWERON:   return "POWER-ON RESET";
    case ESP_RST_EXT:       return "EXTERNAL RESET";
    case ESP_RST_SW:        return "SOFTWARE RESET";
    case ESP_RST_PANIC:     return "EXCEPTION / PANIC";
    case ESP_RST_INT_WDT:   return "INTERRUPT WATCHDOG";
    case ESP_RST_TASK_WDT:  return "TASK WATCHDOG";
    case ESP_RST_WDT:       return "OTHER WATCHDOG";
    case ESP_RST_DEEPSLEEP: return "DEEP-SLEEP WAKE";
    case ESP_RST_BROWNOUT:  return "BROWNOUT / SUPPLY VOLTAGE DIP";
    case ESP_RST_SDIO:      return "SDIO RESET";
    default:                return "UNRECOGNISED RESET REASON";
  }
}

void printResetReason() {
  esp_reset_reason_t reason = esp_reset_reason();
  Serial.println();
  Serial.println("========================================");
  Serial.printf("ESP32 RESET REASON: %s (%d)\n", resetReasonName(reason), (int)reason);

  if (reason == ESP_RST_BROWNOUT) {
    Serial.println("Likely cause: supply voltage dipped under motor/servo load.");
  } else if (reason == ESP_RST_TASK_WDT ||
             reason == ESP_RST_INT_WDT ||
             reason == ESP_RST_WDT) {
    Serial.println("Likely cause: watchdog timeout / software stalled too long.");
  } else if (reason == ESP_RST_PANIC) {
    Serial.println("Likely cause: software exception/panic. Capture the stack trace above this boot message.");
  }

  Serial.println("========================================");
  Serial.println();
}

// ================= SETUP =================
void setup() {
  Serial.begin(115200);
  delay(1000);
  printResetReason();

  // Reserve dynamic Strings once so repeated jobs reuse their buffers instead
  // of constantly allocating/freeing differently sized heap blocks.
  pendingText.reserve(1024);
  printStatus.reserve(160);
  EEPROM.begin(EEPROM_SIZE);
  delay(500);

  pinMode(LED_BUILTIN, OUTPUT);
  digitalWrite(LED_BUILTIN, LOW);

  pinMode(STEPPER_ENABLE_PIN, OUTPUT);
  digitalWrite(STEPPER_ENABLE_PIN, LOW);

  // OLED: SDA 21, SCL 22. Failure is non-fatal; printer still runs.
  Wire.begin(OLED_SDA_PIN, OLED_SCL_PIN);
  oledReady = display.begin(OLED_ADDRESS, true);
  if (oledReady) {
    oledIdle();
  } else {
    Serial.println("OLED not detected at 0x3C; continuing without display.");
  }

#if defined(ESP_ARDUINO_VERSION_MAJOR) && ESP_ARDUINO_VERSION_MAJOR >= 3
  ledcAttach(SMALL_SERVO_PIN, SMALL_SERVO_FREQ, SMALL_SERVO_LEDC_RESOLUTION);
#else
  ledcSetup(SMALL_SERVO_LEDC_CHANNEL, SMALL_SERVO_FREQ, SMALL_SERVO_LEDC_RESOLUTION);
  ledcAttachPin(SMALL_SERVO_PIN, SMALL_SERVO_LEDC_CHANNEL);
#endif

  ServoSerial.begin(1000000, SERIAL_8N1, 26, 25);
  stServo.pSerial = &ServoSerial;
  stServo.EnableTorque(ST_SERVO_ID, 1);

  prefs.begin("servo", true);
  bool servoCal = prefs.getBool("calibrated", false);
  if (servoCal) {
    colServoStart    = prefs.getUShort("colStart", COL_SERVO_DEFAULT_START);
    colServoEnd      = prefs.getUShort("colEnd",   COL_SERVO_DEFAULT_END);

    // If individual pattern positions exist, use them.
    // If this ESP32 only has the old endpoint calibration saved, seed the 7 values
    // from the old start/end interpolation so old devices still boot sensibly.
    for (uint8_t i = 0; i < COL_PATTERN_COUNT; i++) {
      char key[8];
      snprintf(key, sizeof(key), "col%d", i);
      uint16_t fallback = interpolatedColTick(colServoStart, colServoEnd, i);
      colServoTicks[i] = prefs.getUShort(key, fallback);
    }
    colServoStart = colServoTicks[0];
    colServoEnd   = colServoTicks[COL_PATTERN_COUNT - 1];

    stServoRest      = prefs.getUShort("bigRest",   ST_SERVO_DEFAULT_REST);
    stServoPress     = prefs.getUShort("bigPress",  ST_SERVO_DEFAULT_PRESS);
    bigServoDelayMs  = prefs.getUShort("bigDelay",  BIG_SERVO_DELAY_DEFAULT);
    colSpacingSteps  = prefs.getLong("colSteps",    BRAILLE_COL_SPACING_DEFAULT);
    charSpacingSteps = prefs.getLong("charSteps",  BRAILLE_CHAR_SPACING_DEFAULT);
    // Fixed stepper speed: always 1500 steps/sec.
    railMaxSpeed     = RAIL_MAX_SPEED_DEFAULT;
    lineHeightSteps   = prefs.getLong("lineSteps",  LINE_HEIGHT_DEFAULT);
    paperMaxSpeed     = PAPER_MAX_SPEED_DEFAULT;
  }
  prefs.end();

  applySavedStepperSpeeds();

  Serial.printf("Loaded — ColTicks:");
  for (uint8_t i = 0; i < COL_PATTERN_COUNT; i++) Serial.printf(" %d", colServoTicks[i]);
  Serial.printf(" BigRest:%d BigPress:%d BigDelay:%u Col:%ld Char:%ld Line:%ld RailSpeed:%.0f PaperSpeed:%.0f\n",
                stServoRest, stServoPress, bigServoDelayMs,
                colSpacingSteps, charSpacingSteps, lineHeightSteps,
                railMaxSpeed, paperMaxSpeed);

  stServo.WritePosEx(ST_SERVO_ID, stServoRest, ST_SERVO_SPEED, ST_SERVO_ACC);

  pinMode(STEP_PIN, OUTPUT);
  pinMode(DIR_PIN, OUTPUT);
  applyFullRailProfile();
  stepperLoadEEPROM();

  pinMode(PAPER_STEP_PIN, OUTPUT);
  pinMode(PAPER_DIR_PIN, OUTPUT);
  paperStepper.setMaxSpeed(paperMaxSpeed);
  paperStepper.setCurrentPosition(0);

  littleServoRaw(colServoStart);

  // Tiny mechanical settle: one step out and back on both steppers.
  startupStepperWiggle();

  WiFi.softAP(WIFI_SSID, WIFI_PASSWORD);
  Serial.printf("WiFi: %s  Pass: %s  IP: %s\n",
                WIFI_SSID, WIFI_PASSWORD, WiFi.softAPIP().toString().c_str());

  server.on("/",            HTTP_GET,  handleRoot);
  server.on("/state",       HTTP_GET,  handleState);
  server.on("/send",        HTTP_POST, handleSend);
  server.on("/printstatus", HTTP_GET,  handlePrintStatus);
  server.on("/calibcmd",    HTTP_POST, handleCalibCmd);
  server.on("/setmode",     HTTP_POST, handleSetMode);
  server.on("/estop",       HTTP_POST, handleEStop);
  server.on("/estop_reset", HTTP_POST, handleEStopReset);
  server.onNotFound(handleNotFound);
  server.begin();
  Serial.println("Web server started");

  if (!servoCal) enterCalibrationMode();

  if (calibrationMode) {
    oledCalibrationProgress(1);
  } else {
    oledIdle();
  }

  Serial.println("Ready. Connect to WiFi 'BrailleGo!' then go to http://192.168.4.1");
}

// ================= LOOP =================
void loop() {
  server.handleClient();
  updateWebsiteCommandLed();
    oledTimedPrintUpdate();

  if (Serial.available()) {
    String line = Serial.readStringUntil('\n');
    line.trim();
    handleSerialRailCommand(line);
  }

  if (!calibrationMode && triggerOscillate) {
    triggerOscillate = false;
    processMessage(pendingText);
  }

  stepper.run();
  paperStepper.run();
}