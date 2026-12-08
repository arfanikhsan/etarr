# Fan Tester: HC-SR04 sets fan speed (test bench)

One sensor, one converted E27 fan, no power supply. Wiring, safety rules and stages follow [`../../wiring_guide.md`](../../wiring_guide.md) (sections 2–4).

| Distance | Fan |
|---|---|
| 50 cm or more | **Off** |
| 48 → 10 cm | Faster the closer you stand (starts at `MIN_RUN_PERCENT`, 30% by default) |
| 10 cm or less | **Max speed** |

- The fan only switches back on below 48 cm, so it doesn't flicker for someone standing at 50 cm.
- Speed changes ramp over about 1 s (guide: 1–2 s, no sudden jumps).
- If the sensor misses the person for a moment, the fan holds its speed for 1.5 s before stopping.
- PWM is **500 Hz**, because the MOSFET module's optocoupler is slow (guide: 500 Hz–1 kHz).

## Pins

| ESP32 pin | Goes to | Cable ID |
|---|---|---|
| 5V / VIN | HC-SR04 VCC (via breadboard + rail) | T2, T4 |
| GND | HC-SR04 GND (via breadboard − rail) | T3, T5 |
| GPIO13 | HC-SR04 TRIG, direct | T6 |
| GPIO34 | HC-SR04 ECHO **through the divider**: ECHO → 1 kΩ → GPIO34, GPIO34 → 2 kΩ → GND | T7–T10 |
| GPIO16 | MOSFET module green **PWM** | T11 |
| GND | MOSFET module green **GND** | T12 |

Fan side (no ESP32 involved): charger 5 V → XL6009 IN+/IN− (T13, T14); XL6009 OUT+ (9.5 V) and fan red → module blue **+** (T15, T17); OUT− → blue **−** (T16); fan black → blue **LOAD** (T18).

> Set the XL6009 to **9.5 V with nothing on its output** before the fan touches it. Never wire ECHO straight to GPIO34. Wire with everything unplugged.

## Two modes

At the top of `fan_tester.ino`:

| `STEP_TEST` | Guide stage | What it does |
|---|---|---|
| `1` | **Stage 4**: fan through MOSFET | Steps the fan 0 → 40 → 70 → 100 → 0 % (4 s each). Then type a number 0–100 + Enter in the Serial Monitor to set any speed. Go up from low to find the lowest % where the fan starts by itself. |
| `0` (default) | **Stage 5**: distance → speed | Sensor distance sets the fan speed. Serial Monitor shows `distance_cm  fan_%`. |

For **Stage 2** (sensor only), use mode `0` without the fan wired: the Serial Monitor still prints distances.

## Upload

1. Arduino IDE → Boards Manager → install **esp32 by Espressif** (2.x or 3.x both work).
2. Board: **ESP32 Dev Module** (or your board). Select the port.
3. Upload, then open the Serial Monitor at **115200** baud (line ending: Newline, for step-test mode).

## Tuning

| Setting | Default | Change it when |
|---|---|---|
| `MIN_RUN_PERCENT` | 30 | After Stage 4: set it to the lowest % where the fan kept turning |
| `KICK_PERCENT` / `KICK_MS` | 100 / 300 | Fan doesn't start at low speed → longer kick. Set `KICK_PERCENT` to 0 to switch the kick off |
| `DIST_OFF_CM` / `DIST_MAX_CM` | 50 / 10 | Different off / full-speed distances |
| `RAMP_MS_FULL` | 1500 | Speed changes feel too slow or too jumpy |
| `NO_PERSON_HOLD_MS` | 1500 | Fan cuts out when the sensor briefly loses you |
| `PWM_FREQ` | 500 | Keep between 500 and 1000 Hz |

## Stage 5 checklist

- [ ] Nobody in front: fan off, Serial shows `--` or more than 50 cm
- [ ] Hand at 40 cm: short kick, then slow
- [ ] Hand from 45 → 10 cm: speed rises smoothly
- [ ] Hand at 10 cm or closer: 100 %
- [ ] Pull away past 50 cm: fan slows and stops
- [ ] Stand still at about 50 cm: no flicker
- [ ] Try a body, a hijab and loose clothing (soft fabric can read farther than it is)
- [ ] Run 30 minutes, then touch-check the MOSFET module, XL6009 and fan motor: only slightly warm
