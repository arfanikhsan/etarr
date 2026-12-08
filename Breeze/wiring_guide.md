# Breeze Point: electronics & wiring guide (final)

_8 Tahun Ibu Arsitek exhibition, December 2026 · interactive breeze-point installation that records how people use it_

> Markdown twin of `breeze_point_wiring_guide_final.pdf` (ESP32 + 2 NodeMCU version). The PDF has the drawn diagrams; this file has the same content as text, tables and simple text diagrams.

## 1. Project context

**What it is.** A tilted panel with a 4 × 6 grid of cells. Seven cells hold recessed E27 fans (the board inside each fan removed); the others hold acrylic discs with the project text. Each fan cell has an HC-SR04 ultrasonic sensor behind a small peephole next to the fan.

**What it does.** When someone stands in front of a fan, the sensor measures their distance and the fan's speed follows it. Every reading is sent online and shown live on a website.

**Why.** The data answers the research question: how many people are drawn to a source of breeze, how long they stay, and at which position and distance they enjoy it. After the exhibition, the data is translated into spatial rules (Grasshopper) for breeze points in public space: authorship through use.

### How the system works

```
Visitor ──► HC-SR04 ×7 ──► NodeMCU B1 (S1–S4) + B2 (S5–S7)  [breadboard behind the panel]
                                   │  wired serial link (TX → ESP32 GPIO27 / GPIO32)
                                   ▼
                              ESP32 A  [terminal adapter, electronics box]
                                   │ PWM ×7                         │ Wi-Fi
              5 V ─► XL6009 ×7 (9.5 V) ─► MOSFET ×7 ─► fan ×7       ▼
                                              online database ─► live website + daily CSV (GitHub)
```

### Key decisions and why

| Decision | Why |
|---|---|
| 7 plain HC-SR04 sensors, one per fan cell | You already have HC-SR04s. Their ECHO output is 5 V, so it passes a 1 kΩ / 2 kΩ divider (test) or a level shifter (final) before reaching an ESP32. |
| 1 ESP32 + 2 NodeMCU (ESP8266) boards | Uses the boards you have (the seller sent ESP8266s instead of ESP32s). ESP32 A, on its terminal adapter in the box, runs the 7 fans and uploads. NodeMCU B1 reads S1–S4 and B2 reads S5–S7. |
| NodeMCUs on a breadboard behind the panel | No time or budget to reorder. The breadboard carries only signals and board power (under 0.5 A); it sits behind the middle of the panel so sensor wires stay short. Solid-core wires, hot glue and strain relief keep it reliable. |
| Wired serial link instead of ESP-NOW | B1 TX → ESP32 GPIO27, B2 TX → GPIO32, inside one UTP link cable that also carries 5 V and GND. No Wi-Fi channel matching, so nothing breaks at the venue. |
| E27 fans converted; motors run at ~9.9 V | Measured on the original board. Each fan gets an XL6009 step-up set to 9.5 V, slightly below the original for safety and quieter running. |
| Optocoupler MOSFET module per fan | Green PWM/GND + blue + LOAD −. Use the AOD4184 or IRLR7843 version. PWM about 500 Hz–1 kHz because the optocoupler is slow. |
| One S-75-5 (5 V 15 A) with two 10 A fused branches | Full load is about 8.5 A, too close for one 10 A fuse. Bus A: fans 1–4 (~4.8 A). Bus B: fans 5–7, the ESP32 and the breadboard (~4.1 A). |
| Data sent online only | No SD card or clock module: time comes from the internet. A 4G MiFi router is the backup if venue Wi-Fi drops; otherwise that period's data is lost. |
| Test bench without the power supply | Laptop powers ESP32 + sensor; a 5 V phone charger powers one fan through its step-up and MOSFET. The last stage moves the sensor to a NodeMCU and tests the wired link. |
| Removed from the plan | Presence (mmWave) sensor, temperature sensor, SD card, RTC, ESP-NOW wireless link, extra ESP32s, sensors at acrylic/empty cells, E27 lamp holders. |

## 2. Read first: rules that prevent shorts and burned parts

These apply to the test **and** the final build. Most damage happens in the 2 seconds after power-on.

### Power & short circuits

1. **Wire with everything unplugged.** No USB, no charger, no wall plug while you connect or move any wire.
2. **Measure every 5 V source before use.** Multimeter on DC volts: it must read 4.9–5.2 V. This includes phone chargers and the S-75-5. Never use the 24 V adapter in this project.
3. **Set every step-up (XL6009) to 9.5 V before a fan touches it.** Power it with nothing on its output, measure OUT+ to OUT− and turn the trimmer screw. New modules are often set far higher. The fan motors take about 10 V max.
4. **Before first power-on, do a short check.** Multimeter on continuity (beep): touch +5 V and GND. It must **NOT** beep. If it beeps, there is a short; find it before powering.
5. **Power on, watch for 10 seconds.** Hand near (not on) the parts. Any smell, smoke, heat or a dimming LED: unplug immediately.
6. **One change at a time.** Add one sensor or one fan, test, then the next. If something fails you know which step caused it.
7. **No bare metal.** Twist and tin wire ends for screw terminals; cover joints with heat-shrink; trim loose strands that could bridge two terminals.
8. **Never work on the 220 V side with the plug in.** Close the PSU's orange cover. Mains wiring checked by an experienced person before first use.

### Protecting the ESP32 & sensors

1. **ESP32 and NodeMCU pins are 3.3 V only.** Never connect +5 V to any GPIO, D-pin or to the 3V3/3V pin. This instantly kills the board.
2. **Never connect a fan to an ESP32 pin.** Fans only connect to the MOSFET module's blue **+** and **LOAD** terminals. The ESP32 only sends the PWM signal.
3. **HC-SR04 ECHO never goes straight into an ESP32 or NodeMCU pin.** The HC-SR04 runs on 5 V and its ECHO output is 5 V. Always pass ECHO through the 1 kΩ / 2 kΩ divider (test) or a level shifter channel (final). TRIG and VCC/GND connect directly.
4. **Module grounds:** ESP32 GND goes to the module's **green GND** (next to PWM). The blue **−** goes to the 5 V supply's GND. Your module has an optocoupler, so these two sides are separate inside it.
5. **Do not use USB and the 5V/VIN wire at the same time.** When the ESP32 is fed from the 5 V supply and you plug in a laptop to upload, first disconnect the red wire to 5V/VIN (keep GND).
6. **Diode direction matters.** Your module has its own diode; an external 1N5819 across the fan is optional. If you add it, the white band goes to the fan's **+** (red). Reversed, it shorts the supply.
7. **Breadboard: signals and board power only.** NodeMCUs, level shifters and sensor wires only (under 0.5 A in total). Fan power, step-ups and MOSFETs never go on the breadboard. No board pin may sit in a +/− rail hole.

