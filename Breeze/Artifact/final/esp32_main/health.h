// Sensor result codes and health over the last 8 readings. Pure logic.
#pragma once
#include <stdint.h>

const float CODE_NO_ECHO  = -1;  // working, nothing in front
const float CODE_NO_REPLY = -2;  // sensor never answered: not connected
const float CODE_STUCK    = -3;  // ECHO always HIGH

enum Health : uint8_t { H_UNKNOWN, H_WORKING, H_UNSTABLE, H_NOT_CONNECTED };

struct SensorHealth {
  static const uint8_t N = 8;
  float v[N];
  uint8_t count = 0, idx = 0;
  float last = CODE_NO_ECHO;

  void add(float x) { v[idx] = x; idx = (idx + 1) % N; if (count < N) count++; last = x; }

  static bool isFault(float x) { return x == CODE_NO_REPLY || x == CODE_STUCK; }

  Health get() const {
    if (count == 0) return H_UNKNOWN;
    uint8_t faults = 0;
    for (uint8_t k = 0; k < count; k++) if (isFault(v[k])) faults++;
    if (faults == count) return H_NOT_CONNECTED;
    if (faults >= 2) return H_UNSTABLE;  // one glitch in 8 is ignored
    return H_WORKING;
  }

  const char* text() const {
    switch (get()) {
      case H_UNKNOWN:  return "no data yet";
      case H_UNSTABLE: return "UNSTABLE: drops out now and then. Loose wire?";
      case H_NOT_CONNECTED:
        return last == CODE_STUCK ? "NOT CONNECTED: ECHO always HIGH. Check the ECHO wire and divider; unplug sensor 5V briefly"
                                  : "NOT CONNECTED: no reply. Check sensor 5V, GND, TRIG, ECHO and the divider";
      default: return last > 0 ? "OK" : (isFault(last) ? "OK (one glitch)" : "OK, nothing in front");
    }
  }
};
