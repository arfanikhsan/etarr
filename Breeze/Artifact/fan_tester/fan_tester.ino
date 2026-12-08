/*
  Breeze Point — Fan Tester
  ESP32 + HC-SR04: the closer a person stands, the faster the fan.

    distance >= 50 cm  -> fan OFF
    distance <= 10 cm  -> fan at MAX speed
    in between         -> speed rises smoothly as the person gets closer

  Wiring (see readme.md for the full diagram)
    HC-SR04 VCC  -> 5V (VIN)
    HC-SR04 GND  -> GND
    HC-SR04 TRIG -> GPIO 5
    HC-SR04 ECHO -> GPIO 18 through a divider (1k from ECHO, 2k to GND)
                    ECHO outputs 5 V; the ESP32 pin only takes 3.3 V.
    FAN PWM      -> GPIO 25 (to MOSFET gate, or to the blue PWM wire of a 4-pin PC fan)

  Open Serial Monitor at 115200 baud to see distance and fan speed.
  Works with ESP32 Arduino core 2.x and 3.x.
*/

// ---------- Pins ----------
const int TRIG_PIN = 5;
const int ECHO_PIN = 18;
const int FAN_PIN  = 25;

// ---------- Behaviour (change these to tune the test) ----------
const float DIST_OFF_CM = 50.0;  // at or beyond this: fan off
const float DIST_MAX_CM = 10.0;  // at or closer than this: full speed
const float HYSTERESIS_CM = 2.0; // fan turns back on only below 48 cm, so it doesn't flicker at 50

const int MIN_RUN_PERCENT = 30;  // lowest speed where the fan still spins (raise it if the fan hums but stalls)
const int KICK_PERCENT    = 100; // short full-power kick to start the fan from standstill
const int KICK_MS         = 300;
const int RAMP_STEP       = 10;  // max change in duty (0-255) per loop: smooths speed changes

const int NO_PERSON_TIMEOUT_MS = 1500; // fan stays on this long after the sensor loses the person

// ---------- PWM ----------
const int PWM_FREQ = 25000; // 25 kHz: silent, and the standard for 4-pin PC fans
const int PWM_RES  = 8;     // duty 0-255
const int PWM_CH   = 0;     // only used on core 2.x

// ---------- State ----------
int currentDuty = 0;
int targetDuty  = 0;
bool fanOn = false;
unsigned long lastSeenMs = 0;

void pwmSetup() {
#if defined(ESP_ARDUINO_VERSION_MAJOR) && ESP_ARDUINO_VERSION_MAJOR >= 3
  ledcAttach(FAN_PIN, PWM_FREQ, PWM_RES);
#else
  ledcSetup(PWM_CH, PWM_FREQ, PWM_RES);
  ledcAttachPin(FAN_PIN, PWM_CH);
#endif
}

void pwmWrite(int duty) {
#if defined(ESP_ARDUINO_VERSION_MAJOR) && ESP_ARDUINO_VERSION_MAJOR >= 3
  ledcWrite(FAN_PIN, duty);
#else
  ledcWrite(PWM_CH, duty);
#endif
}

// One HC-SR04 reading in cm. Returns -1 if nothing echoed back.
float readDistanceOnce() {
  digitalWrite(TRIG_PIN, LOW);
  delayMicroseconds(2);
  digitalWrite(TRIG_PIN, HIGH);
  delayMicroseconds(10);
  digitalWrite(TRIG_PIN, LOW);

  unsigned long us = pulseIn(ECHO_PIN, HIGH, 30000); // 30 ms ≈ 5 m max
  if (us == 0) return -1;
  return us * 0.0343 / 2.0; // speed of sound 343 m/s, there and back
}

// Median of 5 readings: throws away the random spikes the HC-SR04 is known for.
float readDistance() {
  float r[5];
  int n = 0;
  for (int i = 0; i < 5; i++) {
    float d = readDistanceOnce();
    if (d > 0 && d < 400) r[n++] = d;
    delay(12); // let the previous echo die out
  }
  if (n == 0) return -1;
  for (int i = 1; i < n; i++) {           // small insertion sort
    float v = r[i]; int j = i - 1;
    while (j >= 0 && r[j] > v) { r[j + 1] = r[j]; j--; }
    r[j + 1] = v;
  }
  return r[n / 2];
}

// Distance -> fan percent (0 = off, MIN_RUN_PERCENT..100 = running)
int distanceToPercent(float d) {
  if (d < 0) return 0;
  if (d <= DIST_MAX_CM) return 100;
  if (d >= DIST_OFF_CM) return 0;
  float t = (DIST_OFF_CM - d) / (DIST_OFF_CM - DIST_MAX_CM); // 0 at 50 cm, 1 at 10 cm
  return MIN_RUN_PERCENT + (int)(t * (100 - MIN_RUN_PERCENT) + 0.5);
}

int percentToDuty(int p) { return map(p, 0, 100, 0, 255); }

void setup() {
  Serial.begin(115200);
  pinMode(TRIG_PIN, OUTPUT);
  pinMode(ECHO_PIN, INPUT);
  digitalWrite(TRIG_PIN, LOW);
  pwmSetup();
  pwmWrite(0);
  Serial.println();
  Serial.println("Breeze Point fan tester");
  Serial.println("distance_cm\tpercent\tduty");
}

void loop() {
  float d = readDistance();
  unsigned long now = millis();

  if (d > 0 && d < DIST_OFF_CM) lastSeenMs = now;

  // Lost the echo for a moment? Keep the last speed briefly instead of cutting out.
  bool personGone = (now - lastSeenMs) > NO_PERSON_TIMEOUT_MS;

  int percent;
  if (d < 0) {
    percent = personGone ? 0 : (currentDuty * 100 / 255);
  } else if (!fanOn && d >= DIST_OFF_CM - HYSTERESIS_CM) {
    percent = 0; // still off until the person is clearly inside 48 cm
  } else {
    percent = distanceToPercent(d);
  }

  targetDuty = percentToDuty(percent);

  // Starting from standstill: short kick so the motor actually spins up
  if (!fanOn && targetDuty > 0) {
    pwmWrite(percentToDuty(KICK_PERCENT));
    delay(KICK_MS);
    currentDuty = max(targetDuty, percentToDuty(MIN_RUN_PERCENT));
    fanOn = true;
  }

  // Ramp toward the target
  if (currentDuty < targetDuty) currentDuty = min(currentDuty + RAMP_STEP, targetDuty);
  else if (currentDuty > targetDuty) currentDuty = max(currentDuty - RAMP_STEP, targetDuty);

  // Below the stall point, just switch off
  if (targetDuty == 0 && currentDuty < percentToDuty(MIN_RUN_PERCENT)) currentDuty = 0;
  if (currentDuty == 0) fanOn = false;

  pwmWrite(currentDuty);

  if (d < 0) Serial.print("--");
  else Serial.print(d, 1);
  Serial.print('\t');
  Serial.print(currentDuty * 100 / 255);
  Serial.print("%\t");
  Serial.println(currentDuty);
}