### Wire colours used in the diagrams

| Colour | Meaning |
|---|---|
| red | +5 V |
| magenta (diagram only) | +9.5 V after a step-up. Real wire is red: label it "9.5 V" |
| black | GND (0 V) |
| orange | 3.3 V |
| blue | TRIG |
| green | ECHO |
| yellow | PWM (fan speed) |
| brown | 220 V mains |
| dashed purple | wireless |

**Tools for every step:** multimeter, wire stripper, small screwdriver, heat-shrink or tape. **Label names vary between sellers:** 5V may be printed VIN; 3V3 may be 3.3V; GPIO16 may be D16 or 16; the MOSFET signal pin may be PWM, SIG or TRIG. If a label on your board doesn't match this guide, stop and send a photo before wiring.

## 3. Test setup: one fan, one sensor, no power supply

Laptop powers the ESP32 and the sensor. A 5 V phone charger (via a cut USB cable) powers the fan through its XL6009 step-up and the MOSFET module.

```
Laptop ──USB (T1)──► ESP32
  ESP32 5V/VIN ──(T2,T4)──► HC-SR04 VCC          ESP32 GND ──(T3,T5)──► HC-SR04 GND
  ESP32 GPIO13 ──(T6)────► HC-SR04 TRIG
  HC-SR04 ECHO ──(T7)──► [1 kΩ T8] ──┬──(T9)──► ESP32 GPIO34
                                     └──[2 kΩ T10]──► GND
  ESP32 GPIO16 ──(T11)──► MOSFET green PWM      ESP32 GND ──(T12)──► MOSFET green GND

Charger +5 V ──(T13)──► XL6009 IN+       Charger GND ──(T14)──► XL6009 IN−
XL6009 OUT+ (9.5 V) ──(T15)──► MOSFET blue +  ◄──(T17)── fan red
XL6009 OUT−         ──(T16)──► MOSFET blue −
MOSFET blue LOAD    ◄──(T18)── fan black
```

**Stage 6 (NodeMCU link):** move the sensor to a NodeMCU (VCC → VIN, TRIG → D0, divider point → D1, GND → G), power the NodeMCU from a second laptop USB port (T19), and connect NodeMCU **TX → ESP32 GPIO27** (T21) and **G → ESP32 GND** (T22).

- The fan never draws power from the ESP32 or laptop.
- The sensor's 5 V ECHO passes the 1 kΩ / 2 kΩ divider, so GPIO34 sees about 3.3 V.
- The module's optocoupler keeps the ESP32 side and the fan power side electrically separate.
- Pins avoid the ESP32's boot pins (0, 2, 5, 12, 15) and flash pins (6–11).

> **Before plugging in the charger:** measure the cut USB cable: +4.9 to +5.2 V with red as +. **Then set the step-up:** with NOTHING on its output, plug in the charger and turn the XL6009 trimmer until OUT+ to OUT− reads **9.5 V**. Unplug, then connect the module and fan.

## 4. Test procedure: build it in stages

### Stage 0: Prepare

- Fan converted (board removed), labelled **max 10 V**.
- Cut USB cable: strip 1 cm of red + black, cut back the green/white wires and tape them.
- Multimeter: charger + cable reads **4.9–5.2 V**, red = +.

**Pass:** Correct voltage measured, no bare strands.

### Stage 1: ESP32 alone

- Plug ESP32 into the laptop. Upload a simple test sketch that prints to the serial monitor.
- Nothing else connected.

**Pass:** Text appears in the serial monitor; board stays cool.

### Stage 2: Add the sensor

- **Unplug USB.** On the breadboard: VCC→ESP32 **5V/VIN**, GND→GND, TRIG→GPIO13.
- ECHO → **1 kΩ** → GPIO34, and GPIO34 → **2 kΩ** → GND. Check resistor values with the multimeter first. **Never wire ECHO straight to GPIO34.**
- Plug USB back in. Print distance readings.
- Hold a book at 20, 50 and 100 cm; compare with a tape measure.

**Pass:** Readings within ~2 cm; no reading when nothing is in front.

### Stage 3: Step-up + fan (no ESP32)

- Charger red → XL6009 **IN+**, black → **IN−**. **Nothing on OUT.**
- Plug in; turn the trimmer slowly until OUT+ to OUT− reads **9.5 V**. Unplug.
- Fan red → OUT+, fan black → OUT−. Plug in again.

**Pass:** Fan clearly stronger than on 5 V; step-up only warm. Doesn't spin? Unplug, re-check polarity.

### Stage 4: Fan through MOSFET

- **Everything unplugged.** Wire as on page 3: charger → XL6009 IN; XL6009 OUT+ and fan red both into blue **+**; OUT− → blue **−**; fan black → **LOAD**.
- ESP32 GPIO16 → green **PWM**; ESP32 GND → green **GND**.
- Use a **low PWM frequency (about 500 Hz–1 kHz)**. The optocoupler is slow; at high frequency the fan won't respond and the MOSFET heats up.
- Continuity check: charger +5 V vs GND, and OUT+ vs OUT−, must NOT beep.
- Plug USB, then charger. Run a sketch that steps speed 0 → 40 → 70 → 100%.

**Pass:** Fan speed changes with each step. Note the lowest % where it still starts by itself.

### Stage 5: Distance → speed

- Combine stages 2 and 4: the sensor distance sets the fan speed (with a 1–2 s ramp, no sudden jumps).
- Run for 30 minutes. Touch-check the MOSFET, the XL6009 and the fan motor afterwards.

**Pass:** Responds smoothly to your hand; module only slightly warm.

### Stage 6: NodeMCU link + data online

- Move the sensor (with its divider) to a NodeMCU: TRIG → D0, ECHO divider → D1, VCC → VIN, GND → G. NodeMCU **TX → ESP32 GPIO27**, NodeMCU G → ESP32 GND.
- ESP32 prints the distances it receives; then connect it to Wi-Fi (or a hotspot) and send each reading online.

**Pass:** Distances arrive at the ESP32 and appear online within a few seconds.

### Why the ECHO divider (and level shifter) is needed

