/*
  Breeze Point — ESP32 A (electronics box, on its terminal adapter)
  Wiring guide sections 5–7. Sensors and fans only: no Wi-Fi yet.

  - Receives distances from NodeMCU B1 (S1–S4, GPIO27) and B2 (S5–S7, GPIO32)
  - Drives fans F1–F7 (GPIO16, 17, 18, 19, 21, 22, 23 -> MOSFET green PWM, 500 Hz)
      distance >= 50 cm -> off,  <= 10 cm -> max,  in between -> faster when closer
  - Serial Monitor (115200 baud) shows every sensor's distance and fan speed each second.

  Before uploading:
    1. Set MIN_RUN_PERCENT in config.h (from the Stage 4 test).
    2. Disconnect the red wire to 5V/VIN before plugging in the laptop (keep GND).
  Board: "ESP32 Dev Module".
*/

#include <Arduino.h>
#include "config.h"
#include "link.h"
#include "fan_control.h"

FanControl fans[NUM_FANS];
Median3 dist[NUM_FANS];
uint32_t lastLineMs[2] = {0, 0};
int32_t lastRound[2] = {-1, -1};
uint32_t linesOk[2] = {0, 0};
uint32_t linesBad = 0;
uint32_t roundsMissed[2] = {0, 0};
bool linkUp[2] = {false, false};
LineReader readers[2];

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
  LinkMsg m;
  if (!parseLinkLine(line, m)) { linesBad++; return; }
  uint8_t b = m.board - 1;               // mapped by the ID in the message, so swapped
  uint8_t first = (b == 0) ? 0 : 4;      // link wires still go to the right fans
  for (uint8_t i = 0; i < m.count; i++) dist[first + i].add(m.cm[i]);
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

// ---------- Setup / loop ----------
void setup() {
  Serial.begin(115200);
  for (uint8_t i = 0; i < NUM_FANS; i++) { pwmSetup(i); pwmWrite(i, 0); }
  Serial1.begin(LINK_BAUD, SERIAL_8N1, LINK_B1_RX_PIN, -1);  // receive only
  Serial2.begin(LINK_BAUD, SERIAL_8N1, LINK_B2_RX_PIN, -1);
  Serial.println("\nBreeze Point ESP32 A (sensors + fans)");
}

void loop() {
  uint32_t now = millis();
  readLink(Serial1, readers[0], now);
  readLink(Serial2, readers[1], now);

  static uint32_t lastControl = 0;
  if (now - lastControl >= 20) {
    lastControl = now;
    linkUp[0] = lastLineMs[0] && now - lastLineMs[0] < LINK_TIMEOUT_MS;
    linkUp[1] = lastLineMs[1] && now - lastLineMs[1] < LINK_TIMEOUT_MS;
    for (uint8_t i = 0; i < NUM_FANS; i++) {
      bool ok = linkUp[i < 4 ? 0 : 1];
      float d = ok ? dist[i].get() : -1;
      pwmWrite(i, fans[i].update(d, ok, now));
    }
  }

  // Live status on USB every second
  static uint32_t lastPrint = 0;
  if (now - lastPrint >= 1000) {
    lastPrint = now;
    for (uint8_t i = 0; i < NUM_FANS; i++) {
      float d = dist[i].get();
      if (d < 0) Serial.printf("S%u  -- %3d%% | ", i + 1, fans[i].percent());
      else       Serial.printf("S%u %3.0f %3d%% | ", i + 1, d, fans[i].percent());
    }
    Serial.printf("B1 %s B2 %s | bad lines %u, missed B1 %u B2 %u\n",
                  linkUp[0] ? "ok" : "DOWN", linkUp[1] ? "ok" : "DOWN",
                  (unsigned)linesBad, (unsigned)roundsMissed[0], (unsigned)roundsMissed[1]);
  }
  delay(1);
}
