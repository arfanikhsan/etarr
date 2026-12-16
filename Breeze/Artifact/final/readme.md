# Breeze Point: final code, 2 sensors, 9 fans, 5 V only

**Printable guide:** [`docs/Breeze_Point_2sensor_9fan_guide.pdf`](docs/Breeze_Point_2sensor_9fan_guide.pdf) has the wiring diagrams, safety rules, upload steps, debugging and checklists. If you change it, regenerate it with `python3 docs/make_guide_pdf.py`.

Two HC-SR04 sensors are wired straight to one ESP32. Each sensor controls a group of fans. Every fan runs **straight from the 5 V supply** through its own MOSFET module. There are **no step-ups**.

| Sensor | Controls | Reach (`OFF_CM`) |
|---|---|---|
| **Sensor 1** (top panel) | **F1–F4** (4 fans) | reacts closer than **73 cm**, with an echo filter (below) |
| **Sensor 2** (lower panel) | **F5–F9** (5 fans) | reacts closer than **50 cm**, with the same 0.4 s rule |

Inside the reach, a group runs faster the closer someone stands, from `MIN_SPEED` up to 100 % at 10 cm or less. Farther than the reach, it's off.

```
HC-SR04 #1 ─TRIG GPIO13 / ECHO ─[1k/2k divider]─ GPIO34 ┐
                                                        ├─► ESP32 ─PWM─► 9 × MOSFET module ─► F1–F9 (5 V)
HC-SR04 #2 ─TRIG GPIO33 / ECHO ─[1k/2k divider]─ GPIO35 ┘
```

## The code: one file

`esp32_main/esp32_main.ino` is the whole program. Open it in the Arduino IDE (board **ESP32 Dev Module**, esp32 core 2.x or 3.x, no extra libraries). It's split into marked parts, top to bottom:

| Part | What it does |
|---|---|
| `SETTINGS` | The numbers you may want to change (below) |
| `PINS` | Sensor pins, fan pins, which sensor each fan follows |
| `SENSOR` | Reads an HC-SR04, and says why when it can't |
| `FANS` | Distance → speed, start kick, smooth ramp |
| `DEBUG PRINT` | The report printed every second |
| `COMMANDS` | `test`, `f3 60`, `auto` from the Serial Monitor |
| `SETUP & LOOP` | Starts everything, then runs forever |

**Before uploading:** disconnect the red wire to the ESP32's 5V/VIN (keep GND), then plug in USB.

## Debug output (Serial Monitor, 115200 baud, "New Line")

At power-on the fans spin **one at a time, F1 to F9, 2 s each**, so you can see every fan works. Then every second it prints:

```
--- 24 s ---
Sensor 1:  30.0 cm  -> F1-F4:  76%   | OK
Sensor 2:    --     -> F5-F9:   0%   | OK, nothing in front
Fans:  F1 76%  F2 76%  F3 76%  F4 76%  |  F5 0%  F6 0%  F7 0%  F8 0%  F9 0%
```

| Sensor message | Meaning |
|---|---|
| `OK` | Working, distance shown |
| `OK, nothing in front` | Working, nothing within about 4 m |
| `NOT CONNECTED: no reply ...` | Sensor never answers: check its 5 V, GND, TRIG, ECHO and the divider |
| `NOT WORKING: ECHO always HIGH ...` | ECHO stuck: check the ECHO wire and divider, or unplug the sensor's 5 V for a moment |

| Command | What it does |
|---|---|
| `test` | Spin every fan in turn again |
| `f3 60` | Hold fan 3 at 60 % (`f3 0` = off) |
| `auto` | All fans follow their sensors again |

If a fan stays still during the fan test: **module LED off** means check the PWM wire and the green GND to the ESP32. **Module LED on** means check 5 V on blue + / −, fan red → blue +, fan black → LOAD.

## Live data over Wi-Fi (optional)

`esp32_live/` is the same exhibition code plus a live data sender: every 50 ms it sends distances, fan speeds and sensor status to your own server, which shows them on a live web page.

