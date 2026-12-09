/*
  Breeze Point — ESP32 A (electronics box, on its terminal adapter)
  Wiring guide sections 5–7. Sensors and fans only: no Wi-Fi yet.

  - Receives sensor values from NodeMCU B1 (S1–S4, GPIO27) and B2 (S5–S7, GPIO32)
  - Drives fans F1–F7 (GPIO16, 17, 18, 19, 21, 22, 23 -> MOSFET green PWM, 500 Hz)
      distance >= 50 cm -> off,  <= 10 cm -> max,  in between -> faster when closer

  DEBUG (Serial Monitor, 115200 baud, line ending "New Line")
  - Every 2 s: each link, each sensor (distance + working / not connected /
    unstable) and each fan's speed.
  - At power-on: fan test, F1..F7 one at a time at 100 % for 2 s each.
    Watch each fan: that checks its MOSFET module, step-up and wiring.
  - Commands:
      test        run every fan in turn again
      test 3      step fan 3 through 0 -> 40 -> 70 -> 100 -> 0 %
      f3 60       hold fan 3 at 60 % (f3 0 = off)
      auto        all fans back to following their sensors
      status      print the report now
      help        list the commands

  The ESP32 can't sense the MOSFET module electrically: it can only send the
  PWM signal. The fan tests tell you which fan SHOULD be running, so you can
  see at once which module, step-up or wire isn't working.

  Before uploading: set MIN_RUN_PERCENT in config.h; disconnect the red wire to
  5V/VIN before plugging in the laptop (keep GND). Board: "ESP32 Dev Module".
*/

#include <Arduino.h>
#include "config.h"
#include "link.h"
#include "health.h"
#include "fan_control.h"

// ---------- Sensors / link ----------
Median3 dist[NUM_FANS];
SensorHealth sensorHealth[NUM_FANS];
uint32_t lastLineMs[2] = {0, 0};
int32_t lastRound[2] = {-1, -1};
uint32_t linesOk[2] = {0, 0};
uint32_t linesBad = 0;
uint32_t roundsMissed[2] = {0, 0};
bool linkUp[2] = {false, false};
bool linkWasUp[2] = {false, false};
LineReader readers[2];

// ---------- Fans ----------
FanControl fans[NUM_FANS];
int manualPct[NUM_FANS] = {-1, -1, -1, -1, -1, -1, -1};  // -1 = follow sensor
int outPct[NUM_FANS] = {0};                               // what each fan gets now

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

// ---------- Link ----------
void handleLine(const char* line, uint32_t now) {
  if (line[0] != '$') return;            // NodeMCU debug text ('#') or boot noise: ignore
  LinkMsg m;
  if (!parseLinkLine(line, m)) { linesBad++; return; }
  uint8_t b = m.board - 1;               // mapped by the ID in the message, so swapped
  uint8_t first = (b == 0) ? 0 : 4;      // link wires still go to the right fans
  for (uint8_t i = 0; i < m.count; i++) {
    dist[first + i].add(m.cm[i]);
    sensorHealth[first + i].add(m.cm[i]);
  }
  if (lastRound[b] >= 0) {
    uint16_t gap = (uint16_t)(m.round - (uint16_t)lastRound[b]);
    if (gap > 1 && gap < 1000) roundsMissed[b] += gap - 1;
  }
  lastRound[b] = m.round;
  lastLineMs[b] = now;
  linesOk[b]++;
}

void readLink(HardwareSerial& port, LineReader& rd, uint32_t now) {
  while (port.available()) {
    if (rd.feed((char)port.read())) handleLine(rd.buf, now);
  }
}

