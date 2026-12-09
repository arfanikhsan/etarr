// Distance -> fan speed for one fan. Pure logic: no hardware calls, so it can be tested anywhere.
#pragma once
#include <stdint.h>
#include "config.h"

inline int percentToDuty(int p) { return (p < 0 ? 0 : p > 100 ? 100 : p) * 255 / 100; }
inline int dutyToPercent(int d) { return (d * 100 + 127) / 255; }

// Median of the last 3 readings: removes single spikes and single missed echoes.
struct Median3 {
  float v[3] = {-1, -1, -1};
  uint8_t i = 0;
  void add(float x) { v[i] = x; i = (i + 1) % 3; }
  float get() const {
    // a missed echo (-1) counts as "far away"
    float a = v[0] < 0 ? 9999 : v[0], b = v[1] < 0 ? 9999 : v[1], c = v[2] < 0 ? 9999 : v[2];
    float m = a > b ? (b > c ? b : (a > c ? c : a)) : (a > c ? a : (b > c ? c : b));
    return m >= 9999 ? -1 : m;
  }
};

struct FanControl {
  int duty = 0;            // what the MOSFET gets now, 0–255
  bool on = false;
  uint32_t kickUntil = 0;
  uint32_t lastSeenMs = 0; // last time someone was inside DIST_OFF_CM
  uint32_t lastMs = 0;
  uint32_t startDelayMs = 0;  // wait this long before starting (staggers a group's fans)
  uint32_t wantSince = 0;     // when the sensor first asked this fan to start

  static int distanceToPercent(float d) {
    if (d <= DIST_MAX_CM) return 100;
    if (d >= DIST_OFF_CM) return 0;
    float t = (DIST_OFF_CM - d) / (DIST_OFF_CM - DIST_MAX_CM);
    return MIN_RUN_PERCENT + (int)(t * (100 - MIN_RUN_PERCENT) + 0.5f);
  }

  // d = filtered distance in cm (-1 = nothing). linkOk = false forces the fan off.
  // Returns the duty to write to the pin.
  int update(float d, bool linkOk, uint32_t now) {
    uint32_t dt = now - lastMs;
    lastMs = now;

    bool near = d > 0 && d < DIST_OFF_CM;
    if (near) lastSeenMs = now;

    int targetPct;
    if (!linkOk) targetPct = 0;
    else if (!near) targetPct = (on && now - lastSeenMs < NO_PERSON_HOLD_MS) ? dutyToPercent(duty) : 0;
    else if (!on && d >= DIST_OFF_CM - HYSTERESIS_CM) targetPct = 0;
    else targetPct = distanceToPercent(d);
    int target = percentToDuty(targetPct);

    if (!on) {                               // staggered start
      if (target == 0) wantSince = 0;
      else {
        if (wantSince == 0) wantSince = now | 1;
        if (now - wantSince < startDelayMs) return 0;
      }
    }

    if (!on && target > 0) {                 // start from standstill
      on = true;
      duty = target > percentToDuty(MIN_RUN_PERCENT) ? target : percentToDuty(MIN_RUN_PERCENT);
      if (KICK_PERCENT > 0) kickUntil = now + KICK_MS;
    }

    int step = (int)(255UL * dt / RAMP_MS_FULL);
    if (step < 1) step = 1;
    if (duty < target) duty = duty + step > target ? target : duty + step;
    else if (duty > target) duty = duty - step < target ? target : duty - step;

    if (target == 0 && duty < percentToDuty(MIN_RUN_PERCENT)) duty = 0;  // below stall: stop
    if (duty == 0) { on = false; kickUntil = 0; wantSince = 0; }

    if (on && (int32_t)(kickUntil - now) > 0) return percentToDuty(KICK_PERCENT);
    return duty;
  }

  int percent() const { return dutyToPercent(duty); }
};