The HC-SR04 runs on **5 V** and its ECHO pin outputs 5 V; ESP32 pins accept at most about 3.6 V. The two resistors split it: 5 V × 2 k / (1 k + 2 k) ≈ **3.3 V**. No 2 kΩ resistor? Use **two 1 kΩ in series**. **Final build:** a 4-channel level shifter does the same job: HV = 5 V, LV = 3V3, GND = GND, each ECHO on an HV channel, the matching LV channel to the ESP32 pin. TRIG connects directly.

**Testing without resistors?** The only safe way is to power the HC-SR04 from **3V3** instead of 5 V, so ECHO is 3.3 V. Many HC-SR04s work poorly or not at all on 3.3 V; if readings are erratic, use the divider. Never connect a 5 V ECHO straight to an ESP32 pin.

## 5. Final design: power wiring

One S-75-5 (5 V 15 A) with **two 10 A fused branches**. Full load is about 8.5 A.

```
Wall ─► power strip (earth + switch) ─► PSU S-75-5  (L brown, N blue, PE green-yellow)

PSU +V ─┬─ FUSE A 10A ─► +5 V bus A ─► XL6009 F1–F4 ─► MOSFET F1–F4 ─► fans 1–4      (~4.8 A)
        └─ FUSE B 10A ─► +5 V bus B ─► XL6009 F5–F7 ─► MOSFET F5–F7 ─► fans 5–7      (~4.1 A)
                                    ├─► ESP32 A (5V/VIN, terminal adapter)
                                    └─► link-cable Wagos ─► link cable ─► breadboard + / − rails
                                         (rails feed NodeMCU B1 + B2 VIN/G, 7× HC-SR04 VCC/GND, level shifter HV)
PSU −V ──────────────────► GND bus (shared, no fuse) ─► every XL6009 IN−, ESP32 GND, link cable GND

Each fan row:  bus ─► XL6009 IN ; XL6009 OUT+ (9.5 V) ─► 3-port Wago ─► MOSFET blue +  and  fan red
               XL6009 OUT− ─► MOSFET blue − ;  MOSFET blue LOAD ─► fan black
```

- **Mains side:** plug OUT while wiring L/N/earth. Close the orange cover. Have it checked before first power-on.
- **Order of power-on:** PSU alone → 5.0 V → each XL6009 alone → 9.5 V → then fans, one at a time.
- **Mount the PSU** screwed down with air gaps, inside the plinth, terminals out of visitors' reach.
- **Never link bus A to bus B.** Only the GND side is shared.

## 6. Final design: signal wiring and data

ESP32 A (on its terminal adapter, in the electronics box) drives the fans and uploads. Two NodeMCU (ESP8266) boards on a breadboard behind the middle of the panel read the sensors and send distances to A over wires (no ESP-NOW).

```
ESP32 A   GPIO16,17,18,19,21,22,23 ──► MOSFET F1…F7 green PWM     ESP32 A GND ──► every module green GND
ESP32 A   GPIO27 ◄── link cable blue ◄── NodeMCU B1 TX
ESP32 A   GPIO32 ◄── link cable white-blue ◄── NodeMCU B2 TX

Breadboard (behind the panel):
  B1  TRIG D0, D6, D7, D8 ─────────────────────────► S1…S4 TRIG
  B1  ECHO D1, D2, D5, RX ◄── LV │ LS1 │ HV ◄── S1…S4 ECHO (5 V)
  B2  TRIG D0, D6, D7     ─────────────────────────► S5…S7 TRIG
  B2  ECHO D1, D2, D5     ◄── LV │ LS2 │ HV ◄── S5…S7 ECHO (5 V)
  + rail ─► B1/B2 VIN, LS HV, sensor VCC     − rail ─► B1/B2 G, LS GND, sensor GND     B1 3V ─► LS1 LV, B2 3V ─► LS2 LV
```

- **Each reading sent online:** time, sensor ID (S1–S7), cell (A1–D6), distance (cm), fan ID + speed (%). Time comes from the internet (NTP).
- **No SD card:** readings during a Wi-Fi outage are lost. Keep the 4G MiFi as backup Wi-Fi.
- **PWM frequency:** about 500 Hz–1 kHz (slow optocoupler). **Sensors fire one at a time** (about 60 ms each).
- **B1 uses D8 and RX:** D8 is fine as a TRIG output; RX works as ECHO because B1 only sends data, so its serial port is set to **transmit-only** in the code. D3 and D4 stay unused (they affect booting).
- **Breadboard:** signals and board power only (under 0.5 A). Fan power, step-ups and MOSFETs never go on it.

## 7. Pin tables and cell map

### ESP32 A

| ESP32 A pin | Goes to | Wire |
|---|---|---|
| GPIO16 | MOSFET F1, green PWM | yellow |
| GPIO17 | MOSFET F2, green PWM | yellow |
| GPIO18 | MOSFET F3, green PWM | yellow |
| GPIO19 | MOSFET F4, green PWM | yellow |
| GPIO21 | MOSFET F5, green PWM | yellow |
| GPIO22 | MOSFET F6, green PWM | yellow |
| GPIO23 | MOSFET F7, green PWM | yellow |
| GPIO27 | ← NodeMCU B1 TX (link cable) | blue |
| GPIO32 | ← NodeMCU B2 TX (link cable) | white-blue |
| GND | every module's green GND | black |
| 5V / VIN | +5 V bus B | red |
| GND | GND bus | black |

### Sensors (NodeMCU B1 and B2)

| Sensor | Board | TRIG | ECHO | Shifter | Fan |
|---|---|---|---|---|---|
| S1 | B1 | D0 (GPIO16) | D1 (GPIO5) | LS1 ch1 | Fan 1 |
| S2 | B1 | D6 (GPIO12) | D2 (GPIO4) | LS1 ch2 | Fan 2 |
| S3 | B1 | D7 (GPIO13) | D5 (GPIO14) | LS1 ch3 | Fan 3 |
| S4 | B1 | D8 (GPIO15) | RX (GPIO3) | LS1 ch4 | Fan 4 |
| S5 | B2 | D0 (GPIO16) | D1 (GPIO5) | LS2 ch1 | Fan 5 |
| S6 | B2 | D6 (GPIO12) | D2 (GPIO4) | LS2 ch2 | Fan 6 |
| S7 | B2 | D7 (GPIO13) | D5 (GPIO14) | LS2 ch3 | Fan 7 |

### Fans

