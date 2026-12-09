/*
  Breeze Point — ESP32 A (electronics box, on its terminal adapter)
  Wiring guide sections 5–7.

  - Receives distances from NodeMCU B1 (S1–S4, GPIO27) and B2 (S5–S7, GPIO32)
  - Drives fans F1–F7 (GPIO16, 17, 18, 19, 21, 22, 23 -> MOSFET green PWM, 500 Hz)
      distance >= 50 cm -> off,  <= 10 cm -> max,  in between -> faster when closer
  - Sends readings online (Supabase): time, sensor, cell, fan, distance, fan speed
    Time comes from the internet (NTP). No SD card: if Wi-Fi is down longer than
    the in-memory queue lasts (~7 min when busy), the oldest readings are lost.

  Fan control runs on its own and never waits for Wi-Fi: uploads run in a
  separate task on the other CPU core.

  Before uploading:
    1. Copy secrets.example.h to secrets.h and fill in Wi-Fi + Supabase.
    2. Fill in CELLS[] and MIN_RUN_PERCENT in config.h.
    3. Disconnect the red wire to 5V/VIN before plugging in the laptop (keep GND).
  Board: "ESP32 Dev Module". Serial Monitor 115200 baud shows live status.
*/

#include <Arduino.h>
#include <WiFi.h>
#include <WiFiMulti.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <sys/time.h>
#include <time.h>

#include "config.h"
#include "link.h"
#include "fan_control.h"
#if __has_include("secrets.h")
#include "secrets.h"
#else
#error "secrets.h missing: copy secrets.example.h to secrets.h and fill it in"
#endif

// ---------- Shared state ----------
struct Record {
  uint32_t ms;     // millis() when measured; turned into a real time at upload
  uint8_t sensor;  // 0..6 = S1..S7
  uint8_t pct;     // fan speed %
  float cm;        // filtered distance, -1 = nothing
};

QueueHandle_t recordQueue;
volatile uint32_t droppedRecords = 0;
volatile uint32_t linkLinesOk[2] = {0, 0};
volatile uint32_t linkLinesBad = 0;
volatile uint32_t linkRoundsMissed[2] = {0, 0};
volatile bool linkUp[2] = {false, false};

// ---------- Control state (loop task only) ----------
FanControl fans[NUM_FANS];
Median3 dist[NUM_FANS];
uint32_t lastLogMs[NUM_FANS] = {0};
uint32_t lastLineMs[2] = {0, 0};
int32_t lastRound[2] = {-1, -1};
LineReader readers[2];
HardwareSerial& link1 = Serial1;
HardwareSerial& link2 = Serial2;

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

// ---------- Records ----------
void queueRecord(uint8_t sensor, float cm, uint8_t pct, uint32_t now) {
  Record r{now, sensor, pct, cm};
  if (xQueueSend(recordQueue, &r, 0) != pdTRUE) {
    Record old;
    xQueueReceive(recordQueue, &old, 0);  // full: drop the oldest
    xQueueSend(recordQueue, &r, 0);
    droppedRecords = droppedRecords + 1;
  }
}

// ---------- Link ----------
void handleLine(const char* line, uint32_t now) {
  LinkMsg m;
  if (!parseLinkLine(line, m)) { linkLinesBad = linkLinesBad + 1; return; }
  uint8_t b = m.board - 1;               // mapped by the ID in the message, so swapped
  uint8_t first = (b == 0) ? 0 : 4;      // link wires still go to the right fans
  for (uint8_t i = 0; i < m.count; i++) dist[first + i].add(m.cm[i]);
  if (lastRound[b] >= 0) {
    uint16_t gap = (uint16_t)(m.round - (uint16_t)lastRound[b]);
    if (gap > 1 && gap < 1000) linkRoundsMissed[b] = linkRoundsMissed[b] + gap - 1;
  }
  lastRound[b] = m.round;
  lastLineMs[b] = now;
  linkLinesOk[b] = linkLinesOk[b] + 1;
}

