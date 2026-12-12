/*
  BREEZE POINT — 2 sensors, 9 fans, 5 V
  ======================================
  Sensor 1 controls fans F1–F4. Sensor 2 controls fans F5–F9.
  Someone in front of a sensor -> that group's fans turn on, faster the closer they stand.
  Each sensor has its own reach (OFF_CM): sensor 1 reacts from 73 cm, sensor 2 from 50 cm.
  10 cm or closer -> full speed.
  Echo filter on both sensors: a group only starts for someone who is seen for at least 0.4 s,
  so random readings never start the fans. Sensor 1 also ignores the false echo from its bowl (~61 cm).

  The fans run straight from the 5 V supply through their MOSFET modules (no step-ups).

  Serial Monitor: 115200 baud, line ending "New Line".
    Every second it prints what each sensor sees and how fast each fan runs.
    At power-on it spins F1..F9 one at a time, so you can check every fan.
    Commands:  test      spin every fan in turn again
               f3 60     hold fan 3 at 60 %   (f3 0 = off)
               auto      all fans follow their sensors again

  Board: "ESP32 Dev Module". Unplug the red 5V/VIN wire before connecting USB (keep GND).

  LIVE VERSION: this is the exhibition code from esp32_main, unchanged, plus live data over Wi-Fi.
  All Wi-Fi code is in live_sender.h; your Wi-Fi and server go in secrets.h.
  Only the 2 lines marked "LIVE" below were added. Wi-Fi runs on the ESP32's other core,
  so the fans keep working normally even when Wi-Fi or the server is down.
*/

// ============ SETTINGS (change these) ============
//                                {sensor 1, sensor 2}
const int   OFF_CM[2]       = { 73, 50};  // this far or farther: that group's fans off
const int   FULL_CM[2]      = { 10, 10};  // this close or closer: full speed
// Sensor 2: keep OFF_CM at least 15 cm SHORTER than what it sees when nobody is there.

// Echo filter (both sensors)
//                                {sensor 1, sensor 2}
const float GHOST_MIN_CM[2] = {56.5, 0};  // false echo ("ghost") band: readings in it are ignored.
const float GHOST_MAX_CM[2] = {64.5, 0};  //   Sensor 1 hears its bowl at about 61 cm. 0, 0 = no band
const int   CONFIRM_MS      = 400;  // someone must be seen this long before that group starts
const int   GAP_MS          = 300;  //   short gaps (an echo or "nothing" in between) don't reset that time
const int   LEAVE_MS        = 700;  // nobody seen for this long: the person is gone, the group slows down
const int   MIN_SPEED       = 50;   // % — slowest speed at which your fans still spin on 5 V
const int   KICK_MS         = 300;  // full power for this long when a fan starts, so it doesn't stall
const int   RAMP_STEP       = 2;    // % change per 20 ms: 0 -> 100 % takes about 1 s
const bool  FAN_TEST_AT_START = true;

// ============ PINS ============
const int TRIG[2] = {13, 33};       // sensor 1, sensor 2 (direct)
const int ECHO[2] = {34, 35};       // through a 1k/2k divider (ECHO is 5 V!)

const int FAN_PIN[9]   = {16, 17, 18, 19, 21, 22, 23, 25, 26};  // F1..F9 -> MOSFET module green PWM
const int FAN_GROUP[9] = { 0,  0,  0,  0,  1,  1,  1,  1,  1};  // 0 = sensor 1, 1 = sensor 2

const int PWM_FREQ = 500;           // Hz. The MOSFET modules' optocouplers are slow: keep 500–1000

// ============ SENSOR ============
// Results that are not a distance:
const float NOTHING  = -1;          // sensor works, nothing in front (within ~4 m)
const float NO_REPLY = -2;          // sensor never answered: not connected / no 5 V / wrong wire
const float STUCK    = -3;          // ECHO stays HIGH: ECHO wire loose, or sensor frozen

