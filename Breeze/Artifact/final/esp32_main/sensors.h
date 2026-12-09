// Reads one HC-SR04 and says why when it can't: distance in cm, or a CODE_* from health.h.
#pragma once
#include <Arduino.h>
#include "config.h"
#include "health.h"

struct Hcsr04 {
  uint8_t trig, echo;
  uint32_t highSince = 0;  // when ECHO was first found HIGH before TRIG (0 = it wasn't)

  void begin() {
    pinMode(trig, OUTPUT);
    digitalWrite(trig, LOW);
    pinMode(echo, INPUT);
  }

  float read() {
    // 1. ECHO should be LOW first. Still HIGH = busy with its last measurement
    //    (some HC-SR04 copies hold it ~200 ms after a missed echo), unless it stays HIGH.
    uint32_t t0 = micros();
    while (digitalRead(echo) == HIGH) {
      if (micros() - t0 > IDLE_WAIT_US) {
        if (highSince == 0) highSince = millis() | 1;
        return (millis() - highSince > STUCK_MS) ? CODE_STUCK : CODE_NO_ECHO;
      }
    }
    highSince = 0;

    // 2. 10 µs TRIG pulse
    digitalWrite(trig, LOW);
    delayMicroseconds(2);
    digitalWrite(trig, HIGH);
    delayMicroseconds(10);
    digitalWrite(trig, LOW);

    // 3. A working sensor raises ECHO within about 0.5–2 ms
    t0 = micros();
    while (digitalRead(echo) == LOW) {
      if (micros() - t0 > START_WAIT_US) return CODE_NO_REPLY;
    }

    // 4. ECHO HIGH time = sound travel time there and back
    uint32_t start = micros();
    while (digitalRead(echo) == HIGH) {
      if (micros() - start > ECHO_TIMEOUT_US) return CODE_NO_ECHO;
    }
    float cm = (micros() - start) * 0.0343f / 2.0f;
    return cm < 2.0f ? CODE_NO_ECHO : cm;
  }
};