// ---------- Report ----------
void printStatus(uint32_t now) {
  Serial.printf("\n==== %lu s ==== ", (unsigned long)(now / 1000));
  if (testMode == TEST_ALL) Serial.printf("FAN TEST (all), now F%u\n", testFan + 1);
  else if (testMode == TEST_ONE) Serial.printf("FAN TEST F%u\n", testFan + 1);
  else Serial.println("running");

  for (uint8_t b = 0; b < 2; b++) {
    Serial.printf("Link B%u -> GPIO%u: ", b + 1, b == 0 ? LINK_B1_RX_PIN : LINK_B2_RX_PIN);
    if (linkUp[b]) Serial.printf("OK (%lu lines, %lu missed)\n", (unsigned long)linesOk[b], (unsigned long)roundsMissed[b]);
    else if (lastLineMs[b] == 0) Serial.printf("NOTHING RECEIVED: check NodeMCU B%u power, its TX wire, shared GND\n", b + 1);
    else Serial.printf("LOST %lu s ago: check link cable and NodeMCU B%u\n", (unsigned long)((now - lastLineMs[b]) / 1000), b + 1);
  }
  if (linesBad) Serial.printf("Corrupted lines: %lu (if this keeps rising: loose link wire or GND)\n", (unsigned long)linesBad);

  uint8_t working = 0;
  for (uint8_t i = 0; i < NUM_FANS; i++) {
    uint8_t b = i < 4 ? 0 : 1;
    char d[12];
    float v = sensorHealth[i].last;
    if (linkUp[b] && v > 0) snprintf(d, sizeof(d), "%5.1f cm", v);
    else strcpy(d, "   --   ");
    const char* mode = manualPct[i] >= 0 ? " (manual)" : (testMode != TEST_NONE ? " (test)" : "");
    Serial.printf("S%u %s  F%u %3d%%%-9s | ", i + 1, d, i + 1, outPct[i], mode);
    if (!linkUp[b]) Serial.printf("unknown: link B%u down\n", b + 1);
    else {
      Serial.println(sensorHealth[i].text());
      if (sensorHealth[i].get() == H_WORKING) working++;
    }
  }
  Serial.printf("Sensors working: %u of %u. Type 'help' for fan tests.\n", working, NUM_FANS);
}

// ---------- Fan tests and manual control ----------
void announceTestStep() {
  if (testMode == TEST_ALL) {
    Serial.printf(">> TEST: F%u (GPIO%u) at 100%% for %lu s. ONLY fan %u should spin now.\n",
                  testFan + 1, FAN_PINS[testFan], (unsigned long)(TEST_STEP_MS / 1000), testFan + 1);
  } else if (testMode == TEST_ONE) {
    Serial.printf(">> TEST: F%u (GPIO%u) at %d%%\n", testFan + 1, FAN_PINS[testFan], ONE_FAN_STEPS[testStep]);
  }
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
  for (uint8_t i = 0; i < NUM_FANS; i++) fans[i] = FanControl();  // fresh start, fans follow sensors
  Serial.println(">> Fan test done. Fans follow their sensors again.");
}

// Percent for fan i while a test runs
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
    for (uint8_t i = 0; i < NUM_FANS; i++) { manualPct[i] = -1; fans[i] = FanControl(); }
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
  for (uint8_t i = 0; i < NUM_FANS; i++) { pwmSetup(i); pwmWrite(i, 0); }
  Serial1.begin(LINK_BAUD, SERIAL_8N1, LINK_B1_RX_PIN, -1);  // receive only
  Serial2.begin(LINK_BAUD, SERIAL_8N1, LINK_B2_RX_PIN, -1);
  delay(300);
  Serial.println("\nBreeze Point ESP32 A (sensors + fans). Type 'help' for fan tests.");
  if (STARTUP_FAN_TEST) startTest(TEST_ALL, 0, millis());
}

void loop() {
  uint32_t now = millis();
  readLink(Serial1, readers[0], now);
  readLink(Serial2, readers[1], now);
  readCommands(now);

  static uint32_t lastControl = 0;
  if (now - lastControl >= 20) {
    lastControl = now;
    for (uint8_t b = 0; b < 2; b++) {
      linkUp[b] = lastLineMs[b] && now - lastLineMs[b] < LINK_TIMEOUT_MS;
      if (linkUp[b] != linkWasUp[b]) {
        Serial.printf(">> Link B%u %s\n", b + 1, linkUp[b] ? "connected" : "LOST: its fans are off");
        linkWasUp[b] = linkUp[b];
        if (!linkUp[b]) for (uint8_t i = (b ? 4 : 0); i < (b ? 7 : 4); i++) sensorHealth[i].clear();
      }
    }

    for (uint8_t i = 0; i < NUM_FANS; i++) {
      bool ok = linkUp[i < 4 ? 0 : 1];
      float d = ok ? dist[i].get() : -1;
      int autoDuty = fans[i].update(d, ok, now);  // keep the sensor logic running in every mode
      int duty;
      int tp = testMode != TEST_NONE ? testPercent(i, now) : -1;
      if (tp >= 0)               duty = percentToDuty(tp);
      else if (manualPct[i] >= 0) duty = percentToDuty(manualPct[i]);
      else                       duty = autoDuty;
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