void readLink(HardwareSerial& port, LineReader& rd, uint32_t now) {
  while (port.available()) {
    if (rd.feed((char)port.read())) handleLine(rd.buf, now);
  }
}

// ---------- Time ----------
bool timeSynced() { return time(nullptr) > 1700000000; }

uint64_t epochMsNow() {
  struct timeval tv;
  gettimeofday(&tv, nullptr);
  return (uint64_t)tv.tv_sec * 1000 + tv.tv_usec / 1000;
}

void isoTime(uint64_t epochMs, char* out, size_t n) {
  time_t s = epochMs / 1000;
  struct tm t;
  gmtime_r(&s, &t);
  snprintf(out, n, "%04d-%02d-%02dT%02d:%02d:%02d.%03uZ", t.tm_year + 1900, t.tm_mon + 1,
           t.tm_mday, t.tm_hour, t.tm_min, t.tm_sec, (unsigned)(epochMs % 1000));
}

// ---------- Upload task (core 0) ----------
WiFiMulti wifiMulti;
const bool uploadConfigured = strstr(SUPABASE_URL, "YOUR-PROJECT") == nullptr;

int postJson(const char* table, const String& body) {
  WiFiClientSecure client;
  client.setInsecure();  // no certificate check: keeps working if the CA changes during the show
  HTTPClient http;
  http.setTimeout(10000);
  String url = String(SUPABASE_URL) + "/rest/v1/" + table;
  if (!http.begin(client, url)) return -1;
  http.addHeader("Content-Type", "application/json");
  http.addHeader("apikey", SUPABASE_KEY);
  http.addHeader("Authorization", String("Bearer ") + SUPABASE_KEY);
  http.addHeader("Prefer", "return=minimal");
  int code = http.POST(body);
  http.end();
  return code;
}

void uploadTask(void*) {
  wifiMulti.addAP(WIFI1_SSID, WIFI1_PASS);
  wifiMulti.addAP(WIFI2_SSID, WIFI2_PASS);
  bool ntpStarted = false;
  Record batch[UPLOAD_BATCH_MAX];
  uint16_t batchLen = 0;
  uint32_t lastUpload = 0, lastHeartbeat = 0;
  char ts[32];

  for (;;) {
    if (wifiMulti.run(5000) != WL_CONNECTED) { vTaskDelay(pdMS_TO_TICKS(1000)); continue; }
    if (!ntpStarted) { configTime(0, 0, "pool.ntp.org", "time.google.com"); ntpStarted = true; }
    if (!timeSynced() || !uploadConfigured) { vTaskDelay(pdMS_TO_TICKS(500)); continue; }

    uint32_t now = millis();

    // Heartbeat: shows later when the system was running and how healthy it was
    if (lastHeartbeat == 0 || now - lastHeartbeat >= HEARTBEAT_MS) {
      lastHeartbeat = now;
      isoTime(epochMsNow(), ts, sizeof(ts));
      String hb;
      hb.reserve(300);
      hb += "{\"ts\":\""; hb += ts;
      hb += "\",\"uptime_s\":"; hb += now / 1000;
      hb += ",\"wifi_ssid\":\""; hb += WiFi.SSID();
      hb += "\",\"wifi_rssi\":"; hb += WiFi.RSSI();
      hb += ",\"link_b1_ok\":"; hb += linkUp[0] ? "true" : "false";
      hb += ",\"link_b2_ok\":"; hb += linkUp[1] ? "true" : "false";
      hb += ",\"lines_b1\":"; hb += linkLinesOk[0];
      hb += ",\"lines_b2\":"; hb += linkLinesOk[1];
      hb += ",\"lines_bad\":"; hb += linkLinesBad;
      hb += ",\"dropped_records\":"; hb += droppedRecords;
      hb += ",\"queued_records\":"; hb += (uint32_t)uxQueueMessagesWaiting(recordQueue);
      hb += "}";
      int code = postJson("heartbeat", hb);
      if (code < 200 || code >= 300) Serial.printf("[upload] heartbeat failed: %d\n", code);
    }

    // Readings: top up the batch, send it every UPLOAD_EVERY_MS (sooner if it's full)
    Record r;
    while (batchLen < UPLOAD_BATCH_MAX && xQueueReceive(recordQueue, &r, 0) == pdTRUE) batch[batchLen++] = r;
    bool due = now - lastUpload >= UPLOAD_EVERY_MS || batchLen == UPLOAD_BATCH_MAX;
    if (batchLen > 0 && due) {
      uint64_t nowEpoch = epochMsNow();
      uint32_t nowMs = millis();
      String body;
      body.reserve(batchLen * 120 + 4);
      body += "[";
      for (uint16_t i = 0; i < batchLen; i++) {
        const Record& x = batch[i];
        isoTime(nowEpoch - (nowMs - x.ms), ts, sizeof(ts));
        char row[160];
        snprintf(row, sizeof(row),
                 "%s{\"ts\":\"%s\",\"sensor\":\"S%u\",\"cell\":\"%s\",\"fan\":\"F%u\","
                 "\"distance_cm\":%s,\"fan_pct\":%u}",
                 i ? "," : "", ts, x.sensor + 1, CELLS[x.sensor], x.sensor + 1,
                 x.cm < 0 ? "null" : String(x.cm, 1).c_str(), x.pct);
        body += row;
      }
      body += "]";
      int code = postJson("readings", body);
      lastUpload = now;
      if (code >= 200 && code < 300) batchLen = 0;  // sent; otherwise keep it and retry
      else { Serial.printf("[upload] readings failed: %d (%u kept)\n", code, batchLen); vTaskDelay(pdMS_TO_TICKS(3000)); }
    }
    vTaskDelay(pdMS_TO_TICKS(200));
  }
}

