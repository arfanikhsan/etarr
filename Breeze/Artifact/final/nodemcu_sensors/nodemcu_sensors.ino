/*
  Breeze Point — NodeMCU sensor board (B1 or B2)
  Wiring guide sections 6, 7 and 10 ("Breadboard: what plugs where").

  Reads its HC-SR04 sensors one at a time (~60 ms each) and sends the results
  to ESP32 A over TX (link cable), one line per round:

      $B1,1234,45.2,-1,-2,-3*5A
       |   |    '-- one value per sensor, S1..S4 (B2: S5..S7):
       |   |          45.2 = distance in cm
       |   |          -1   = sensor OK, nothing in front (within ~4 m)
       |   |          -2   = NO REPLY: sensor not connected / no 5 V / TRIG or ECHO wire
       |   |          -3   = ECHO stuck HIGH: sensor unplugged at the level shifter, ECHO loose, or sensor hung
       |   '------- round counter
       '----------- board ID              *5A = checksum

  DEBUG: it also prints a readable status line for one sensor per round (all of
  them about once a second), starting with '#'. ESP32 A ignores those lines.
  Plug the NodeMCU into a laptop, Serial Monitor at 9600 baud:

      # S1 (TRIG D0, ECHO D1)  42.3 cm   OK
      # S2 (TRIG D6, ECHO D2)  --        NOT CONNECTED: no reply. Check 5V, GND, TRIG, ECHO
      # B1: 1 of 4 sensors working (S1)

  >>> Set BOARD_ID below to 1 before uploading to B1, and to 2 for B2. <<<

  Pins
    B1: TRIG D0, D6, D7, D8   ECHO (via LS1) D1, D2, D5, RX   -> S1..S4
    B2: TRIG D0, D6, D7       ECHO (via LS2) D1, D2, D5       -> S5..S7
    TX  -> link cable -> ESP32 A GPIO27 (B1) / GPIO32 (B2)
  B1 uses RX (GPIO3) as an ECHO input, so the serial port is transmit-only.
  If uploading to B1 fails, unplug the RX jumper during the upload.

  Board: "NodeMCU 1.0 (ESP-12E Module)" from the esp8266 core.
*/

#ifndef BOARD_ID
#define BOARD_ID 1   // 1 = B1 (S1–S4), 2 = B2 (S5–S7)
#endif
#define DEBUG 1      // 1 = also print readable '#' status lines, 0 = link lines only

#include <Arduino.h>
#include <ESP8266WiFi.h>

#if BOARD_ID == 1
const uint8_t NUM_SENSORS = 4;
const uint8_t FIRST_SENSOR = 1;  // S1
const uint8_t TRIG_PINS[] = {D0, D6, D7, D8};
const uint8_t ECHO_PINS[] = {D1, D2, D5, 3 /* RX */};
const char* const PIN_NAMES[] = {"TRIG D0, ECHO D1", "TRIG D6, ECHO D2", "TRIG D7, ECHO D5", "TRIG D8, ECHO RX"};
#elif BOARD_ID == 2
const uint8_t NUM_SENSORS = 3;
const uint8_t FIRST_SENSOR = 5;  // S5
const uint8_t TRIG_PINS[] = {D0, D6, D7};
const uint8_t ECHO_PINS[] = {D1, D2, D5};
const char* const PIN_NAMES[] = {"TRIG D0, ECHO D1", "TRIG D6, ECHO D2", "TRIG D7, ECHO D5"};
#else
#error "BOARD_ID must be 1 or 2"
#endif

const uint32_t LINK_BAUD       = 9600;  // must match config.h on ESP32 A
const uint32_t SLOT_MS         = 60;    // one sensor per slot (guide: about 60 ms each)
const uint32_t START_WAIT_US   = 10000; // ECHO must go HIGH this soon after TRIG, or the sensor isn't answering
const uint32_t ECHO_TIMEOUT_US = 25000; // ≈ 4.3 m; longer = nothing in front
const uint32_t IDLE_WAIT_US    = 5000;  // ECHO should be LOW before TRIG; wait this long for it
const uint32_t STUCK_MS        = 1500;  // ECHO HIGH before every TRIG for this long = really stuck
                                        // (some HC-SR04 copies keep ECHO HIGH ~200 ms after a missed echo:
                                        //  that is "busy", not a fault)

// Result codes (sent in place of a distance)
const float NO_ECHO  = -1;  // working, nothing in range
const float NO_REPLY = -2;  // not connected
const float STUCK    = -3;  // ECHO always HIGH

// ---------- Health over the last 8 rounds, per sensor ----------
const uint8_t HIST = 8;
float history[NUM_SENSORS][HIST];
uint8_t histCount[NUM_SENSORS] = {0};
uint8_t histIdx[NUM_SENSORS] = {0};

uint32_t highSince[NUM_SENSORS] = {0};  // when ECHO was first found HIGH before TRIG (0 = it wasn't)

uint16_t roundNo = 0;
uint8_t debugItem = 0;