| Fan | MOSFET | Sensor | Fuse / bus | Cell |
|---|---|---|---|---|
| Fan 1 | F1 | S1 | A |  |
| Fan 2 | F2 | S2 | A |  |
| Fan 3 | F3 | S3 | A |  |
| Fan 4 | F4 | S4 | A |  |
| Fan 5 | F5 | S5 | B |  |
| Fan 6 | F6 | S6 | B |  |
| Fan 7 | F7 | S7 | B |  |

Sensors: VCC/GND → breadboard rails, TRIG direct, ECHO only through its shifter channel. Shifters: HV → + rail, LV → its NodeMCU's 3V, GND → − rail. NodeMCUs: VIN → + rail (not VU), G → − rail. **When a fan moves to another cell, move its sensor with it** and update the cell map (columns A–D left to right, rows 1–6 top to bottom).

## 8. Before every power-on: checklist

**Supply**

- [ ] PSU measured alone: 5.0–5.1 V between +V and −V.
- [ ] Every XL6009 measured: 9.5 V out with nothing connected.
- [ ] Both 10 A fuses (A and B) inserted, next to the PSU.
- [ ] Orange mains cover closed; earth wire connected.

**Shorts**

- [ ] Continuity between +5 V and GND does NOT beep.
- [ ] No loose strands at screw terminals; joints covered.
- [ ] No board pin in a breadboard rail; rails checked for splits.

**Polarity**

- [ ] Every XL6009: IN from the 5 V buses, OUT to its module. Fan red to blue +, black to LOAD.
- [ ] Any extra diode: white band to fan red (+).
- [ ] ESP32: red to 5V/VIN. NodeMCUs: red to VIN (not VU). Never to 3V3/3V.

**Signals**

- [ ] Only 3.3 V or signal wires touch GPIO pins.
- [ ] HC-SR04: VCC on 5 V; every ECHO through its shifter channel, never direct.
- [ ] ESP32 GND to every green GND. Link cable: B1 TX → GPIO27, B2 TX → GPIO32.

**Power-on**

- [ ] Plug in, watch 10 s: no smell, smoke, heat.
- [ ] ESP32 LEDs on; fans respond to a hand in front of the sensors.
- [ ] Wiggle-test the breadboard wires while watching readings. Laptop needed? Disconnect 5V/VIN first.

> **If something smells or smokes:** unplug the wall plug (or charger) first, then USB. Don't touch parts for a few minutes. Replace any part that got hot or discoloured.

> **During the exhibition:** power off before swapping a fan or disc. Re-check polarity before powering on, and update the cell map.

## 9. Cable schedule: every wire, from where to where

Each row is one wire. IDs match the labels on the wires and the cable maps.

### TEST BENCH (page 3): ESP32 stays OFF the breadboard; use jumpers from its pins

| ID | From | To | Cable | Colour | Length | How to terminate / notes |
|---|---|---|---|---|---|---|
| T1 | Laptop USB port | ESP32 USB port | USB data cable | – | 1 m | Must be a data cable. This is the ESP32's only power in the test. |
| T2 | ESP32 pin 5V/VIN | Breadboard + rail (red line) | Jumper F–M | red | 20 cm | Female end on the ESP32 pin, male end in the breadboard rail. |
| T3 | ESP32 pin GND | Breadboard − rail (blue line) | Jumper F–M | black | 20 cm | Use the GND pin next to 3V3 or VIN; both are the same. |
| T4 | HC-SR04 pin VCC | Breadboard + rail | Jumper F–M | red | 20 cm | Female end on the sensor pin. |
| T5 | HC-SR04 pin GND | Breadboard − rail | Jumper F–M | black | 20 cm |  |
| T6 | HC-SR04 pin TRIG | ESP32 GPIO13 | Jumper F–F | blue | 20 cm | Direct, no resistor needed on TRIG. |
| T7 | HC-SR04 pin ECHO | Breadboard row 10 (any free row) | Jumper F–M | green | 20 cm | **Never to the ESP32 directly.** |
| T8 | Breadboard row 10 | Breadboard row 15 | 1 kΩ resistor | – | – | Resistor legs straddle the two rows. Colour bands brown-black-red. |
| T9 | Breadboard row 15 | ESP32 GPIO34 | Jumper M–F | green | 20 cm | This row is the ~3.3 V point. |
| T10 | Breadboard row 15 | Breadboard − rail | 2 kΩ resistor | – | – | Bands red-black-red. Or two 1 kΩ in series via a spare row. |
| T11 | ESP32 GPIO16 | MOSFET green **PWM** screw | Jumper F–M | yellow | 20 cm | Male pin into the screw terminal; tighten and tug-test. |
| T12 | Breadboard − rail | MOSFET green **GND** screw | Jumper M–M | black | 20 cm | Signal ground for the optocoupler. |
| T13 | Charger cable red (+5 V) | XL6009 **IN+** | Cut USB cable | red | 1 m | Tin the end. Measure 5 V and polarity first. |
| T14 | Charger cable black (GND) | XL6009 **IN−** | Cut USB cable | black | 1 m | Tin the end. |
| T15 | XL6009 **OUT+** (9.5 V) | MOSFET blue **+** screw | 22 AWG | red, label 9.5 V | 15 cm | Set OUT to 9.5 V **before** connecting. Shares the screw with T17 (twist together first). |
| T16 | XL6009 **OUT−** | MOSFET blue **−** screw | 22 AWG | black | 15 cm |  |
| T17 | Fan red (+) | MOSFET blue **+** screw | 24 AWG lead | red | 30 cm | Same screw as T15. |
| T18 | Fan black (−) | MOSFET blue **LOAD** screw | 24 AWG lead | black | 30 cm | The MOSFET switches this wire. |
| T19 | Laptop USB (2nd port) | NodeMCU USB port | USB data cable | – | 1 m | Stage 6 only. Powers the NodeMCU during the test. |
| T20 | Sensor wires T4, T6 and divider row 15 | NodeMCU **VIN**, **D0**, **D1** | same jumpers | – | – | Stage 6: move VCC → VIN, TRIG → D0, divider point → D1 (instead of the ESP32). GND → NodeMCU G. |
| T21 | NodeMCU **TX** | ESP32 **GPIO27** | Jumper F–F | blue | 20 cm | The wired link. 3.3 V to 3.3 V, no resistor needed. |
| T22 | NodeMCU **G** | ESP32 **GND** | Jumper F–F | black | 20 cm | Shared ground for the link. |

