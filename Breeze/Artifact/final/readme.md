# Breeze Point: final code (ESP32 A + NodeMCU B1/B2), sensors and fans

Code for the final installation in [`../../wiring_guide.md`](../../wiring_guide.md): 7 HC-SR04 sensors driving 7 fans. **No Wi-Fi or data upload yet**: this version only makes the sensors control the fans.

```
HC-SR04 S1–S4 ─► NodeMCU B1 ─TX─► GPIO27 ┐
HC-SR04 S5–S7 ─► NodeMCU B2 ─TX─► GPIO32 ┴► ESP32 A ─PWM─► MOSFET F1–F7 ─► fans
```

| Folder | Upload to | What it does |
|---|---|---|
| `nodemcu_sensors/` | NodeMCU B1 **and** B2 (same code, change `BOARD_ID`) | Reads its sensors one at a time (60 ms each) and sends the distances to ESP32 A as one text line per round |
| `esp32_main/` | ESP32 A (electronics box) | Sets each fan's speed from its sensor |

## What it does

Each fan follows its own sensor: S1 → F1 … S7 → F7.

| Distance | Fan |
|---|---|
| 50 cm or more | Off |
| 48 → 10 cm | Faster the closer you stand, from `MIN_RUN_PERCENT` up |
| 10 cm or less | 100 % |

- The fan only switches back on below 48 cm, so it doesn't flicker for someone standing at 50 cm.
- Speed changes ramp over about 1 s. Each fan starts with a 0.3 s full-power kick so it doesn't stall.
- Each distance is the middle value of the last 3 readings, which filters out spikes and single missed echoes.
- If a NodeMCU goes silent for 2 s (link cable unplugged, board crashed), its fans switch off.

## Setup, step by step

### 1. Arduino IDE

Preferences → Additional boards manager URLs, add both:

```
https://espressif.github.io/arduino-esp32/package_esp32_index.json
https://arduino.esp8266.com/stable/package_esp8266com_index.json
```

Then Boards Manager → install **esp32 by Espressif** (2.x or 3.x) and **esp8266 by ESP8266 Community**. No extra libraries needed.

### 2. NodeMCU B1 and B2

1. Open `nodemcu_sensors/nodemcu_sensors.ino`.
2. Board: **NodeMCU 1.0 (ESP-12E Module)**.
3. Set `#define BOARD_ID 1`, upload to **B1**. Label the board.
4. Set `#define BOARD_ID 2`, upload to **B2**. Label the board.

If uploading to B1 fails, unplug the jumper on **RX** (LV4 of LS1) during the upload, because B1 uses RX as S4's ECHO input. If Windows says "A device attached to the system is not functioning", roll the CH340 USB driver back to an older version (3.4 or 3.5).

**Check the sensors on the NodeMCU itself:** keep it on USB, Serial Monitor at **9600** baud. It shows one sensor per line, all of them about once a second, plus a summary. Sensors that aren't plugged in are reported too, so it works with just one sensor attached:

```
# S1 (TRIG D0, ECHO D1)  42.3 cm   OK
# S2 (TRIG D6, ECHO D2)  --        OK, nothing in front
# S3 (TRIG D7, ECHO D5)  --        NOT CONNECTED: no reply. Check 5V, GND, TRIG, ECHO
# S4 (TRIG D8, ECHO RX)  --        NOT CONNECTED: ECHO always HIGH. Unplugged/ECHO loose
# B1: 2 of 4 sensors working (S1 S2)
$B1,57,42.3,-1,-2,-3*5A
```

The `$` lines are what ESP32 A reads; the `#` lines are just for you (set `#define DEBUG 0` to turn them off).

| Message | Meaning | What to check |
|---|---|---|
| `42.3 cm   OK` | Working | Hold a book at 20 / 50 / 100 cm and compare with a tape measure |
| `OK, nothing in front` | Working, nothing within about 4 m | Put your hand in front: a distance should appear |
| `NOT CONNECTED: no reply` | Sensor never answered | Sensor 5 V and GND, TRIG wire, ECHO wire, level shifter LV/HV/GND |
| `NOT CONNECTED: ECHO always HIGH` | ECHO input stuck high | Sensor unplugged at a level shifter channel, or ECHO wire loose. If everything is plugged in: unplug the sensor's 5 V for a moment (the sensor can freeze) |
| `UNSTABLE: drops out` | Works, but fails now and then | Loose jumper or breadboard contact: wiggle-test the wires |

### 3. ESP32 A