float lastReading[2]  = {NOTHING, NOTHING};
float recent[2][3]    = {{NOTHING, NOTHING, NOTHING}, {NOTHING, NOTHING, NOTHING}};
int   failsInRow[2]   = {0, 0};

float readSensor(int s) {
  // ECHO must be LOW before we start
  unsigned long t = micros();
  while (digitalRead(ECHO[s]) == HIGH) {
    if (micros() - t > 30000) return STUCK;
  }
  // 10 µs pulse on TRIG
  digitalWrite(TRIG[s], HIGH);
  delayMicroseconds(10);
  digitalWrite(TRIG[s], LOW);
  // A working sensor raises ECHO within a few ms
  t = micros();
  while (digitalRead(ECHO[s]) == LOW) {
    if (micros() - t > 10000) return NO_REPLY;
  }
  // How long ECHO stays HIGH = time for the sound to go out and back
  t = micros();
  while (digitalRead(ECHO[s]) == HIGH) {
    if (micros() - t > 25000) return NOTHING;   // > ~4 m
  }
  float cm = (micros() - t) * 0.0343 / 2;
  return cm < 2 ? NOTHING : cm;
}

// Middle value of the last 3 readings: ignores one odd reading
float smoothDistance(int s) {
  float a = recent[s][0] > 0 ? recent[s][0] : 999;
  float b = recent[s][1] > 0 ? recent[s][1] : 999;
  float c = recent[s][2] > 0 ? recent[s][2] : 999;
  float mid = max(min(a, b), min(max(a, b), c));
  return mid >= 999 ? NOTHING : mid;
}

String sensorStatus(int s) {
  if (failsInRow[s] >= 5) {
    if (lastReading[s] == STUCK) return "NOT WORKING: ECHO always HIGH -> check ECHO wire/divider, or unplug sensor 5V briefly";
    return "NOT CONNECTED: no reply -> check sensor 5V, GND, TRIG, ECHO and the divider";
  }
  if (smoothDistance(s) > 0) return "OK";
  return "OK, nothing in front";
}

// ============ ECHO FILTER ============
// A reading "looks like a person" when it is inside the reach and NOT in the sensor's ghost band.
// Someone counts as there once such readings keep coming for CONFIRM_MS.
bool  person[2]       = {false, false};       // a real person confirmed in front of each sensor
float personCm[2]     = {NOTHING, NOTHING};   // their distance (middle of their last 3 readings)
float personRecent[2][3] = {{NOTHING, NOTHING, NOTHING}, {NOTHING, NOTHING, NOTHING}};
unsigned long seenSince[2] = {0, 0}, lastSeen[2] = {0, 0};
int   ghostsIgnored[2] = {0, 0};              // ghost readings since the last debug print

void updatePerson(int s, float r) {
  unsigned long now = millis();
  bool ghost = r >= GHOST_MIN_CM[s] && r <= GHOST_MAX_CM[s] && GHOST_MAX_CM[s] > 0;
  if (ghost) ghostsIgnored[s]++;
  if (r > 0 && r < OFF_CM[s] && !ghost) {                 // looks like a person
    if (lastSeen[s] == 0 || now - lastSeen[s] > (unsigned long)GAP_MS) seenSince[s] = now;   // a new sighting starts
    lastSeen[s] = now;
    float* p = personRecent[s];
    p[2] = p[1];
    p[1] = p[0];
    p[0] = r;
    float a = p[0], b = p[1] > 0 ? p[1] : a, c = p[2] > 0 ? p[2] : b;
    personCm[s] = max(min(a, b), min(max(a, b), c));
    if (now - seenSince[s] >= (unsigned long)CONFIRM_MS) person[s] = true;
  }
  if (lastSeen[s] && now - lastSeen[s] > (unsigned long)LEAVE_MS) {     // gone
    person[s] = false;
    personCm[s] = NOTHING;
    for (int k = 0; k < 3; k++) personRecent[s][k] = NOTHING;
  }
}