### FINAL · POWER (page 5)

| ID | From | To | Cable | Colour | Length | How to terminate / notes |
|---|---|---|---|---|---|---|
| P1 | Wall socket | Power strip with switch | Strip's own cord | – | – | Strip must have earth (arde). |
| P2 | Power strip | PSU **L**, **N**, **PE** (earth) | 3×0.75 mm² cord + plug | brown / blue / green-yellow | 2 m | brown → L, blue → N, green-yellow → earth. 0.75 mm² ferrules. Close the orange cover. Have it checked. |
| P3A | PSU **+V** | Fuse holder A (input lead), 10 A | 16 AWG | red | ≤ 10 cm | Both P3A and P3B go into the PSU's one +V screw: twist + tin together, or one 1.5 mm² twin ferrule. |
| P3B | PSU **+V** | Fuse holder B (input lead), 10 A | 16 AWG | red | ≤ 10 cm | Same screw as P3A. Fuses as close to the PSU as possible. |
| P4A | Fuse holder A (output lead) | +5 V **bus A** Wago (input) | 16 AWG | red, label A | as needed | Bus A = 1× Wago 221-415: input + XL6009 F1–F4. |
| P4B | Fuse holder B (output lead) | +5 V **bus B** Wago #1 (input) | 16 AWG | red, label B | as needed | Bus B = 2× Wago 221-415 linked: XL6009 F5–F7, ESP32 A, link cable. |
| P5 | PSU **−V** | GND bus Wago #1 (input) | 16 AWG | black | as needed | One shared GND bus, no fuse on the ground side. 1.5 mm² ferrule at the PSU. |
| P6 | Bus Wago #1 | Next Wago of the same bus | 16 AWG links | red / black | 5 cm each | Bus B: 2 Wagos linked. GND bus: 3 Wagos linked. Never link bus A to bus B. |
| P7 | +5 V **bus A** → F1–F4, **bus B** → F5–F7 | XL6009 **IN+** (F1–F7) | 20 AWG | red | 30 cm | 7 wires. Label F1…F7 at both ends. |
| P8 | GND bus | XL6009 **IN−** (F1–F7) | 20 AWG | black | 30 cm | 7 wires. |
| P9 | XL6009 **OUT+** (9.5 V) | Small 3-port Wago at each module | 20 AWG | red, label 9.5 V | 10 cm | **Set each XL6009 to 9.5 V with nothing connected first.** |
| P10 | Small 3-port Wago | Module blue **+** | 20 AWG | red | 5 cm | 0.5 mm² ferrule into the screw. |
| P11 | XL6009 **OUT−** | Module blue **−** | 20 AWG | black | 10 cm | Ferrule into the screw. |
| P12 | Small 3-port Wago (3rd port) | Fan cable red → female JST at the cell | 20 AWG | red | 2–2.5 m | 9.5 V. Runs up the panel. Solder to the JST pigtail, heat-shrink. |
| P13 | Module blue **LOAD** | Fan cable black → female JST at the cell | 20 AWG | black | 2–2.5 m | Runs next to P12; tie them together every 20 cm. |
| P14 | Fan motor pads + / − | Male JST pigtail | 24 AWG (pigtail) | red / black | 10 cm | Solder to the pads, hot glue over the joint. Red = + pad. |
| P15 | +5 V **bus B** / GND bus | ESP32 A terminal adapter **5V/VIN** / **GND** | 20 AWG | red / black | 30 cm | Ferrules into the adapter's screw terminals. **Never to 3V3.** |
| P16 | +5 V **bus B** / GND bus | Link cable power wires (via two 3-port Wagos) | 20 AWG → UTP | red / black | 20 cm | +5 V Wago joins orange + green; GND Wago joins white-orange + white-green + brown + white-brown. |
| P17 | Link cable far end (behind the panel) | Breadboard **+** rail / **−** rail | UTP solid core | UTP colours | 2–3 m | Solid UTP wires plug straight into the rail holes: 2 wires into +, 4 into −. Check rails aren't split. |

### FINAL · SIGNALS (page 6)

| ID | From | To | Cable | Colour | Length | How to terminate / notes |
|---|---|---|---|---|---|---|
| S1 | ESP32 A GPIO16, 17, 18, 19, 21, 22, 23 | Module F1…F7 green **PWM** | 22 AWG hook-up | yellow | ≤ 40 cm | One wire per module, in order (GPIO16 → F1 … GPIO23 → F7). Tinned or 0.34 mm² ferrule. |
| S2 | ESP32 A **GND** terminal | Signal-GND Wago pair | 22 AWG | black | 20 cm |  |
| S3 | Signal-GND Wago pair | Module F1…F7 green **GND** | 22 AWG | black | ≤ 40 cm | 7 wires. |
| S4 | B1 **3V** pin / B2 **3V** pin | LS1 **LV** / LS2 **LV** | Solid jumper | orange | 5–10 cm | Each shifter's LV from its own NodeMCU. The only wires that use 3V. |
| S5 | Breadboard **+** rail | LS1 **HV** and LS2 **HV** | Solid jumper | red | 5–10 cm |  |
| S6 | Breadboard **−** rail | LS1 and LS2 **GND** (both GND pins on each) | Solid jumper | black | 5–10 cm | Many shifters have a GND pin on each side: connect both. |
| S7 | B1 **D1, D2, D5, RX** | LS1 LV1, LV2, LV3, LV4 | Solid jumper | green | 5–10 cm | S1–S4 ECHO, 3.3 V side. RX works because B1 sends data only (set serial to transmit-only). |
| S8 | B2 **D1, D2, D5** | LS2 LV1, LV2, LV3 | Solid jumper | green | 5–10 cm | S5–S7 ECHO, 3.3 V side. |
| S9 | LS1 HV1…HV4, LS2 HV1…HV3 | Sensor cable ECHO wire of S1…S7 | UTP solid core | UTP colour (map below) | – | 5 V side. UTP wire plugs into the hole next to the HV pin's row. |
| S10 | B1 **D0, D6, D7, D8** / B2 **D0, D6, D7** | Sensor cable TRIG wire of S1–S4 / S5–S7 | UTP solid core | UTP colour | – | Direct, no resistor or shifter needed. D8 is fine as an output. |
| S11 | Breadboard **+** / **−** rails | Sensor cable VCC and GND wire of each sensor | UTP solid core | UTP colour | – | 7 × VCC into the + rail, 7 × GND into the − rail. |
| S12 | Sensor cable far end | HC-SR04 pins VCC, TRIG, ECHO, GND | Half of a 4-pin F–F jumper | – | 1–1.5 m | Solder each UTP wire to the jumper wire in the sensor's pin order. Heat-shrink each, then one over all four. |
| S13 | B1 **VIN** / **G**, B2 **VIN** / **G** | Breadboard **+** / **−** rails | Solid jumper | red / black | 5 cm | VIN, **not VU** and never 3V. |
| S14 | B1 **TX** | Link cable **blue** → ESP32 A **GPIO27** | UTP solid core | blue | 2–3 m | Into the ESP32 adapter's GPIO27 screw terminal (ferrule or tinned). |
| S15 | B2 **TX** | Link cable **white-blue** → ESP32 A **GPIO32** | UTP solid core | white-blue | 2–3 m | Same as S14, GPIO32 terminal. |