float readSensor(uint8_t i) {
  uint8_t trig = TRIG_PINS[i], echo = ECHO_PINS[i];

  // 1. ECHO should be LOW before we start. Still HIGH = sensor busy with its last
  //    measurement (skip this round), unless it has been HIGH for STUCK_MS.
  uint32_t t0 = micros();
  while (digitalRead(echo) == HIGH) {
    if (micros() - t0 > IDLE_WAIT_US) {
      if (highSince[i] == 0) highSince[i] = millis() | 1;
      return (millis() - highSince[i] > STUCK_MS) ? STUCK : NO_ECHO;
    }
  }
  highSince[i] = 0;

  // 2. 10 µs TRIG pulse
  digitalWrite(trig, LOW);
  delayMicroseconds(2);
  digitalWrite(trig, HIGH);
  delayMicroseconds(10);
  digitalWrite(trig, LOW);

  // 3. A working sensor raises ECHO within about 0.5–2 ms
  t0 = micros();
  while (digitalRead(echo) == LOW) {
    if (micros() - t0 > START_WAIT_US) return NO_REPLY;
  }

  // 4. ECHO HIGH time = sound travel time there and back
  uint32_t start = micros();
  while (digitalRead(echo) == HIGH) {
    if (micros() - start > ECHO_TIMEOUT_US) return NO_ECHO;
  }
  float cm = (micros() - start) * 0.0343f / 2.0f;
  if (cm < 2.0f) return NO_ECHO;  // closer than an HC-SR04 can measure
  return cm;
}

bool isFault(float v) { return v == NO_REPLY || v == STUCK; }

void remember(uint8_t i, float v) {
  history[i][histIdx[i]] = v;
  histIdx[i] = (histIdx[i] + 1) % HIST;
  if (histCount[i] < HIST) histCount[i]++;
}

// 0 = working, 1 = unstable (loose wire?), 2 = not connected.
// One fault in 8 rounds is ignored (a passing glitch); 2 or more = unstable.
uint8_t health(uint8_t i) {
  uint8_t faults = 0;
  for (uint8_t k = 0; k < histCount[i]; k++) if (isFault(history[i][k])) faults++;
  if (faults == histCount[i] && faults > 0) return 2;
  if (faults >= 2) return 1;
  return 0;
}

void printDebug(const float* v) {
#if DEBUG
  char line[100];
  if (debugItem < NUM_SENSORS) {
    uint8_t i = debugItem;
    uint8_t h = health(i);
    char dist[12];
    if (v[i] > 0) snprintf(dist, sizeof(dist), "%.1f cm", v[i]);
    else strcpy(dist, "--");
    const char* msg;
    if (h == 2)                msg = v[i] == STUCK ? "NOT CONNECTED: ECHO always HIGH. Unplugged/ECHO loose"
                                                   : "NOT CONNECTED: no reply. Check 5V, GND, TRIG, ECHO";
    else if (h == 1)           msg = "UNSTABLE: drops out. Loose wire?";
    else if (v[i] < 0)         msg = "OK, nothing in front";
    else                       msg = "OK";
    snprintf(line, sizeof(line), "# S%u (%s)  %-9s %s\n", FIRST_SENSOR + i, PIN_NAMES[i], dist, msg);
  } else {
    uint8_t working = 0;
    char names[24] = "";
    for (uint8_t i = 0; i < NUM_SENSORS; i++) {
      if (health(i) == 0) {
        working++;
        char s[5];
        snprintf(s, sizeof(s), "%sS%u", names[0] ? " " : "", FIRST_SENSOR + i);
        strcat(names, s);
      }
    }
    snprintf(line, sizeof(line), "# B%d: %u of %u sensors working%s%s%s\n", BOARD_ID, working,
             NUM_SENSORS, working ? " (" : "", names, working ? ")" : "");
  }
  Serial.print(line);
  debugItem = (debugItem + 1) % (NUM_SENSORS + 1);
#endif
}

void setup() {
  WiFi.mode(WIFI_OFF);      // radio not needed: off = steadier timing, less power
  WiFi.forceSleepBegin();
  // Transmit-only: frees RX (GPIO3) so B1 can use it as an ECHO input.
  Serial.begin(LINK_BAUD, SERIAL_8N1, SERIAL_TX_ONLY);
  for (uint8_t i = 0; i < NUM_SENSORS; i++) {
    pinMode(TRIG_PINS[i], OUTPUT);
    digitalWrite(TRIG_PINS[i], LOW);
    pinMode(ECHO_PINS[i], INPUT);
  }
  delay(200);
#if DEBUG
  Serial.printf("\n# Breeze Point NodeMCU B%d, sensors S%u-S%u\n", BOARD_ID, FIRST_SENSOR,
                FIRST_SENSOR + NUM_SENSORS - 1);
#endif
}

void loop() {
  float v[NUM_SENSORS];
  for (uint8_t i = 0; i < NUM_SENSORS; i++) {
    uint32_t start = millis();
    v[i] = readSensor(i);
    remember(i, v[i]);
    while (millis() - start < SLOT_MS) yield(); // let echoes die out before the next sensor
  }

  char body[64];
  int n = snprintf(body, sizeof(body), "B%d,%u", BOARD_ID, roundNo++);
  for (uint8_t i = 0; i < NUM_SENSORS; i++) {
    if (v[i] < 0) n += snprintf(body + n, sizeof(body) - n, ",%d", (int)v[i]);
    else          n += snprintf(body + n, sizeof(body) - n, ",%.1f", v[i]);
  }
  uint8_t cs = 0;
  for (int i = 0; i < n; i++) cs ^= (uint8_t)body[i];
  char line[80];
  snprintf(line, sizeof(line), "$%s*%02X\n", body, cs);
  Serial.print(line);

  printDebug(v);  // short enough to fit the UART buffer: never slows the sensors down
}
