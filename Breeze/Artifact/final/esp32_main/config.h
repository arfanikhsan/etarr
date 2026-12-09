// Breeze Point — ESP32 settings. Change values here, not in the code.
// Plan: 2 HC-SR04 sensors wired straight to the ESP32, 9 fans in two groups.
#pragma once
#include <stdint.h>

// ---------- Sensors (HC-SR04 #1 and #2) ----------
const uint8_t NUM_SENSORS = 2;
const uint8_t TRIG_PINS[NUM_SENSORS] = {13, 33};  // direct, no resistor
const uint8_t ECHO_PINS[NUM_SENSORS] = {34, 35};  // through a 1k/2k divider (ECHO is 5 V!)

// ---------- Fans ----------
const uint8_t NUM_FANS = 9;
const uint8_t FAN_PINS[NUM_FANS]   = {16, 17, 18, 19, 21, 22, 23, 25, 26}; // F1..F9 -> MOSFET green PWM
const uint8_t FAN_SENSOR[NUM_FANS] = { 0,  0,  0,  0,  1,  1,  1,  1,  1}; // 0 = sensor 1, 1 = sensor 2
                                                                           // sensor 1: F1–F4, sensor 2: F5–F9
// Step-ups: only 7 XL6009 for 9 fans, so two pairs share one (about 2.5 A from 5 V each,
// under the XL6009's 4 A limit). Every fan still has its own MOSFET module.
//   XL1 F1 | XL2 F2 | XL3 F3+F4 | XL4 F5 | XL5 F6 | XL6 F7 | XL7 F8+F9
const uint8_t NUM_STEPUPS = 7;
const uint8_t FAN_STEPUP[NUM_FANS] = {1, 2, 3, 3, 4, 5, 6, 7, 7}; // XL number of each fan F1..F9

const uint32_t START_STAGGER_MS = 150; // fans of a group start one after another, not all at once
                                       // (gentler on the power supply and fuses). Fans sharing a
                                       // step-up are spaced further, so their start kicks never overlap.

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

// ---------- Sensor timing ----------
const uint32_t SENSOR_SLOT_MS  = 60;    // sensors fire one after the other, 60 ms apart (no crosstalk)
const uint32_t START_WAIT_US   = 10000; // ECHO must go HIGH this soon after TRIG, or the sensor isn't answering
const uint32_t ECHO_TIMEOUT_US = 25000; // ≈ 4.3 m; longer = nothing in front
const uint32_t IDLE_WAIT_US    = 5000;  // ECHO should be LOW before TRIG
const uint32_t STUCK_MS        = 1500;  // ECHO HIGH before every TRIG this long = really stuck

// ---------- Debug / tests ----------
const bool     STARTUP_FAN_TEST = true;  // at power-on, run each fan F1..F9 in turn (checks every MOSFET + fan)
const uint32_t TEST_STEP_MS     = 2000;  // how long each fan / step runs in a test
const uint32_t STATUS_EVERY_MS  = 2000;  // full sensor + fan report on USB this often