### UTP colour map (2 sensors per cable)

| UTP wire | 1st sensor on the cable | UTP wire | 2nd sensor on the cable |
|---|---|---|---|
| orange | VCC (5 V) | blue | VCC (5 V) |
| white-orange | GND | white-blue | GND |
| green | TRIG | brown | TRIG |
| white-green | ECHO | white-brown | ECHO |

Sensor cables: 4 short UTP cables from the breadboard: S1+S2, S3+S4, S5+S6, S7 (blue/brown pairs unused). Label each end.

### Link cable (1 UTP, box → breadboard)

| Link cable wire | Box end | Breadboard end |
|---|---|---|
| orange + green | +5 V Wago (bus B) | + rail |
| white-orange + white-green | GND Wago | − rail |
| brown + white-brown | GND Wago | − rail |
| blue | ESP32 A GPIO27 | B1 TX row |
| white-blue | ESP32 A GPIO32 | B2 TX row |

### Termination rules

- **Screw terminals:** stranded wire always gets a ferrule (or is twisted and tinned). No loose strands.
- **Wago:** strip exactly 11 mm, push in fully, close the lever, tug-test.
- **Solder joints:** slide heat-shrink on before soldering; shrink it fully over the joint. Never tape alone.
- **Jumper (dupont) pins:** fine for the test bench and inside the box; secure with a dab of hot glue in the final build so vibration can't pull them off.
- **Breadboard:** solid-core wires only (UTP wires plug straight in), cut to length and lying flat; a dab of hot glue on each; every cable tied to the frame so a pull never reaches the holes. Wiggle-test while watching readings.
- **Labels:** every wire labelled at both ends with its ID (P7-F3, S9-S5…). Matches this table.
- **Routing:** power cables (red/black) and signal cables (UTP, yellow, green) in separate bundles; cross at right angles if they must.

### Why no resistors in the final design?

The resistors were never for the HC-SR04 itself. They protect the **ESP32's ECHO input**, which can't take the 5 V the sensor sends back. In the final build the **level shifter module** does that same job: each channel has a small transistor and its own built-in resistors that turn the 5 V ECHO into 3.3 V. It's tidier and sturdier than 14 loose resistors on a board, and plugs in with jumpers. **Either method is safe**: if you prefer, you can keep resistor dividers (1 kΩ + 2 kΩ per sensor) in the final build and skip the level shifters. What you must **never** do is connect an HC-SR04 ECHO straight to an ESP32 pin.

## 10. Cable maps and breadboard layout (summary of the drawn pages in the PDF)

| Cable type | Used for (IDs) |
|---|---|
| Mains cord 3×0.75 mm² | P2 · wall → PSU |
| 16 AWG red / black | P3A–P6 · PSU → 2 fuses → buses |
| 20 AWG red / black | P7–P11, P15–P16 · buses → step-ups, ESP32, link-cable Wagos |
| Fan pair, 20 AWG red + black (9.5 V) | P12/P13 · box → each fan, 2–2.5 m up the panel |
| 22 AWG / jumper (coloured) | S1–S3 in the box; S4–S8, S13 solid jumpers on the breadboard |
| UTP Cat5e, solid core | P17, S14/S15 link cable (box → breadboard) · S9–S12 sensor cables (breadboard → sensors) |
| 24 AWG + JST plug | P14 · fan motor pads → plug |

**Installation:** the PSU (fuses A and B) and the electronics box sit inside the plinth. Fan pairs and one UTP link cable leave the box through cable glands and run up the side of the panel. The link cable ends at the breadboard behind the middle of the panel; 4 short sensor cables run from there to the sensors.

**Inside the box:** +5 V bus A + bus B and the GND bus → 7 XL6009s → 3-port Wagos → MOSFET modules → fan pairs out; ESP32 A (terminal adapter) → MOSFET PWM and signal-GND Wagos; link-cable Wagos (+5 V, GND) and ESP32 GPIO27/32 → link cable out.

### Breadboard: what plugs where

**NodeMCU B1 (sensors S1–S4)**

| Pin | GPIO | Connects to | ID |
|---|---|---|---|
| VIN | – | + rail (**not VU**) | S13 |
| G | – | − rail | S13 |
| 3V | – | LS1 LV | S4 |
| D0 / D6 / D7 / D8 | 16/12/13/15 | TRIG of S1 / S2 / S3 / S4 (sensor cable) | S10 |
| D1 / D2 / D5 / RX | 5/4/14/3 | LS1 LV1 / LV2 / LV3 / LV4 | S7 |
| TX | 1 | link cable blue → ESP32 GPIO27 | S14 |
| D3, D4, VU, A0, S-pins | – | leave empty |  |

**NodeMCU B2 (sensors S5–S7)**

| Pin | GPIO | Connects to | ID |
|---|---|---|---|
| VIN / G | – | + rail / − rail | S13 |
| 3V | – | LS2 LV | S4 |
| D0 / D6 / D7 | 16/12/13 | TRIG of S5 / S6 / S7 (sensor cable) | S10 |
| D1 / D2 / D5 | 5/4/14 | LS2 LV1 / LV2 / LV3 | S8 |
| TX | 1 | link cable white-blue → ESP32 GPIO32 | S15 |
| D3, D4, D8, RX, VU, A0 | – | leave empty |  |

**Level shifters LS1 / LS2** (labels on your module may be in a different order)

| Pin | Connects to | ID |
|---|---|---|
| LV | its NodeMCU's 3V | S4 |
| HV | + rail (5 V) | S5 |
| GND (both) | − rail | S6 |
| LV1…LV4 | NodeMCU ECHO pins (see above) | S7/S8 |
| HV1…HV4 | sensor cable ECHO wires (LS2: HV4 unused) | S9 |

