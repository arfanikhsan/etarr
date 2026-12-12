/*
  BREEZE POINT — LIVE DATA SENDER
  ===============================
  Sends what the sensors and fans are doing to your server over Wi-Fi, every 50 ms.

  How it stays out of the exhibition's way:
    - It runs as its own task on core 0. The exhibition code (loop) runs on core 1.
    - It only READS the exhibition's values (distance, fan %, sensor status). It never changes them.
    - If Wi-Fi or the server is down, it quietly keeps retrying. The fans don't notice.

  How it sends: small UDP packets, one line of JSON each. UDP never waits for an answer,
  so a slow network can't hold anything up. A lost packet doesn't matter: the next one,
  50 ms later, carries the complete and newer state.

  Wi-Fi updates (OTA): once this is on the ESP32, you can upload new code over Wi-Fi.
  In the Arduino IDE: Tools -> Port -> "breeze-point at 192.168.x.x" (a network port), then Upload.
  Your laptop must be on the same Wi-Fi as the ESP32. The password is OTA_PASSWORD in secrets.h.

  Blue LED on the ESP32 board (GPIO2):
    fast blink (5x a second)  looking for Wi-Fi
    slow blink (1x a second)  Wi-Fi OK, but can't find the server name (check SERVER_HOST)
    steady on                 Wi-Fi OK, sending data
    flickering                new code arriving over Wi-Fi
    (It can't show anything during a USB upload: the ESP32's own loader runs then, not this code.)

  Serial Monitor: lines starting with "LIVE:" or "OTA:" come from this file.
*/
#pragma once
#include <WiFi.h>
#include <WiFiUdp.h>
#include <ArduinoOTA.h>

#if __has_include("secrets.h")
#include "secrets.h"
#else
#error "secrets.h is missing: copy secrets_example.h, rename the copy to secrets.h, then fill in your Wi-Fi and server."
#endif

// ============ LIVE SETTINGS ============
const int LIVE_SEND_MS = 50;      // someone there or fans running: send every 50 ms
const int LIVE_IDLE_MS = 1000;    // nobody there: send every 1 s to save data (set to 50 to always send every 50 ms)
const int LIVE_INFO_MS = 10000;   // print a "LIVE:" status line this often
const char* OTA_NAME  = "breeze-point";  // name shown in Arduino IDE -> Tools -> Port
const int LIVE_LED    = 2;        // blue on-board LED. Set to -1 to leave it off.

void liveLed(bool on) {
  if (LIVE_LED >= 0) digitalWrite(LIVE_LED, on ? HIGH : LOW);
}

// ============ LIVE STATE ============
WiFiUDP       liveUdp;
IPAddress     liveServerIp;
bool          liveHaveServer = false;
unsigned long liveSent = 0, liveFailed = 0;

// Sensor status for the website: 0 = OK (distance), 1 = OK, nothing in front, 2 = no reply, 3 = ECHO stuck
int liveSensorCode(int s) {
  if (failsInRow[s] >= 5) return lastReading[s] == STUCK ? 3 : 2;
  return smoothDistance(s) > 0 ? 0 : 1;
}

// Is someone there, per sensor? Sensor 1: the echo filter's verdict. Sensor 2: inside its reach
// (starts 2 cm inside, like the fans). The server counts visits and logs data only while someone is there.
bool livePresent2 = false;
void liveUpdatePresence() {
  float d = smoothDistance(1);
  if (d > 0 && d < OFF_CM[1] - 2) livePresent2 = true;
  else if (!(d > 0 && d < OFF_CM[1])) livePresent2 = false;
}

// Is anything happening? Then send fast.
bool liveIsActive() {
  if (person1 || livePresent2) return true;
  for (int f = 0; f < 9; f++) {
    if (fanNow[f] > 0) return true;
  }
  return false;
}

// One message. Example:
// {"key":"...","seq":812,"up":40213,"d":[30.0,-1.0],"st":[0,1],"g":[76,0],"f":[76,76,76,76,0,0,0,0,0],"test":-1,"rssi":-58,"off":[73,50],"full":[10,10],"p":[1,0]}
//   d = distance per sensor in cm (-1 = nobody), st = status code (above), g = group speed %,
//   f = what each fan F1..F9 gets right now %, test = fan being tested (-1 = none), up = ms since power-on,
//   off / full = each sensor's OFF_CM / FULL_CM, so the server and web page use the same reach as the fans,
//   p = someone there per sensor (1 = yes). d for sensor 1 is the person's distance while one is there.
int liveBuildPacket(char* buf, int size, unsigned long seq) {
  int len = snprintf(buf, size,
    "{\"key\":\"%s\",\"seq\":%lu,\"up\":%lu,\"d\":[%.1f,%.1f],\"st\":[%d,%d],\"g\":[%d,%d],"
    "\"f\":[%d,%d,%d,%d,%d,%d,%d,%d,%d],\"test\":%d,\"rssi\":%d,\"off\":[%d,%d],\"full\":[%d,%d],\"p\":[%d,%d]}",
    LIVE_KEY, seq, millis(),
    person1 ? person1Cm : smoothDistance(0), smoothDistance(1), liveSensorCode(0), liveSensorCode(1),
    groupSpeed[0], groupSpeed[1],
    fanNow[0], fanNow[1], fanNow[2], fanNow[3], fanNow[4], fanNow[5], fanNow[6], fanNow[7], fanNow[8],
    testFan, (int)WiFi.RSSI(), OFF_CM[0], OFF_CM[1], FULL_CM[0], FULL_CM[1],
    person1 ? 1 : 0, livePresent2 ? 1 : 0);
  return len < size ? len : size - 1;
}

