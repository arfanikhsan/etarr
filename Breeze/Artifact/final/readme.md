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
5. Check: Serial Monitor at **9600** baud shows lines like `$B1,57,45.2,-1,300.1,-1*5A`. `-1` means nothing in front of that sensor.

If uploading to B1 fails, unplug the jumper on **RX** (LV4 of LS1) during the upload, because B1 uses RX as S4's ECHO input.

### 3. ESP32 A

1. In `esp32_main/config.h`, set `MIN_RUN_PERCENT` to the lowest % where your fans kept turning in the Stage 4 test.
2. Board: **ESP32 Dev Module**. **Disconnect the red wire to 5V/VIN first** (keep GND), then plug in USB and upload.
3. Serial Monitor at **115200** baud shows a status line every second:

```
S1  42  41% | S2  --   0% | ... | B1 ok B2 ok | bad lines 0, missed B1 0 B2 0
```

### 4. First power-on checks

- [ ] `B1 ok B2 ok`: both links alive. `DOWN` means check the link cable (blue → GPIO27, white-blue → GPIO32) and the shared GND.
- [ ] Hand in front of each sensor in turn: **the matching fan** responds. If the wrong fan moves, the sensor cables are swapped.
- [ ] `bad lines` and `missed` stay at or near 0. If they keep climbing, check the link cable and its GND.
- [ ] Wiggle-test the breadboard wires while watching the status line.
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

## Link format (NodeMCU → ESP32)

```
$B1,1234,45.2,-1,300.1,-1*5A\n
```

Board ID, round counter, distances in cm (`-1` = no echo), then an XOR checksum of everything between `$` and `*`. 9600 baud. ESP32 A ignores lines with a wrong checksum (e.g. the NodeMCU's boot noise) and maps sensors by the board ID in the line, so swapping the blue and white-blue wires does no harm.