Sensor cables: VCC wires into the + rail, GND wires into the − rail (S11). Before power-on: no NodeMCU pin in a rail hole; beep-test + rail vs − rail (must NOT beep); check each rail is continuous end to end. Hot-glue dabs on board edges and wire ends; cable-tie every cable to the frame.

## 11. Shopping list: everything still needed

**You already have:** Power supply S-75-5 (5 V 15 A); 16 AWG wire, red + black; 10 A blade fuse ×1 (need 2 + spares); Soldering iron + flux paste; MOSFET module ×1 (check chip code); E27 fans (some converted); HC-SR04 sensors (need 8); ESP32 ×1 + 2 ESP32 terminal adapters; 2× NodeMCU v3 (ESP8266) + breadboard.

**No longer needed:** More ESP32 boards (NodeMCUs used); ESP8266 terminal boards; Sensor 5 V / GND Wagos (rails now); LD2410C presence sensor; SHT31 / DHT22 temp sensor; MicroSD module + card; DS3231 RTC module; E27 lamp holders.

### A. CONTROLLERS, MODULES & SENSORS

|  | Item | Spec / what to search for | Qty | For | Why |
|---|---|---|---|---|---|
| ☐ | ESP32 DevKit V1 (spare) | Optional but recommended: the whole installation depends on your one ESP32. Same model as yours so it fits the terminal adapter. | 1 (optional) | Final | Backup for ESP32 A |
| ☐ | USB data cables | Micro-USB for the NodeMCUs, plus one that fits your ESP32. Must be **data** cables, not charge-only. | 3 (one per board) | Test + final | Uploading code, serial monitor |
| ☐ | MOSFET module, optocoupler type | Same listing as the one you have (green PWM/GND, blue + LOAD −). Ask the seller for the **AOD4184 or IRLR7843** version, **not FR120N**. Trigger 3.3–20 V; load side must accept ≥ 10 V (most say 5–36 V). | 7 more (8 total) | Test + final | One per fan + 1 spare |
| ☐ | XL6009 step-up (boost) module | Adjustable DC-DC boost, input 3–32 V, output 5–35 V, 4 A switch. Search: **XL6009 step up**. **Not** MT3608 (too weak for ~1.2 A). | 8 (7 + 1 spare) | Test + final | 5 V → 9.5 V for each fan motor (~10 V motors) |
| ☐ | HC-SR04 (only if you have fewer than 8) | Same type as yours. Count what you have first. | top up to 8 (7 + 1 spare) | Test + final | One sensor per fan cell |
| ☐ | Logic level converter, 4-channel | Bi-directional **BSS138** type, 5 V ↔ 3.3 V. Search: **logic level converter 4 channel**. Usually needs its header pins soldered. | 3 (2 + 1 spare) | Final | Brings each 5 V ECHO down to 3.3 V for the NodeMCUs |
| ☐ | Resistors 1 kΩ and 2 kΩ, 1/4 W | Or a small resistor kit that includes both values (two 1 kΩ in series also make 2 kΩ). | 10 of each | Test | ECHO divider on the breadboard test |
| ☐ | Schottky diode 1N5819 (optional) | 1 A 40 V. Your module already has a diode; these are extra protection. | 10 | Final | Across each fan, white band to red |

### B. FANS

|  | Item | Spec / what to search for | Qty | For | Why |
|---|---|---|---|---|---|
| ☐ | E27 fan, same model as your newest | Same seller and same listing, ideally one order, so all motors match (yours run at about 10 V). Confirm the motor voltage with the seller. | enough for 7 working + 2 spare | Final | Equal speed per PWM % keeps the data comparable |

### C. POWER & DISTRIBUTION