// Wi-Fi updates: started once, after the first Wi-Fi connection
void liveStartOta() {
  ArduinoOTA.setHostname(OTA_NAME);
  ArduinoOTA.setPassword(OTA_PASSWORD);
  ArduinoOTA.onStart([]() { Serial.println("OTA: new code arriving over Wi-Fi. Don't switch off. The ESP32 restarts when done."); });
  ArduinoOTA.onProgress([](unsigned int done, unsigned int total) {
    static bool on = false;
    static int lastTen = -1;
    on = !on;
    liveLed(on);                                       // flicker while receiving
    int ten = total ? (int)(done * 10ULL / total) : 0;
    if (ten != lastTen) { lastTen = ten; Serial.printf("OTA: %d%%\n", ten * 10); }
  });
  ArduinoOTA.onEnd([]() { Serial.println("OTA: done, restarting ..."); });
  ArduinoOTA.onError([](ota_error_t e) { Serial.printf("OTA: failed (error %d). The old code keeps running; just try again.\n", (int)e); });
  ArduinoOTA.begin();
  Serial.printf("OTA: Wi-Fi updates ready. Arduino IDE -> Tools -> Port -> \"%s at %s\"\n", OTA_NAME, WiFi.localIP().toString().c_str());
}

void liveTask(void*) {
  if (LIVE_LED >= 0) pinMode(LIVE_LED, OUTPUT);
  liveLed(false);
  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);            // Wi-Fi power saving off: steadier 50 ms timing
  WiFi.setAutoReconnect(true);
  WiFi.begin(WIFI_NAME, WIFI_PASSWORD);
  Serial.printf("LIVE: connecting to Wi-Fi \"%s\" ...\n", WIFI_NAME);

  unsigned long seq = 0, lastSend = 0, lastInfo = 0, lastLookup = 0, tick = 0;
  unsigned long lastRetry = millis();
  bool online = false, otaStarted = false;
  char buf[320];
  const TickType_t period = pdMS_TO_TICKS(LIVE_SEND_MS);
  TickType_t wake = xTaskGetTickCount();

  for (;;) {
    // Wait for the next 50 ms tick (if something took long, start fresh instead of bursting)
    if (xTaskGetTickCount() - wake > period) wake = xTaskGetTickCount();
    vTaskDelayUntil(&wake, period);
    unsigned long now = millis();
    tick++;

    // 1. Wi-Fi
    if (WiFi.status() != WL_CONNECTED) {
      liveLed((tick / 2) % 2);       // fast blink: looking for Wi-Fi
      if (online) {
        online = false;
        Serial.println("LIVE: Wi-Fi lost. Fans keep working. Reconnecting ...");
      }
      if (now - lastRetry > 15000) {
        lastRetry = now;
        Serial.printf("LIVE: no Wi-Fi yet. Check WIFI_NAME / WIFI_PASSWORD in secrets.h (2.4 GHz only). Retrying \"%s\" ...\n", WIFI_NAME);
        WiFi.disconnect();
        WiFi.begin(WIFI_NAME, WIFI_PASSWORD);
      }
      continue;
    }
    if (!online) {
      online = true;
      liveHaveServer = false;
      lastLookup = 0;
      Serial.printf("LIVE: Wi-Fi connected. ESP32 IP %s, signal %d dBm\n", WiFi.localIP().toString().c_str(), (int)WiFi.RSSI());
      if (!otaStarted) { liveStartOta(); otaStarted = true; }
    }
    ArduinoOTA.handle();             // listen for a Wi-Fi update (takes over this task while one runs)

    // 2. Server address: look it up once (then every 10 minutes; every 5 s while it fails)
    bool lookupDue = liveHaveServer ? (now - lastLookup > 600000) : (lastLookup == 0 || now - lastLookup > 5000);
    if (lookupDue) {
      lastLookup = now;
      IPAddress ip;
      if (WiFi.hostByName(SERVER_HOST, ip)) {
        if (!liveHaveServer || ip != liveServerIp) {
          Serial.printf("LIVE: sending to %s (%s), UDP port %d\n", SERVER_HOST, ip.toString().c_str(), SERVER_PORT);
        }
        liveServerIp = ip;
        liveHaveServer = true;
      } else if (!liveHaveServer) {
        Serial.printf("LIVE: can't find server \"%s\". Check SERVER_HOST in secrets.h\n", SERVER_HOST);
      }
    }
    if (!liveHaveServer) {
      liveLed((tick / 10) % 2);      // slow blink: Wi-Fi OK, server name not found
      continue;
    }
    liveLed(true);                   // steady: Wi-Fi OK, sending

    // 3. Send: every 50 ms when something is happening, every 1 s when idle
    liveUpdatePresence();
    bool active = liveIsActive();
    if (!active && now - lastSend < (unsigned long)LIVE_IDLE_MS) continue;
    int len = liveBuildPacket(buf, sizeof(buf), ++seq);
    liveUdp.beginPacket(liveServerIp, SERVER_PORT);
    liveUdp.write((const uint8_t*)buf, len);
    if (liveUdp.endPacket()) liveSent++;
    else liveFailed++;
    lastSend = now;

    // 4. Status line now and then
    if (now - lastInfo >= (unsigned long)LIVE_INFO_MS) {
      lastInfo = now;
      Serial.printf("LIVE: %lu sent, %lu failed, signal %d dBm, %s\n", liveSent, liveFailed, (int)WiFi.RSSI(),
                    active ? "someone there: every 50 ms" : "idle: every 1 s");
    }
  }
}

// Called once at the end of setup(). Starts the sender on core 0 and returns immediately.
void liveBegin() {
  xTaskCreatePinnedToCore(liveTask, "live", 6144, NULL, 1, NULL, 0);
}
