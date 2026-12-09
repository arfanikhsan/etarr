# Breeze Point: final code, 2 sensors and 9 fans

**Printable guide:** [`docs/Breeze_Point_2sensor_9fan_guide.pdf`](docs/Breeze_Point_2sensor_9fan_guide.pdf) has wiring diagrams, safety rules, upload steps, debugging and checklists. To regenerate it after changes, run `python3 docs/make_guide_pdf.py`.

**New, simpler plan:** two HC-SR04 sensors wired straight to the ESP32. Each sensor controls a group of fans:

| Sensor | Controls | When someone stands in front |
|---|---|---|
| **Sensor 1** | **F1–F4** (4 fans) | All 4 fans follow sensor 1's distance |
| **Sensor 2** | **F5–F9** (5 fans) | All 5 fans follow sensor 2's distance |

```
HC-SR04 #1 ─TRIG GPIO13 / ECHO ─[divider]─ GPIO34 ┐
                                                  ├─► ESP32 ─PWM─► 9 × MOSFET module ─► F1–F9
HC-SR04 #2 ─TRIG GPIO33 / ECHO ─[divider]─ GPIO35 ┘           (each fan: own XL6009 at 9.5 V + module)
```

**7 step-ups for 9 fans:** F3 + F4 share step-up XL3, and F8 + F9 share XL7. Every fan still has its own MOSFET module. Two fans need about 2.5 A from the 5 V side, which is under the XL6009's 4 A limit. A whole group on one step-up would be too much.

**No longer needed:** both NodeMCUs, the link cable, the level shifters and the breadboard behind the panel. The older NodeMCU code is still in git history if you ever need it.

All code is in `esp32_main/`. Keep the 5 files together and open `esp32_main.ino`.

| File | What it is |
|---|---|
| `esp32_main.ino` | Main program (open this one) |
| `config.h` | Pins, fan groups, settings |
| `sensors.h` | Reads an HC-SR04 and says why when it can't |
| `health.h` | Turns the last 8 readings into OK / unstable / not connected |
| `fan_control.h` | Distance → fan speed |

## What it does

| Distance to a sensor | Its fan group |
|---|---|
| 50 cm or more | Off |
| 48 → 10 cm | Faster the closer you stand, from `MIN_RUN_PERCENT` up |
| 10 cm or less | 100 % |

- The fans of a group start **150 ms apart**, not all at once. This is gentler on the power supply and fuses. Fans that share a step-up start further apart (F4 after F3's kick, F9 after F8's), so a shared step-up never powers two start-up kicks at once.
- Each fan starts with a 0.3 s kick, then ramps smoothly (about 1 s).
- The fans only switch back on below 48 cm, so they don't flicker for someone standing at 50 cm.
- The two sensors fire one after the other (60 ms apart), so they can't hear each other's echoes.

## Wiring

### Sensors

| HC-SR04 pin | Sensor 1 | Sensor 2 |
|---|---|---|
| VCC | +5 V (bus B, or ESP32 5V/VIN) | +5 V |
| GND | GND | GND |
| TRIG | **GPIO13**, direct | **GPIO33**, direct |
| ECHO | **divider → GPIO34** | **divider → GPIO35** |

**Divider, one per sensor (ECHO is 5 V, the ESP32 takes 3.3 V):**

```
ECHO ──[ 1 kΩ ]──┬──► GPIO34 (sensor 1) / GPIO35 (sensor 2)
                 └──[ 2 kΩ ]──► GND
```

No 2 kΩ? Use two 1 kΩ in series. **Never connect ECHO straight to the ESP32.** Put the dividers in the electronics box, at the ESP32 end of the sensor cable. Solder them and cover them with heat-shrink.

**One UTP cable carries both sensors** (same colour map as the wiring guide):

| UTP wire | Sensor 1 | UTP wire | Sensor 2 |
|---|---|---|---|
| orange | VCC | blue | VCC |
| white-orange | GND | white-blue | GND |
| green | TRIG | brown | TRIG |
| white-green | ECHO | white-brown | ECHO |

### Fans

| Fan | ESP32 pin → module green PWM | Step-up | Group | Power bus |
|---|---|---|---|---|
| F1 | GPIO16 | XL1 | Sensor 1 | A |
| F2 | GPIO17 | XL2 | Sensor 1 | A |
| F3 | GPIO18 | **XL3 (shared)** | Sensor 1 | A |
| F4 | GPIO19 | **XL3 (shared)** | Sensor 1 | A |
| F5 | GPIO21 | XL4 | Sensor 2 | B |
| F6 | GPIO22 | XL5 | Sensor 2 | B |
| F7 | GPIO23 | XL6 | Sensor 2 | B |
| F8 | **GPIO25** (new) | **XL7 (shared)** | Sensor 2 | B |
| F9 | **GPIO26** (new) | **XL7 (shared)** | Sensor 2 | B |

- Fans with their own step-up are wired exactly as in the wiring guide: XL6009 OUT+ and fan red → module blue **+**, OUT− → blue **−**, fan black → **LOAD**.
- **Shared step-ups (XL3, XL7):** OUT+ → Wago → both modules' blue **+** and both fan reds. OUT− → Wago → both modules' blue **−**. Each fan black → its own module's **LOAD**. Use 20 AWG from OUT+ and OUT−.
- **Check each shared step-up once:** type `load 3` (or `load 7`). Both of its fans run at 100%. OUT+ to OUT− should stay at **9 V or more**, and after 10 minutes the XL6009 may be warm but not too hot to touch. Type `auto` when done.
- ESP32 **GND** goes to every module's green **GND**.
- You need **9 MOSFET modules** (plus a spare) and the **7 XL6009s** you have. If you get 2 more XL6009s later, give F4 and F9 their own and set `FAN_STEPUP` to `1,2,3,4,5,6,7,8,9`.

