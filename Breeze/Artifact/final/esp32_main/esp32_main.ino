/*
  Breeze Point — ESP32 (electronics box)
  Plan: 2 HC-SR04 sensors wired straight to this ESP32, 9 fans in two groups.

    Sensor 1 (TRIG GPIO13, ECHO GPIO34 via 1k/2k divider) -> F1–F4
    Sensor 2 (TRIG GPIO33, ECHO GPIO35 via 1k/2k divider) -> F5–F9
    F1..F9 = GPIO16, 17, 18, 19, 21, 22, 23, 25, 26 -> MOSFET green PWM (500 Hz)

    distance >= 50 cm -> group off,  <= 10 cm -> max,  in between -> faster when closer
    The fans of a group start 150 ms apart (gentler on the power supply).

  DEBUG (Serial Monitor, 115200 baud, line ending "New Line")
  - Every 2 s: each sensor (distance + OK / not connected / unstable) and each fan's speed.
  - At power-on: fan test, F1..F9 one at a time at 100 % for 2 s each.
    Watch each fan: that checks its MOSFET module, step-up and wiring.
  - Commands:
      test        run every fan in turn again
      test 3      step fan 3 through 0 -> 40 -> 70 -> 100 -> 0 %
      f3 60       hold fan 3 at 60 % (f3 0 = off)
      auto        all fans back to following their sensors
      status      print the report now
      help        list the commands

  The ESP32 can't sense the MOSFET modules electrically: it only sends the PWM
  signal. The fan tests tell you which fan SHOULD be running.

  Before uploading: set MIN_RUN_PERCENT in config.h; disconnect the red wire to
  5V/VIN before plugging in the laptop (keep GND). Board: "ESP32 Dev Module".
*/

#include <Arduino.h>
#include "config.h"
#include "health.h"
#include "sensors.h"
#include "fan_control.h"

// ---------- Sensors ----------
Hcsr04 sensors[NUM_SENSORS];
Median3 dist[NUM_SENSORS];
SensorHealth sensorHealth[NUM_SENSORS];
uint8_t nextSensor = 0;

// ---------- Fans ----------
FanControl fans[NUM_FANS];
int manualPct[NUM_FANS];   // -1 = follow sensor
int outPct[NUM_FANS] = {0};

enum TestMode { TEST_NONE, TEST_ALL, TEST_ONE };
TestMode testMode = TEST_NONE;
uint8_t testFan = 0;
uint8_t testStep = 0;
uint32_t testStepStart = 0;
const int ONE_FAN_STEPS[] = {0, 40, 70, 100, 0};
const uint8_t ONE_FAN_STEP_COUNT = 5;

// ---------- PWM (core 2.x and 3.x) ----------
void pwmSetup(uint8_t i) {
#if defined(ESP_ARDUINO_VERSION_MAJOR) && ESP_ARDUINO_VERSION_MAJOR >= 3
  ledcAttach(FAN_PINS[i], PWM_FREQ, PWM_RES);
#else
  ledcSetup(i, PWM_FREQ, PWM_RES);
  ledcAttachPin(FAN_PINS[i], i);
#endif
}

void pwmWrite(uint8_t i, int duty) {
#if defined(ESP_ARDUINO_VERSION_MAJOR) && ESP_ARDUINO_VERSION_MAJOR >= 3
  ledcWrite(FAN_PINS[i], duty);
#else
  ledcWrite(i, duty);
#endif
}

// Fresh fan state; fans in a group get staggered start delays
void resetFans() {
  uint8_t posInGroup[NUM_SENSORS] = {0};
  for (uint8_t i = 0; i < NUM_FANS; i++) {
    fans[i] = FanControl();
    fans[i].startDelayMs = START_STAGGER_MS * posInGroup[FAN_SENSOR[i]]++;
  }
}

// "F1-F4" for sensor s
void groupName(uint8_t s, char* out, size_t n) {
  int first = -1, last = -1;
  for (uint8_t i = 0; i < NUM_FANS; i++) if (FAN_SENSOR[i] == s) { if (first < 0) first = i; last = i; }
  if (first < 0) snprintf(out, n, "no fans");
  else snprintf(out, n, "F%d-F%d", first + 1, last + 1);
}

// ---------- Report ----------
void printStatus(uint32_t now) {
  Serial.printf("\n==== %lu s ==== ", (unsigned long)(now / 1000));
  if (testMode == TEST_ALL) Serial.printf("FAN TEST (all), now F%u\n", testFan + 1);
  else if (testMode == TEST_ONE) Serial.printf("FAN TEST F%u\n", testFan + 1);
  else Serial.println("running");

  uint8_t working = 0;
  for (uint8_t s = 0; s < NUM_SENSORS; s++) {
    char d[12], g[12];
    float v = sensorHealth[s].last;
    if (v > 0) snprintf(d, sizeof(d), "%5.1f cm", v);
    else strcpy(d, "   --   ");
    groupName(s, g, sizeof(g));
    Serial.printf("Sensor %u (TRIG %u, ECHO %u)  %s  -> %s | %s\n", s + 1, TRIG_PINS[s], ECHO_PINS[s],
                  d, g, sensorHealth[s].text());
    if (sensorHealth[s].get() == H_WORKING) working++;
  }
  Serial.print("Fans:");
  for (uint8_t i = 0; i < NUM_FANS; i++) {
    if (i > 0 && FAN_SENSOR[i] != FAN_SENSOR[i - 1]) Serial.print("  |");
    Serial.printf("  F%u %d%%%s", i + 1, outPct[i], manualPct[i] >= 0 ? "(m)" : "");
  }
  Serial.printf("\nSensors working: %u of %u. Type 'help' for fan tests.\n", working, NUM_SENSORS);
}