// ============ FANS ============
int  groupSpeed[2] = {0, 0};        // % now, per group
unsigned long kickUntil[2] = {0, 0};
int  manual[9] = {-1, -1, -1, -1, -1, -1, -1, -1, -1};  // -1 = follow sensor
int  fanNow[9] = {0};               // % each fan gets right now (for the debug print)

int testFan = -1;                   // fan test: which fan is spinning (-1 = no test)
unsigned long testStart = 0;

void fanWrite(int f, int percent) {
  fanNow[f] = percent;
  int duty = percent * 255 / 100;
#if ESP_ARDUINO_VERSION_MAJOR >= 3
  ledcWrite(FAN_PIN[f], duty);
#else
  ledcWrite(f, duty);
#endif
}

// What speed the group should have for this distance
int wantedSpeed(int g) {
  if (!person[g]) return 0;                               // only a confirmed person counts
  float cm = personCm[g];
  if (cm <= 0 || cm >= OFF_CM[g]) return 0;
  if (cm <= FULL_CM[g]) return 100;
  return map(cm, OFF_CM[g], FULL_CM[g], MIN_SPEED, 100);       // closer = faster
}

void updateGroup(int g) {
  int target = wantedSpeed(g);

  if (groupSpeed[g] == 0 && target > 0) {                 // starting from standstill
    groupSpeed[g] = target;
    kickUntil[g] = millis() + KICK_MS;
  } else if (groupSpeed[g] < target) {
    groupSpeed[g] = min(groupSpeed[g] + RAMP_STEP, target);
  } else if (groupSpeed[g] > target) {
    groupSpeed[g] = max(groupSpeed[g] - RAMP_STEP, target);
    if (target == 0 && groupSpeed[g] < MIN_SPEED) groupSpeed[g] = 0;  // too slow to spin: stop
  }
}

void updateFans() {
  for (int g = 0; g < 2; g++) updateGroup(g);

  for (int f = 0; f < 9; f++) {
    int g = FAN_GROUP[f];
    int speed = (millis() < kickUntil[g]) ? 100 : groupSpeed[g];
    if (manual[f] >= 0) speed = manual[f];
    if (testFan >= 0) speed = (f == testFan) ? 100 : 0;
    fanWrite(f, speed);
  }
}

// Fan test: each fan alone at 100 % for 2 s
void runFanTest() {
  if (testFan < 0) return;
  if (millis() - testStart < 2000) return;
  testFan++;
  testStart = millis();
  if (testFan >= 9) {
    testFan = -1;
    Serial.println(">> Fan test done. Fans follow their sensors again.");
  } else {
    Serial.printf(">> TEST: F%d (GPIO%d) should spin now, and only F%d.\n", testFan + 1, FAN_PIN[testFan], testFan + 1);
  }
}

void startFanTest() {
  Serial.println("\n>> FAN TEST: F1..F9 one at a time, 2 s each. A fan stays still on its turn?");
  Serial.println("   - module LED off: check yellow PWM wire and green GND to the ESP32");
  Serial.println("   - module LED on:  check 5 V on blue + / -, fan red -> +, fan black -> LOAD");
  testFan = 0;
  testStart = millis();
  Serial.printf(">> TEST: F1 (GPIO%d) should spin now, and only F1.\n", FAN_PIN[0]);
}

// ============ DEBUG PRINT ============
void printDebug() {
  Serial.printf("\n--- %lu s %s---\n", millis() / 1000, testFan >= 0 ? "(fan test) " : "");
  for (int s = 0; s < 2; s++) {
    float cm = smoothDistance(s);
    if (cm > 0) Serial.printf("Sensor %d: %5.1f cm  ", s + 1, cm);
    else        Serial.printf("Sensor %d:    --     ", s + 1);
    Serial.printf("-> %s: %3d%%   | %s", s == 0 ? "F1-F4" : "F5-F9", groupSpeed[s], sensorStatus(s).c_str());
    if (person[s]) Serial.printf(" | PERSON at %.1f cm", personCm[s]);
    else           Serial.print(" | no person");
    if (GHOST_MAX_CM[s] > 0) Serial.printf(" (%d echoes ignored)", ghostsIgnored[s]);
    ghostsIgnored[s] = 0;
    Serial.println();
  }
  Serial.print("Fans:");
  for (int f = 0; f < 9; f++) {
    if (f == 4) Serial.print("  |");
    Serial.printf("  F%d %d%%%s", f + 1, fanNow[f], manual[f] >= 0 ? "(hold)" : "");
  }
  Serial.println();
}