1. In `esp32_main/config.h`, set `MIN_RUN_PERCENT` to the lowest % where your fans kept turning in the Stage 4 test.
2. Board: **ESP32 Dev Module**. **Disconnect the red wire to 5V/VIN first** (keep GND), then plug in USB and upload.
3. Open the Serial Monitor at **115200** baud, with the line ending set to **New Line**.

**At power-on, the fan test runs:** F1 to F7 one at a time, each at 100% for 2 s, with a message naming the fan that should be spinning. If a fan stays still when its turn comes:

- **MOSFET module LED off:** the signal isn't arriving. Check the yellow PWM wire and the green GND to the ESP32.
- **Module LED on, fan still:** power side. Check 9.5 V on blue + / −, fan red → +, fan black → LOAD.

The ESP32 can't sense the MOSFET modules electrically (it only sends the PWM signal), so the test shows which fan *should* run and you check by eye. Set `STARTUP_FAN_TEST = false` in `config.h` to skip it.

**Every 2 s it prints a full report:**

```
==== 42 s ==== running
Link B1 -> GPIO27: OK (170 lines, 0 missed)
Link B2 -> GPIO32: NOTHING RECEIVED: check NodeMCU B2 power, its TX wire, shared GND
S1  42.3 cm  F1  43%          | OK
S2    --     F2   0%          | OK, nothing in front
S3    --     F3   0%          | NOT CONNECTED: no reply. Check 5V, GND, TRIG and ECHO wires
S4    --     F4   0%          | NOT CONNECTED: ECHO always HIGH. Sensor unplugged or ECHO wire loose
S5    --     F5   0%          | unknown: link B2 down
...
Sensors working: 2 of 7. Type 'help' for fan tests.
```

**Commands** (type in the Serial Monitor, press Enter):

| Command | What it does |
|---|---|
| `test` | Run every fan in turn again (2 s each) |
| `test 3` | Step fan 3 through 0 → 40 → 70 → 100 → 0 % (2 s each). Use it to find `MIN_RUN_PERCENT` |
| `f3 60` | Hold fan 3 at 60 % (`f3 0` = off), ignoring its sensor |
| `auto` | All fans back to following their sensors |
| `status` | Print the report now |
| `help` | List the commands |

### 4. First power-on checks

- [ ] Fan test at power-on: each fan spins when it's named, and only that one.
- [ ] Report says `Link B1 ... OK` and `Link B2 ... OK`.
- [ ] Hand in front of each sensor in turn: its line shows the distance, and **the matching fan** speeds up. If the wrong fan moves, the sensor cables are swapped.
- [ ] `Sensors working: 7 of 7`, and `missed` / `Corrupted lines` stay at or near 0.
- [ ] Wiggle-test the breadboard wires: no sensor turns `UNSTABLE`.
- [ ] Run 30 minutes, then touch-check the MOSFET modules, XL6009s and fan motors: only slightly warm.

## Settings (`esp32_main/config.h`)

| Setting | Default | Meaning |
|---|---|---|
| `DIST_OFF_CM` / `DIST_MAX_CM` | 50 / 10 | Fan off / full-speed distance |
| `MIN_RUN_PERCENT` | 30 | Lowest running speed (from Stage 4) |
| `KICK_PERCENT` / `KICK_MS` | 100 / 300 | Start-up kick (0 = off) |
| `RAMP_MS_FULL` | 1500 | Time for a 0 → 100 % change |
| `NO_PERSON_HOLD_MS` | 1000 | Fan keeps its speed this long when the sensor briefly loses the person |
| `PWM_FREQ` | 500 | Keep 500–1000 Hz (slow optocoupler) |
| `LINK_TIMEOUT_MS` | 2000 | NodeMCU silent this long → its fans off |
| `STARTUP_FAN_TEST` | true | Run every fan in turn at power-on |
| `TEST_STEP_MS` | 2000 | Length of each fan / step in a test |
| `STATUS_EVERY_MS` | 2000 | How often the full report prints |

## Link format (NodeMCU → ESP32)

```
$B1,1234,45.2,-1,-2,-3*5A\n
```

Board ID, round counter, one value per sensor (distance in cm; `-1` = nothing in front, `-2` = no reply / not connected, `-3` = ECHO stuck HIGH), then an XOR checksum of everything between `$` and `*`. 9600 baud. ESP32 A ignores the `#` debug lines and any line with a wrong checksum (e.g. the NodeMCU's boot noise) and maps sensors by the board ID in the line, so swapping the blue and white-blue wires does no harm.