// ---------- Fan tests and manual control ----------
void announceTestStep() {
  if (testMode == TEST_ALL)
    Serial.printf(">> TEST: F%u (GPIO%u) at 100%% for %lu s. ONLY fan %u should spin now.\n",
                  testFan + 1, FAN_PINS[testFan], (unsigned long)(TEST_STEP_MS / 1000), testFan + 1);
  else if (testMode == TEST_ONE)
    Serial.printf(">> TEST: F%u (GPIO%u) at %d%%\n", testFan + 1, FAN_PINS[testFan], ONE_FAN_STEPS[testStep]);
}

void startTest(TestMode mode, uint8_t fan, uint32_t now) {
  testMode = mode;
  testFan = fan;
  testStep = 0;
  testStepStart = now;
  Serial.println(mode == TEST_ALL ? "\n>> Fan test: each fan in turn. If a fan doesn't spin when named:"
                                  : "\n>> Fan step test. If the fan doesn't follow the steps:");
  Serial.println("   - module LED off?   check yellow PWM wire + green GND to the ESP32");
  Serial.println("   - module LED on?    check 9.5 V on blue + / -, fan red -> +, fan black -> LOAD");
  announceTestStep();
}

void endTest() {
  testMode = TEST_NONE;
  resetFans();
  Serial.println(">> Fan test done. Fans follow their sensors again.");
}

// Percent for fan i while a test runs (-1 = test just ended)
int testPercent(uint8_t i, uint32_t now) {
  if (now - testStepStart >= TEST_STEP_MS) {
    testStepStart = now;
    if (testMode == TEST_ALL) {
      if (++testFan >= NUM_FANS) { endTest(); return -1; }
    } else if (++testStep >= ONE_FAN_STEP_COUNT) { endTest(); return -1; }
    announceTestStep();
  }
  if (i != testFan) return 0;
  return testMode == TEST_ALL ? 100 : ONE_FAN_STEPS[testStep];
}

void handleCommand(char* cmd, uint32_t now) {
  for (char* p = cmd; *p; p++) *p = tolower(*p);
  int a = 0, b = 0;
  if (strcmp(cmd, "help") == 0 || cmd[0] == 0) {
    Serial.println("Commands: test | test 3 | f3 60 | auto | status");
  } else if (strcmp(cmd, "test") == 0) {
    startTest(TEST_ALL, 0, now);
  } else if (sscanf(cmd, "test %d", &a) == 1 && a >= 1 && a <= NUM_FANS) {
    startTest(TEST_ONE, a - 1, now);
  } else if (sscanf(cmd, "f%d %d", &a, &b) == 2 && a >= 1 && a <= NUM_FANS && b >= 0 && b <= 100) {
    if (testMode != TEST_NONE) endTest();
    manualPct[a - 1] = b;
    Serial.printf(">> F%u (GPIO%u) held at %d%%. Type 'auto' to release.\n", a, FAN_PINS[a - 1], b);
  } else if (strcmp(cmd, "auto") == 0) {
    if (testMode != TEST_NONE) endTest();
    for (uint8_t i = 0; i < NUM_FANS; i++) manualPct[i] = -1;
    resetFans();
    Serial.println(">> All fans follow their sensors.");
  } else if (strcmp(cmd, "status") == 0) {
    printStatus(now);
  } else {
    Serial.printf("Unknown command '%s'. Type 'help'.\n", cmd);
  }
}

void readCommands(uint32_t now) {
  static char buf[32];
  static uint8_t len = 0;
  while (Serial.available()) {
    char c = (char)Serial.read();
    if (c == '\r') continue;
    if (c == '\n') { buf[len] = 0; handleCommand(buf, now); len = 0; }
    else if (len < sizeof(buf) - 1) buf[len++] = c;
  }
}

// ---------- Setup / loop ----------
void setup() {
  Serial.begin(115200);
  for (uint8_t i = 0; i < NUM_FANS; i++) { pwmSetup(i); pwmWrite(i, 0); manualPct[i] = -1; }
  for (uint8_t s = 0; s < NUM_SENSORS; s++) {
    sensors[s].trig = TRIG_PINS[s];
    sensors[s].echo = ECHO_PINS[s];
    sensors[s].begin();
  }
  resetFans();
  delay(300);
  Serial.println("\nBreeze Point ESP32: 2 sensors, 9 fans. Type 'help' for fan tests.");
  if (STARTUP_FAN_TEST) startTest(TEST_ALL, 0, millis());
}

void loop() {
  uint32_t now = millis();
  readCommands(now);

  // Sensors fire one after the other
  static uint32_t lastSensor = 0;
  if (now - lastSensor >= SENSOR_SLOT_MS) {
    lastSensor = now;
    float v = sensors[nextSensor].read();
    dist[nextSensor].add(v);
    sensorHealth[nextSensor].add(v);
    nextSensor = (nextSensor + 1) % NUM_SENSORS;
    now = millis();
  }

  // Fans
  static uint32_t lastControl = 0;
  if (now - lastControl >= 20) {
    lastControl = now;
    for (uint8_t i = 0; i < NUM_FANS; i++) {
      int autoDuty = fans[i].update(dist[FAN_SENSOR[i]].get(), true, now);
      int duty;
      int tp = testMode != TEST_NONE ? testPercent(i, now) : -1;
      if (tp >= 0)                duty = percentToDuty(tp);
      else if (manualPct[i] >= 0) duty = percentToDuty(manualPct[i]);
      else                        duty = autoDuty;
      pwmWrite(i, duty);
      outPct[i] = dutyToPercent(duty);
    }
  }

  static uint32_t lastPrint = 0;
  if (now - lastPrint >= STATUS_EVERY_MS) {
    lastPrint = now;
    printStatus(now);
  }
  delay(1);
}