**Power check:** 9 fans × about 1.2 A at 5 V ≈ 11 A, within the S-75-5's 15 A.
- **Bus A** (fuse A, 10 A) runs F1–F4, about 4.8 A.
- **Bus B** (fuse B, 10 A) runs F5–F9 plus the ESP32 and sensors, about 6.2 A.
- Both fuses stay well under 10 A.

## Setup

1. Arduino IDE → Boards Manager → install **esp32 by Espressif** (2.x or 3.x). No extra libraries.
2. In `config.h`, set `MIN_RUN_PERCENT` to the lowest % where your fans kept turning in the Stage 4 test. The command `test 1` helps find it.
3. Board: **ESP32 Dev Module**. **Disconnect the red wire to 5V/VIN first** (keep GND), then plug in USB and upload.
4. Open the Serial Monitor at **115200** baud, with the line ending set to **New Line**.

## Debugging

**At power-on, the fan test runs:** F1 to F9 one at a time at 100% for 2 s each, with a message naming the fan that should spin. If a fan stays still on its turn:

- **Module LED off:** the signal isn't arriving. Check the yellow PWM wire and the green GND to the ESP32.
- **Module LED on, fan still:** power side. Check 9.5 V on blue + / −, fan red → +, fan black → LOAD.

The ESP32 can't sense the modules electrically (it only sends the PWM signal), so you check by eye. Set `STARTUP_FAN_TEST = false` in `config.h` to skip the test.

**Every 2 s it prints a report:**

```
==== 24 s ==== running
Sensor 1 (TRIG 13, ECHO 34)   30.0 cm  -> F1-F4 | OK
Sensor 2 (TRIG 33, ECHO 35)     --     -> F5-F9 | NOT CONNECTED: no reply. Check sensor 5V, GND, TRIG, ECHO and the divider
Fans:  F1 65%  F2 65%  F3 65%  F4 65%  |  F5 0%  F6 0%  F7 0%  F8 0%  F9 0%
Sensors working: 1 of 2. Type 'help' for fan tests.
```

| Sensor message | Meaning | What to check |
|---|---|---|
| `30.0 cm  OK` | Working | Hold a book at 20 / 50 / 100 cm and compare with a tape measure |
| `OK, nothing in front` | Working, nothing within about 4 m | Put your hand in front: a distance should appear |
| `NOT CONNECTED: no reply` | Sensor never answered | Sensor 5 V and GND, TRIG wire, ECHO wire, the divider's resistors |
| `NOT CONNECTED: ECHO always HIGH` | ECHO input stuck high | ECHO wire and divider. If all is plugged in, unplug the sensor's 5 V for a moment (it can freeze) |
| `UNSTABLE: drops out` | Works but fails now and then | Loose wire: wiggle-test the cable and the divider joints |

**Commands** (type in the Serial Monitor, press Enter):

| Command | What it does |
|---|---|
| `test` | Run every fan in turn again (2 s each) |
| `test 3` | Step fan 3 through 0 → 40 → 70 → 100 → 0 % |
| `f3 60` | Hold fan 3 at 60 % (`f3 0` = off), ignoring its sensor |
| `load 3` | Run every fan on step-up XL3 (F3 + F4) at 100 %, to check a shared step-up. `load 7` = F8 + F9 |
| `auto` | All fans back to following their sensors |
| `status` | Print the report now |
| `help` | List the commands |

## First power-on checks

- [ ] Fan test: each fan spins when it's named, and only that one.
- [ ] `Sensors working: 2 of 2`.
- [ ] Hand in front of sensor 1: **F1–F4** speed up together, F5–F9 stay off. Then the same for sensor 2 → **F5–F9**.
- [ ] Walk away past 50 cm: the group slows down and stops.
- [ ] `load 3` and `load 7`: the shared step-ups stay at 9 V or more and don't get too hot.
- [ ] Wiggle-test the sensor cable and dividers: no sensor turns `UNSTABLE`.
- [ ] Run 30 minutes, then touch-check the modules, XL6009s and fan motors: only slightly warm.

## Settings (`esp32_main/config.h`)

| Setting | Default | Meaning |
|---|---|---|
| `FAN_SENSOR[]` | `0,0,0,0,1,1,1,1,1` | Which sensor each fan follows (0 = sensor 1, 1 = sensor 2). Change it to regroup fans |
| `FAN_STEPUP[]` | `1,2,3,3,4,5,6,7,7` | Which step-up (XL number) feeds each fan |
| `START_STAGGER_MS` | 150 | Delay between the fans of a group starting |
| `DIST_OFF_CM` / `DIST_MAX_CM` | 50 / 10 | Fan off / full-speed distance |
| `MIN_RUN_PERCENT` | 30 | Lowest running speed (from Stage 4) |
| `KICK_PERCENT` / `KICK_MS` | 100 / 300 | Start-up kick (0 = off) |
| `RAMP_MS_FULL` | 1500 | Time for a 0 → 100 % change |
| `NO_PERSON_HOLD_MS` | 1000 | Fans keep their speed this long when the sensor briefly loses the person |
| `PWM_FREQ` | 500 | Keep 500–1000 Hz (slow optocoupler) |
| `STARTUP_FAN_TEST` | true | Run every fan in turn at power-on |
| `TEST_STEP_MS` / `STATUS_EVERY_MS` | 2000 / 2000 | Test step length / report interval |