// ---------- Setup / loop (core 1) ----------
void setup() {
  Serial.begin(115200);
  for (uint8_t i = 0; i < NUM_FANS; i++) { pwmSetup(i); pwmWrite(i, 0); }
  link1.begin(LINK_BAUD, SERIAL_8N1, LINK_B1_RX_PIN, -1);  // receive only
  link2.begin(LINK_BAUD, SERIAL_8N1, LINK_B2_RX_PIN, -1);
  recordQueue = xQueueCreate(RECORD_QUEUE_LEN, sizeof(Record));
  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);
  xTaskCreatePinnedToCore(uploadTask, "upload", 12288, nullptr, 1, nullptr, 0);
  Serial.println("\nBreeze Point ESP32 A");
  if (!uploadConfigured) Serial.println("[upload] SUPABASE_URL not set: running offline (fans only)");
}

void loop() {
  uint32_t now = millis();
  readLink(link1, readers[0], now);
  readLink(link2, readers[1], now);

  static uint32_t lastControl = 0;
  if (now - lastControl >= 20) {
    lastControl = now;
    linkUp[0] = lastLineMs[0] && now - lastLineMs[0] < LINK_TIMEOUT_MS;
    linkUp[1] = lastLineMs[1] && now - lastLineMs[1] < LINK_TIMEOUT_MS;

    for (uint8_t i = 0; i < NUM_FANS; i++) {
      bool ok = linkUp[i < 4 ? 0 : 1];
      float d = ok ? dist[i].get() : -1;
      pwmWrite(i, fans[i].update(d, ok, now));

      // Log while someone is in front of this sensor
      if (ok && d > 0 && d < LOG_MAX_CM && now - lastLogMs[i] >= LOG_INTERVAL_MS) {
        lastLogMs[i] = now;
        queueRecord(i, d, fans[i].percent(), now);
      }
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
    Serial.printf("B1 %s B2 %s | wifi %s | queue %u drop %u\n",
                  linkUp[0] ? "ok" : "DOWN", linkUp[1] ? "ok" : "DOWN",
                  WiFi.status() == WL_CONNECTED ? "ok" : "--",
                  (unsigned)uxQueueMessagesWaiting(recordQueue), (unsigned)droppedRecords);
  }
  delay(1);
}