- `esp32_main/` is unchanged. Use it when you don't need live data.
- `esp32_live/esp32_live.ino` = the exhibition code with only 2 added lines (marked `LIVE`).
- `esp32_live/live_sender.h` = all the Wi-Fi code. It runs on the ESP32's other core, so the fans keep working even when Wi-Fi or the server is down.
- `esp32_live/live_debug.h` = the local debug page (below). It needs no server.
- `esp32_live/secrets_example.h` → copy it, rename the copy to `secrets.h`, then fill in your Wi-Fi and server. `secrets.h` is never uploaded to GitHub.
- The server and its live web page moved to [`website/breeze/`](../../../website/breeze/): it now runs on the et.arr server next to the homepage, at etarr.social/breeze. Setup steps are in [`website/README.md`](../../../website/README.md).

### Blue LED on the ESP32 (esp32_live only)

| Blue LED | Meaning |
|---|---|
| Fast blink (5× a second) | Looking for Wi-Fi |
| Slow blink (1× a second) | Wi-Fi OK, but the server name isn't found: check `SERVER_HOST` |
| Steady on | Wi-Fi OK, sending data |
| Flickering | New code arriving over Wi-Fi |
| Off | No Wi-Fi code running (e.g. `esp32_main`), or during a USB upload |

The red LED is only the power light. During a USB upload, the ESP32's own loader runs instead of your code, so the blue LED can't show anything: watch the progress in the Arduino IDE's output window. Steady on means the ESP32 is sending; whether the server receives it, the web page or server log tells you. If your board has no blue LED, put an LED + 220 Ω resistor from GPIO2 to GND.

### Local debug page (no server needed)

The ESP32 serves its own page that shows what both sensors see, live. Use it to check the sensors when the server is down, or to watch the echo filter at work.

1. Upload `esp32_live` once (the page is part of it).
2. Put your phone or laptop on the **same Wi-Fi** as the ESP32.
3. In the browser, open **http://breeze-point.local**
   If that doesn't load, use the IP instead. The Serial Monitor prints it when Wi-Fi connects:
   `DEBUG: sensor page, on a phone or laptop on the same Wi-Fi: http://breeze-point.local  or  http://192.168.1.77`
   Your router's list of connected devices also shows it (name `breeze-point`).

What you see, per sensor:

| On the page | Meaning |
|---|---|
| Dot chart (last 20 s) | Every reading. **Blue** = looks like a person (inside the reach), **orange** = in the ghost band (ignored), **grey** = beyond the reach or nothing, **red** = sensor error |
| Green background | The echo filter confirmed a person: the fans run |
| Orange strip on top | Someone seen, not yet for 0.4 s |
| PERSON / checking / nobody | The echo filter's verdict right now |
| Last 10 s | How much of the time the sensor saw a person, a ghost, nothing |
| What happened | Every person confirmed / left, with how long and how close |

- **Download CSV** saves everything since you opened the page (one row every 40 ms). The ESP32 itself only keeps the last 20 s, so keep the page open while you test. Columns: distances in cm, `-1` = nothing, `-2` = no reply, `-3` = ECHO stuck.
- The page only reads. It has no buttons that change the fans.
- **Page doesn't load?** Same Wi-Fi? Some venue Wi-Fi blocks devices from seeing each other ("client isolation"). Then use your phone's hotspot: set it to the `WIFI_NAME` and `WIFI_PASSWORD` from `secrets.h`, and open the page on a laptop connected to that hotspot.
- `.local` names don't work on some older Android phones: use the IP.

### Uploading new code over Wi-Fi (OTA)

`esp32_live` can receive new code over Wi-Fi, so you don't have to open the box at the exhibition.

1. The **first** upload is over USB, as usual. After that, Wi-Fi works.
2. Put your laptop on the **same Wi-Fi** as the ESP32.
3. In the Arduino IDE, go to **Tools → Port** and choose **breeze-point at 192.168.x.x**, listed under network ports. It can take up to a minute to appear.
4. Press **Upload**. When asked, type the `OTA_PASSWORD` from `secrets.h`.
5. The ESP32 restarts with the new code, and the fans stop for about 2 s. If `FAN_TEST_AT_START` is true, the fan test runs again, so for the exhibition you may want it set to false.

