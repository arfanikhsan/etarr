/*
  Breeze Point — Fan Tester (test bench, one sensor + one fan)
  Follows "Breeze Point: electronics & wiring guide (final)", sections 3–4.

  Behaviour (Stage 5: distance -> speed)
    distance >= 50 cm  -> fan OFF
    distance <= 10 cm  -> fan at MAX speed
    in between         -> faster the closer you stand, with a ~1.5 s ramp

  Test bench wiring (cable IDs from the guide)
    T1   Laptop USB      -> ESP32 USB (ESP32's only power)
    T2/T4 ESP32 5V/VIN   -> HC-SR04 VCC (via breadboard + rail)
    T3/T5 ESP32 GND      -> HC-SR04 GND (via breadboard - rail)
    T6   ESP32 GPIO13    -> HC-SR04 TRIG (direct)
    T7–T10 HC-SR04 ECHO  -> 1 kΩ -> ESP32 GPIO34, and GPIO34 -> 2 kΩ -> GND
                            NEVER wire ECHO straight to GPIO34.
    T11  ESP32 GPIO16    -> MOSFET module green PWM
    T12  ESP32 GND       -> MOSFET module green GND
    T13–T18 charger 5 V -> XL6009 (set to 9.5 V first) -> MOSFET blue + / − ; fan red -> blue +, fan black -> LOAD

  Serial Monitor: 115200 baud. Works with ESP32 Arduino core 2.x and 3.x.

  STEP_TEST = 1 runs Stage 4 instead: fan steps 0 -> 40 -> 70 -> 100 %, no sensor needed.
  Then type a number 0–100 + Enter in the Serial Monitor to set any speed by hand,
  to find the lowest % where the fan still starts by itself (put it in MIN_RUN_PERCENT).
*/

#define STEP_TEST 0   // 0 = Stage 5 (distance -> speed), 1 = Stage 4 (step test)

// ---------- Pins (guide, section 3) ----------
const int TRIG_PIN = 13;  // T6
const int ECHO_PIN = 34;  // T9, after the 1k/2k divider. Input-only pin: fine for ECHO.
const int FAN_PIN  = 16;  // T11 -> MOSFET green PWM

// ---------- Behaviour ----------
const float DIST_OFF_CM   = 50.0; // at or beyond this: fan off
const float DIST_MAX_CM   = 10.0; // at or closer than this: full speed
const float HYSTERESIS_CM = 2.0;  // turns back on only below 48 cm, so no flicker at 50 cm

const int MIN_RUN_PERCENT = 30;   // lowest % the fan keeps turning at. Measure it in Stage 4.
const int KICK_PERCENT    = 100;  // short full-power start from standstill (0 = no kick)
const int KICK_MS         = 300;
const int RAMP_MS_FULL    = 1500; // time for a 0 -> 100 % change (guide: 1–2 s ramp)
const int NO_PERSON_HOLD_MS = 1500; // keep speed this long if the sensor briefly loses the person

// ---------- PWM (guide: 500 Hz–1 kHz, the module's optocoupler is slow) ----------
const int PWM_FREQ = 500;
const int PWM_RES  = 8;  // duty 0–255
const int PWM_CH   = 0;  // core 2.x only

// ---------- PWM helpers for core 2.x and 3.x ----------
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

int percentToDuty(int p) { return constrain(p, 0, 100) * 255 / 100; }
int dutyToPercent(int d) { return (d * 100 + 127) / 255; }

// ---------- HC-SR04 ----------
// One reading in cm, or -1 if no echo came back.
float readDistanceOnce() {
  digitalWrite(TRIG_PIN, LOW);
  delayMicroseconds(2);
  digitalWrite(TRIG_PIN, HIGH);
  delayMicroseconds(10);
  digitalWrite(TRIG_PIN, LOW);
  unsigned long us = pulseIn(ECHO_PIN, HIGH, 30000); // 30 ms ≈ 5 m
  if (us == 0) return -1;
  return us * 0.0343 / 2.0;
}

// Median of 5 readings: removes the random spikes HC-SR04s are known for.
float readDistance() {
  float r[5];
  int n = 0;
  for (int i = 0; i < 5; i++) {
    float d = readDistanceOnce();
    if (d > 2 && d < 400) r[n++] = d;
    delay(15); // let the last echo die out
  }
  if (n == 0) return -1;
  for (int i = 1; i < n; i++) {
    float v = r[i]; int j = i - 1;
    while (j >= 0 && r[j] > v) { r[j + 1] = r[j]; j--; }
    r[j + 1] = v;
  }
  return r[n / 2];
}

