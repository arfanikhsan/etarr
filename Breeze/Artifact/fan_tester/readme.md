# Fan Tester — HC-SR04 controls fan speed

Tests whether a distance sensor can slow down and switch off a fan as a person moves away.

| Distance | Fan |
|---|---|
| 50 cm or more | **Off** |
| 48 → 10 cm | Speeds up the closer you get (starts at 30%, the lowest speed most fans still spin at) |
| 10 cm or less | **Max speed** |

The fan only switches back on below **48 cm**. Without that 2 cm gap it would flicker on and off for someone standing right at 50 cm.

## Parts

- ESP32 dev board
- HC-SR04 ultrasonic sensor
- **DC fan** (5 V or 12 V) and either:
  - **Option A:** a 4-pin PC fan, which has its own PWM input, or
  - **Option B:** a 2- or 3-pin DC fan + logic-level N-MOSFET (IRLZ44N or AO3400) + 1N4007 diode + 220 Ω and 10 kΩ resistors
- Resistors 1 kΩ + 2 kΩ (voltage divider for ECHO)
- Fan power supply (12 V adapter for a 12 V fan)

> ⚠️ **Mains (AC 220 V) fans such as the E27 socket fan cannot be controlled this way.** A MOSFET + PWM only works for DC fans. An AC fan needs a TRIAC dimmer module with zero-cross detection (e.g. RobotDyn AC dimmer), and working with mains needs extra safety. Test with a DC fan first.

## Wiring

### HC-SR04

| HC-SR04 | ESP32 |
|---|---|
| VCC | 5V / VIN |
| GND | GND |
| TRIG | GPIO 5 |
| ECHO | GPIO 18 **through a divider**: ECHO → 1 kΩ → GPIO 18, and GPIO 18 → 2 kΩ → GND |

ECHO outputs 5 V. Without the divider it can damage the ESP32 pin over time.

### Fan, option A: 4-pin PC fan

| Fan wire | Connect to |
|---|---|
| Black (GND) | 12 V supply − **and** ESP32 GND |
| Yellow (+12 V) | 12 V supply + |
| Blue (PWM) | GPIO 25 |
| Green (tach) | not used |

Note: many 4-pin fans do **not** stop fully at 0% PWM; they keep turning slowly. If yours must stop completely, use option B to switch its power.

### Fan, option B: DC fan + MOSFET

```
12V + ─────────┬──────── Fan +
               │
           1N4007 (stripe toward 12V+)
               │
               ├──────── Fan −
               │
           MOSFET Drain
GPIO 25 ─ 220Ω ─ MOSFET Gate ─ 10kΩ ─ GND
           MOSFET Source ─────────── GND
12V − ──────────────────────────── GND ── ESP32 GND
```

**All grounds must be connected together** (ESP32, sensor, fan supply).

## Upload

1. Arduino IDE → Board Manager → install **esp32 by Espressif**.
2. Open `fan_tester.ino`, select your ESP32 board and port, upload.
3. Open Serial Monitor at **115200** baud. Each line shows `distance  speed%  duty`.

## Tuning (top of `fan_tester.ino`)

| Setting | Default | Change it when |
|---|---|---|
| `DIST_OFF_CM` | 50 | you want a different off distance |
| `DIST_MAX_CM` | 10 | you want a different full-speed distance |
| `MIN_RUN_PERCENT` | 30 | the fan hums but doesn't turn at low speed → raise it |
| `RAMP_STEP` | 10 | speed changes feel jumpy (lower it) or slow (raise it) |
| `NO_PERSON_TIMEOUT_MS` | 1500 | the fan cuts out when the sensor briefly loses you |

## Test checklist

- [ ] Nobody in front: fan off, Serial shows `--` or > 50 cm
- [ ] Hand at 40 cm: fan starts with a short kick, then runs slowly
- [ ] Move hand slowly from 45 cm → 10 cm: speed rises smoothly
- [ ] Hand at 10 cm or closer: max speed
- [ ] Pull hand away past 50 cm: fan slows down and stops
- [ ] Stand still at about 50 cm: fan doesn't flicker on and off
- [ ] Test with a body, a hijab and loose clothing: soft fabric can absorb ultrasound and read as farther away