Good to know:
- **The code you upload must also be `esp32_live`.** If you upload `esp32_main` over Wi-Fi, it works, but the ESP32 then has no Wi-Fi code, and the next update has to go over USB again.
- **The Serial Monitor only works over USB**, not over the network port. Watch the local debug page (above) or the live web page instead.
- **Port doesn't appear?** Check the laptop is on the same Wi-Fi, and that this Wi-Fi is set to *Private* in Windows. Allow the Arduino IDE / espota through the firewall when Windows asks. Then restart the IDE.
- **Only on the same Wi-Fi.** Wi-Fi updates don't work from home over the internet; you have to be on the ESP32's network.
- **If you already made `secrets.h`,** add this line to it: `const char* OTA_PASSWORD = "your-ota-password";`

## Settings (top of the file)

| Setting | Default | Meaning |
|---|---|---|
| `OFF_CM` | 73, 50 | Per sensor {1, 2}: this far or farther, that group is off. Sensor 2: keep it at least 15 cm shorter than what it sees with nobody there |
| `GHOST_MIN_CM`, `GHOST_MAX_CM` | {56.5, 0}, {64.5, 0} | Per sensor: readings in this band are a false echo and are ignored. Sensor 1 hears its bowl at ~61 cm; 0, 0 = no band |
| `CONFIRM_MS` | 400 | Both sensors: someone must be seen this long before that group starts |
| `GAP_MS` | 300 | Both sensors: gaps shorter than this (an echo or "nothing" in between) don't reset that time |
| `LEAVE_MS` | 700 | Both sensors: nobody seen for this long, the person is gone |
| `FULL_CM` | 10, 10 | Per sensor {1, 2}: this close or closer, full speed |
| `MIN_SPEED` | 50 | Slowest % at which the fans still spin on 5 V |
| `KICK_MS` | 300 | Full power for this long when a group starts |
| `RAMP_STEP` | 2 | % change per 20 ms (about 1 s from 0 to 100 %) |
| `FAN_TEST_AT_START` | true | Spin each fan in turn at power-on |
| `FAN_GROUP` | 0,0,0,0,1,1,1,1,1 | Which sensor each fan follows (0 = sensor 1, 1 = sensor 2) |
| `PWM_FREQ` | 500 | Keep 500–1000 Hz (the modules' optocouplers are slow) |

**Set MIN_SPEED for your fans.** On 5 V they're weaker than on 9.5 V. Type `f1 30`, `f1 40`, `f1 50` … until fan 1 spins by itself, add about 10, put that in `MIN_SPEED` and upload again. Then type `auto`.

## Pins

| What | ESP32 pin |
|---|---|
| Sensor 1 TRIG / ECHO | GPIO13 / GPIO34 (through divider) |
| Sensor 2 TRIG / ECHO | GPIO33 / GPIO35 (through divider) |
| F1 F2 F3 F4 | GPIO16 17 18 19 |
| F5 F6 F7 F8 F9 | GPIO21 22 23 25 26 |

## Power

One S-75-5 (5 V 15 A). Fuse A (10 A) feeds bus A: modules and fans F1–F4. Fuse B (10 A) feeds bus B: modules and fans F5–F9, the ESP32's 5V/VIN and both sensors. The GND bus is shared. Each fan draws roughly 0.5 A on 5 V (measure one), so 9 fans are well under 15 A.

Per fan: +5 V → module blue **+**, GND → blue **−**, fan red → blue **+**, fan black → **LOAD**, ESP32 GPIO → green **PWM**, ESP32 GND → green **GND**.

**If you get step-ups later:** put one between the 5 V bus and each module's blue + / −, set to 9.5 V before connecting. The code stays the same; just lower `MIN_SPEED` again.

**No longer needed:** step-ups (XL6009), both NodeMCUs, the link cable, the level shifters and the breadboard. The older versions are still in git history.