// Distance -> fan % (0 = off, MIN_RUN_PERCENT..100 = running)
int distanceToPercent(float d) {
  if (d <= DIST_MAX_CM) return 100;
  if (d >= DIST_OFF_CM) return 0;
  float t = (DIST_OFF_CM - d) / (DIST_OFF_CM - DIST_MAX_CM); // 0 at 50 cm, 1 at 10 cm
  return MIN_RUN_PERCENT + (int)(t * (100 - MIN_RUN_PERCENT) + 0.5);
}

// ---------- Stage 4: step test ----------
#if STEP_TEST
void setup() {
  Serial.begin(115200);
  pwmSetup();
  pwmWrite(0);
  delay(500);
  Serial.println("\nStage 4 step test: 0 -> 40 -> 70 -> 100 %");
  const int steps[] = {0, 40, 70, 100, 0};
  for (int p : steps) {
    Serial.printf("fan %d %%\n", p);
    pwmWrite(percentToDuty(p));
    delay(4000);
  }
  Serial.println("Done. Type 0–100 + Enter to set a speed. Start low and go up");
  Serial.println("to find the lowest % where the fan starts by itself.");
}

void loop() {
  if (Serial.available()) {
    int p = Serial.parseInt();
    while (Serial.available()) Serial.read();
    p = constrain(p, 0, 100);
    pwmWrite(percentToDuty(p));
    Serial.printf("fan %d %%\n", p);
  }
}

// ---------- Stage 5: distance -> speed ----------
#else
int currentDuty = 0;
bool fanOn = false;
unsigned long lastSeenMs = 0;
unsigned long lastLoopMs = 0;

void setup() {
  Serial.begin(115200);
  pinMode(TRIG_PIN, OUTPUT);
  pinMode(ECHO_PIN, INPUT);
  digitalWrite(TRIG_PIN, LOW);
  pwmSetup();
  pwmWrite(0);
  delay(500);
  Serial.println("\nBreeze Point fan tester (Stage 5)");
  Serial.println("distance_cm\tfan_%");
  lastLoopMs = millis();
}

void loop() {
  float d = readDistance();
  unsigned long now = millis();
  unsigned long dt = now - lastLoopMs;
  lastLoopMs = now;

  if (d > 0 && d < DIST_OFF_CM) lastSeenMs = now;
  bool personGone = (now - lastSeenMs) > NO_PERSON_HOLD_MS;

  int targetPercent;
  if (d < 0) {
    // No echo: keep the current speed briefly, then switch off
    targetPercent = personGone ? 0 : dutyToPercent(currentDuty);
  } else if (!fanOn && d >= DIST_OFF_CM - HYSTERESIS_CM) {
    targetPercent = 0;
  } else {
    targetPercent = distanceToPercent(d);
  }
  int targetDuty = percentToDuty(targetPercent);

  // Start from standstill with a short kick so the motor actually turns
  if (!fanOn && targetDuty > 0) {
    if (KICK_PERCENT > 0) {
      pwmWrite(percentToDuty(KICK_PERCENT));
      delay(KICK_MS);
    }
    currentDuty = max(targetDuty, percentToDuty(MIN_RUN_PERCENT));
    fanOn = true;
  }

  // Time-based ramp: a full 0 -> 100 % change takes RAMP_MS_FULL
  int step = max(1, (int)(255L * dt / RAMP_MS_FULL));
  if (currentDuty < targetDuty) currentDuty = min(currentDuty + step, targetDuty);
  else if (currentDuty > targetDuty) currentDuty = max(currentDuty - step, targetDuty);

  // Below the stall point while slowing to off: just stop
  if (targetDuty == 0 && currentDuty < percentToDuty(MIN_RUN_PERCENT)) currentDuty = 0;
  if (currentDuty == 0) fanOn = false;

  pwmWrite(currentDuty);

  if (d < 0) Serial.print("--");
  else Serial.print(d, 1);
  Serial.print('\t');
  Serial.println(dutyToPercent(currentDuty));
}
#endif