|  | Item | Spec / what to search for | Qty | For | Why |
|---|---|---|---|---|---|
| ☐ | Power cord with earth plug | 3-core **3×0.75 mm²** (NYMHY) with SNI plug that has earth (arde), 2–3 m. | 1 | Final | Wall → PSU (L, N, earth) |
| ☐ | Power strip with earth + switch | Search: **stop kontak arde saklar**, 3–4 sockets. | 1 | Final | Main on/off at the venue |
| ☐ | Inline blade fuse holder | **Standard ATO/ATC** size (same as your red 10 A fuse), rated ≥ 10 A, leads 14–16 AWG, with cover. | 3 (2 + 1 spare) | Final | Fuse A (fans 1–4) and fuse B (fans 5–7, ESP32, breadboard) |
| ☐ | Blade fuse 10 A (red) | Standard ATO/ATC size, same as the holder. You have 1. | 5 more | Final | 2 in use + spares |
| ☐ | Wago 221-415 (5-port lever) | Genuine Wago or a good-quality copy. | 8 | Final | +5 V bus A (1) + bus B (2), GND bus (3), module signal GND (2) |
| ☐ | Wago 221-413 (3-port lever) |  | 11 (9 + 2 spare) | Final | 7 at the modules (XL6009 OUT+, module +, fan red) + 2 joining the link cable's power wires |
| ☐ | Wire 20 AWG silicone, RED | Flexible silicone insulation. | 20 m | Final | Fan and ESP32 power branches |
| ☐ | Wire 20 AWG silicone, BLACK |  | 20 m | Final | Ground branches |
| ☐ | Hook-up wire 22 AWG, 6 colours | Stranded; red, black, yellow, green, orange, blue (a 6-colour kit, ~5 m each). | 1 kit | Final | Signal wiring inside the box (S1–S8) |
| ☐ | Wire 24 AWG silicone, red + black | Thin and flexible for the small motor pads. | 3 m each | Test + final | Fan motor leads to connector |
| ☐ | 2-pin connector pairs, pre-wired | **JST-XH 2.54 mm** (or JST-PH 2.0; measure the fan's old plug). Male + female pigtails. | 12 pairs | Final | Fans unplug for weekly swaps |
| ☐ | Wire ferrules assortment | Insulated, must include **0.34, 0.5, 0.75 and 1.5 mm²** (22, 20, mains and 16 AWG). Search: **skun ferrule set**. | 1 box | Final | Clean wire ends in screw terminals |
| ☐ | Ferrule crimper | Self-adjusting, 0.25–10 mm². | 1 | Final | Crimps the ferrules |

### D. SENSOR WIRING & MOUNTING

|  | Item | Spec / what to search for | Qty | For | Why |
|---|---|---|---|---|---|
| ☐ | UTP Cat5e cable, **solid core** | Solid-core wires plug straight into the breadboard. 1 link cable (~3 m) + 4 sensor cables (~1.5 m each). | 15 m | Final | Link cable + sensor cables |
| ☐ | Solid-core jumper wire kit (pre-cut) | The flat, pre-bent breadboard wires (22 AWG, assorted lengths). | 1 box | Final | Tidy, vibration-proof breadboard wiring |
| ☐ | Small project box for the breadboard | Big enough for your breadboard, with a lid; drill holes for 5 cables and ventilation. | 1 | Final | Protects the breadboard behind the panel |
| ☐ | 4-pin female–female jumper, 20 cm | Cut in half: each half becomes a plug for one sensor, soldered to the UTP. | 4 (= 8 ends) | Final | Sensors plug on and off |
| ☐ | Sensor holder (HC-SR04 size) | Plastic bracket for HC-SR04. | 8 | Final | Fixes sensors behind the peepholes |
| ☐ | Double-sided foam tape | Strong foam type (e.g. 3M VHB). | 1 roll | Final | Mount holders, boxes |

### E. TEST BENCH

|  | Item | Spec / what to search for | Qty | For | Why |
|---|---|---|---|---|---|
| ☐ | Breadboard 830 points (optional) | You have one: test on it, then it becomes the final breadboard. Buy a second only if you want to keep a test board. | 0–1 | Test | Sensor + ESP32 test without soldering |
| ☐ | Jumper wires 20 cm | Male–male, male–female, female–female, 40 of each. | 1 set each | Test |  |
| ☐ | Alligator-clip test leads |  | 10 | Test | Temporary connections to the fan |
| ☐ | Old USB-A cable to cut | Any cable you can sacrifice. | 2 | Test | Charger → fan power |
| ☐ | 5 V 2 A phone charger | You probably own one. Measure it first. | 1 | Test | Powers the fan in the test |

### F. TOOLS

|  | Item | Spec / what to search for | Qty | For | Why |
|---|---|---|---|---|---|
| ☐ | Digital multimeter | With **continuity beep** and DC volts (e.g. DT9205A, ANENG). Includes probe leads. | 1 | Test + final | Most important safety tool |
| ☐ | Wire stripper | Automatic or adjustable, 0.2–6 mm². | 1 | Test + final | Clean strips without nicking wires |
| ☐ | Flush cutter (side cutter) |  | 1 | Test + final |  |
| ☐ | Precision screwdriver set | Must include a **2–2.5 mm flat** head for the small terminals. | 1 | Test + final |  |
| ☐ | Solder 60/40 rosin-core, 0.8 mm | **Leaded** (much easier than lead-free). Wash hands after use. | 1 roll (100 g) | Test + final | Fixes the "solder won't stick" problem |
| ☐ | Solder wick 2 mm | Desoldering braid. | 1 | Test + final | Removes excess solder and bridges |
| ☐ | Tip tinner + brass wool cleaner |  | 1 each | Test + final | Keeps the iron tip shiny |
| ☐ | Spare soldering tips | Fine conical + 2 mm chisel. **Must match your iron's model.** | 1 each | Test + final | Chisel = more heat into pads |
| ☐ | Helping hands / PCB holder | With clips and magnifier. | 1 | Test + final |  |
| ☐ | Isopropyl alcohol 99% + cotton buds |  | 1 bottle | Test + final | Cleans pads and flux residue |
| ☐ | Hot glue gun (small) + sticks |  | 1 | Test + final | Strain relief on soldered wires |
| ☐ | Heat-shrink tube assortment | 2–10 mm diameters. | 1 box | Test + final | Insulates every joint |
| ☐ | Lighter or small heat gun |  | 1 | Test + final | Shrinks the tubing |
| ☐ | Electrical tape |  | 2 rolls | Test + final |  |
| ☐ | Kapton tape | Heat-resistant. | 1 roll | Test + final | Protects plastic and nearby parts while soldering |
| ☐ | Safety glasses |  | 1 | Test + final | Solder and clipped leads can fly |

### G. MOUNTING & CABLE MANAGEMENT

|  | Item | Spec / what to search for | Qty | For | Why |
|---|---|---|---|---|---|
| ☐ | Project box with ventilation | About 200 × 120 × 75 mm, plastic. Drill vent holes if it has none. | 1 | Final | ESP32, modules, buses inside the plinth |
| ☐ | Cable glands PG7 and PG9 |  | 4 each | Final | Cables enter the box without chafing |
| ☐ | MDF or plywood backboard | About 30 × 40 cm. | 1 | Final | Mounts PSU and box inside the plinth |
| ☐ | M3 nylon standoff + screw + nut kit |  | 1 kit | Final | Mount boards off the backboard |
| ☐ | Wood screws 3.5 × 16 mm |  | 10 | Final | Screw PSU and box to the backboard |
| ☐ | Cable ties 150 mm |  | 100 | Final |  |
| ☐ | Adhesive cable-tie mounts |  | 30 | Final | Hold cables along the panel |
| ☐ | Spiral wrap or braided sleeve, 10 mm |  | 5 m | Final | Bundles wires going up the panel |
| ☐ | Labels | White heat-shrink markers or label tape + permanent marker. | 1 | Final | Label every wire: F1–F7, S1–S7, ESP32, B1/B2, bus A/B |

### H. INTERNET (data goes online only)

|  | Item | Spec / what to search for | Qty | For | Why |
|---|---|---|---|---|---|
| ☐ | Portable 4G MiFi router + data package | Any carrier with good signal at the venue. A few GB is plenty. | 1 (recommended) | Final | Backup if venue Wi-Fi drops; otherwise data is lost |

### I. RESEARCH EXTRAS (optional)

|  | Item | Spec / what to search for | Qty | For | Why |
|---|---|---|---|---|---|
| ☐ | Handheld anemometer | Cheap digital type. | 1 | Final | Air speed at each cell |
| ☐ | Tape measure 5 m + floor marking tape |  | 1 each | Final | Distance marks in front of the panel |

> **Before ordering:** (1) Ask the MOSFET seller which chip they ship; only AOD4184 or IRLR7843 work well at low voltage. (2) Measure the fan's old 2-pin plug: JST-XH (2.5 mm) or JST-PH (2.0 mm). (3) NodeMCUs use micro-USB; check your ESP32's port before buying cables. (4) Check your soldering iron's model before buying tips.
