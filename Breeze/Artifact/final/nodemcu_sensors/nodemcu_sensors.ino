/*
  Breeze Point — NodeMCU sensor board (B1 or B2)
  Wiring guide sections 6, 7 and 10 ("Breadboard: what plugs where").

  Reads its HC-SR04 sensors one at a time (~60 ms each) and sends the distances
  to ESP32 A over its TX pin (link cable), one line per round:

      $B1,1234,45.2,-1,300.1,-1*5A
       |   |    '-- distances in cm, S1..S4 (B2: S5..S7); -1 = no echo
       |   '------- round counter (0..65535), lets ESP32 A spot lost lines
       '----------- board ID
      *5A = XOR checksum of everything between '$' and '*'

  The line is plain text, so plugging this board into a laptop and opening the
  Serial Monitor at 9600 baud shows exactly what ESP32 A receives.

  >>> Set BOARD_ID below to 1 before uploading to B1, and to 2 for B2. <<<

  Pins
    B1: TRIG D0, D6, D7, D8   ECHO (via LS1) D1, D2, D5, RX   -> S1..S4
    B2: TRIG D0, D6, D7       ECHO (via LS2) D1, D2, D5       -> S5..S7
    TX  -> link cable -> ESP32 A GPIO27 (B1) / GPIO32 (B2)
    D3, D4 unused (they affect booting).

  B1 uses RX (GPIO3) as an ECHO input, so the serial port is transmit-only.
  If uploading to B1 fails, unplug the LV4 jumper (RX) during the upload.

  Board: "NodeMCU 1.0 (ESP-12E Module)" from the esp8266 core.
*/

#ifndef BOARD_ID
#define BOARD_ID 1   // 1 = B1 (S1–S4), 2 = B2 (S5–S7)
#endif

#include <Arduino.h>

#if BOARD_ID == 1
const uint8_t NUM_SENSORS = 4;
const uint8_t TRIG_PINS[] = {D0, D6, D7, D8};
const uint8_t ECHO_PINS[] = {D1, D2, D5, 3 /* RX */};
#elif BOARD_ID == 2
const uint8_t NUM_SENSORS = 3;
const uint8_t TRIG_PINS[] = {D0, D6, D7};
const uint8_t ECHO_PINS[] = {D1, D2, D5};
#else
#error "BOARD_ID must be 1 or 2"
#endif

const uint32_t LINK_BAUD       = 9600;  // slow and sturdy over 2–3 m of UTP
const uint32_t SLOT_MS         = 60;    // one sensor per slot (guide: about 60 ms each)
const uint32_t ECHO_TIMEOUT_US = 25000; // ≈ 4.3 m; longer = nothing in front
const float    MIN_CM          = 2.0;   // HC-SR04 can't measure closer than this
const float    MAX_CM          = 400.0;

uint16_t roundNo = 0;

float readSensor(uint8_t i) {
  digitalWrite(TRIG_PINS[i], LOW);
  delayMicroseconds(2);
  digitalWrite(TRIG_PINS[i], HIGH);
  delayMicroseconds(10);
  digitalWrite(TRIG_PINS[i], LOW);
  unsigned long us = pulseIn(ECHO_PINS[i], HIGH, ECHO_TIMEOUT_US);
  if (us == 0) return -1;
  float cm = us * 0.0343f / 2.0f;
  if (cm < MIN_CM || cm > MAX_CM) return -1;
  return cm;
}

void setup() {
  // Transmit-only: frees RX (GPIO3) so B1 can use it as an ECHO input.
  Serial.begin(LINK_BAUD, SERIAL_8N1, SERIAL_TX_ONLY);
  for (uint8_t i = 0; i < NUM_SENSORS; i++) {
    pinMode(TRIG_PINS[i], OUTPUT);
    digitalWrite(TRIG_PINS[i], LOW);
    pinMode(ECHO_PINS[i], INPUT);
  }
  delay(200);
}

void loop() {
  float cm[NUM_SENSORS];
  for (uint8_t i = 0; i < NUM_SENSORS; i++) {
    uint32_t start = millis();
    cm[i] = readSensor(i);
    while (millis() - start < SLOT_MS) yield(); // let echoes die out before the next sensor
  }

  char body[64];
  int n = snprintf(body, sizeof(body), "B%d,%u", BOARD_ID, roundNo++);
  for (uint8_t i = 0; i < NUM_SENSORS; i++) {
    if (cm[i] < 0) n += snprintf(body + n, sizeof(body) - n, ",-1");
    else           n += snprintf(body + n, sizeof(body) - n, ",%.1f", cm[i]);
  }
  uint8_t cs = 0;
  for (int i = 0; i < n; i++) cs ^= (uint8_t)body[i];

  char line[80];
  snprintf(line, sizeof(line), "$%s*%02X\n", body, cs);
  Serial.print(line);
}