// ============ COMMANDS ============
void readCommand() {
  if (!Serial.available()) return;
  String cmd = Serial.readStringUntil('\n');
  cmd.trim();
  cmd.toLowerCase();
  int fan, percent;

  if (cmd == "test") {
    startFanTest();
  } else if (cmd == "auto") {
    for (int f = 0; f < 9; f++) manual[f] = -1;
    testFan = -1;
    Serial.println(">> All fans follow their sensors.");
  } else if (sscanf(cmd.c_str(), "f%d %d", &fan, &percent) == 2 && fan >= 1 && fan <= 9) {
    manual[fan - 1] = constrain(percent, 0, 100);
    Serial.printf(">> F%d held at %d%%. Type 'auto' to release.\n", fan, manual[fan - 1]);
  } else {
    Serial.println("Commands: test | f3 60 | auto");
  }
}

#include "live_sender.h"   // LIVE: Wi-Fi + data sending (separate file)

// ============ SETUP & LOOP ============
void setup() {
  Serial.begin(115200);
  Serial.setTimeout(50);   // don't wait long for a command's line ending
  for (int s = 0; s < 2; s++) {
    pinMode(TRIG[s], OUTPUT);
    digitalWrite(TRIG[s], LOW);
    pinMode(ECHO[s], INPUT);
  }
  for (int f = 0; f < 9; f++) {
#if ESP_ARDUINO_VERSION_MAJOR >= 3
    ledcAttach(FAN_PIN[f], PWM_FREQ, 8);
#else
    ledcSetup(f, PWM_FREQ, 8);
    ledcAttachPin(FAN_PIN[f], f);
#endif
    fanWrite(f, 0);
  }
  delay(300);
  Serial.println("\nBreeze Point: 2 sensors, 9 fans (5 V). Type 'test', 'f3 60' or 'auto'.");
  Serial.printf("Reach: sensor 1 (F1-F4) below %d cm, sensor 2 (F5-F9) below %d cm.\n", OFF_CM[0], OFF_CM[1]);
  Serial.printf("Echo filter: a person must stay %d ms. Sensor 1 ignores %.1f-%.1f cm (bowl echo).\n", CONFIRM_MS, GHOST_MIN_CM[0], GHOST_MAX_CM[0]);
  if (FAN_TEST_AT_START) startFanTest();
  liveBegin();              // LIVE: start sending data (runs on its own, on the other core)
}

void loop() {
  static unsigned long lastSensor = 0, lastFans = 0, lastPrint = 0;
  static int s = 0;

  // Read one sensor every 60 ms, taking turns (so they don't hear each other)
  if (millis() - lastSensor >= 60) {
    lastSensor = millis();
    float r = readSensor(s);
    lastReading[s] = r;
    recent[s][2] = recent[s][1];
    recent[s][1] = recent[s][0];
    recent[s][0] = r;
    failsInRow[s] = (r == NO_REPLY || r == STUCK) ? failsInRow[s] + 1 : 0;
    updatePerson(s, r);
    s = 1 - s;
  }

  // Update fan speeds every 20 ms
  if (millis() - lastFans >= 20) {
    lastFans = millis();
    runFanTest();
    updateFans();
  }

  // Debug print every second
  if (millis() - lastPrint >= 1000) {
    lastPrint = millis();
    printDebug();
  }

  readCommand();
}
