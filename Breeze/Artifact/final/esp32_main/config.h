// Breeze Point — ESP32 A settings. Change values here, not in the code.
#pragma once
#include <stdint.h>

// ---------- Fans (wiring guide section 7: ESP32 A pin table) ----------
const uint8_t NUM_FANS = 7;
const uint8_t FAN_PINS[NUM_FANS] = {16, 17, 18, 19, 21, 22, 23}; // F1..F7 green PWM

// Cell of each fan/sensor pair, S1..S7 (columns A–D left to right, rows 1–6 top to bottom).
// Fill in from the cell map. When a fan moves, move its sensor and change it here.
const char* const CELLS[NUM_FANS] = {"??", "??", "??", "??", "??", "??", "??"};

// ---------- Link from the NodeMCUs ----------
const uint8_t  LINK_B1_RX_PIN = 27;   // B1 TX -> link cable blue
const uint8_t  LINK_B2_RX_PIN = 32;   // B2 TX -> link cable white-blue
const uint32_t LINK_BAUD      = 9600; // must match nodemcu_sensors.ino
const uint32_t LINK_TIMEOUT_MS = 2000; // no valid line this long -> that board's fans off

// ---------- Distance -> speed ----------
const float DIST_OFF_CM   = 50.0; // at or beyond: fan off
const float DIST_MAX_CM   = 10.0; // at or closer: full speed
const float HYSTERESIS_CM = 2.0;  // turns back on only below 48 cm (no flicker at 50 cm)

const int      MIN_RUN_PERCENT   = 30;   // from the Stage 4 test: lowest % the fans keep turning at
const int      KICK_PERCENT      = 100;  // short full-power start from standstill (0 = off)
const uint32_t KICK_MS           = 300;
const uint32_t RAMP_MS_FULL      = 1500; // 0 -> 100 % takes this long (guide: 1–2 s)
const uint32_t NO_PERSON_HOLD_MS = 1000; // keep speed this long if the sensor briefly loses the person

// PWM: 500 Hz–1 kHz, the MOSFET modules' optocouplers are slow
const uint32_t PWM_FREQ = 500;
const uint8_t  PWM_RES  = 8;

// ---------- Data ----------
const float    LOG_MAX_CM       = 150.0; // someone within this distance counts as present and is logged
const uint32_t LOG_INTERVAL_MS  = 1000;  // one record per present sensor per second
const uint32_t UPLOAD_EVERY_MS  = 5000;  // send a batch this often
const uint16_t UPLOAD_BATCH_MAX = 60;    // max records per request
const uint16_t RECORD_QUEUE_LEN = 3000;  // ~7 min of all 7 sensors busy, if Wi-Fi drops
const uint32_t HEARTBEAT_MS     = 60000; // status row every minute (shows data gaps later)
