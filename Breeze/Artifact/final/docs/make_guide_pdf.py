"""Builds Breeze_Point_2sensor_9fan_guide.pdf. Run: python3 make_guide_pdf.py"""
from pathlib import Path
from reportlab.lib.pagesizes import A4
from reportlab.lib import colors
from reportlab.lib.units import mm
from reportlab.lib.styles import ParagraphStyle
from reportlab.lib.enums import TA_LEFT
from reportlab.platypus import (BaseDocTemplate, PageTemplate, Frame, Paragraph, Spacer, Table,
                                TableStyle, PageBreak, KeepTogether, Preformatted)
from reportlab.graphics.shapes import Drawing, Rect, Line, String, Circle, Polygon, PolyLine
from reportlab.pdfbase import pdfmetrics
from reportlab.pdfbase.ttfonts import TTFont

F = "/usr/share/fonts/truetype/dejavu/"
pdfmetrics.registerFont(TTFont("Sans", F + "DejaVuSans.ttf"))
pdfmetrics.registerFont(TTFont("Sans-Bold", F + "DejaVuSans-Bold.ttf"))
pdfmetrics.registerFont(TTFont("Mono", F + "DejaVuSansMono.ttf"))
from reportlab.lib.fonts import addMapping
addMapping("Sans", 0, 0, "Sans"); addMapping("Sans", 1, 0, "Sans-Bold")
addMapping("Sans", 0, 1, "Sans"); addMapping("Sans", 1, 1, "Sans-Bold")

OUT = Path(__file__).with_name("Breeze_Point_2sensor_9fan_guide.pdf")

# ---------- colours (wiring guide code) ----------
RED = colors.HexColor("#d62728"); MAG = colors.HexColor("#c2189b"); BLK = colors.black
BLU = colors.HexColor("#1f62c9"); GRN = colors.HexColor("#1e9e3e"); YEL = colors.HexColor("#d4a000")
BRN = colors.HexColor("#8c564b"); ORG = colors.HexColor("#ef7d00")
INK = colors.HexColor("#1b1f24"); MUTED = colors.HexColor("#5b6470"); ACCENT = colors.HexColor("#0f6e8c")
BOXFILL = colors.HexColor("#f3f6f8"); WARNFILL = colors.HexColor("#fdecea"); TIPFILL = colors.HexColor("#e8f4f8")
GRID = colors.HexColor("#c9d1d9")

# ---------- text styles ----------
body = ParagraphStyle("body", fontName="Sans", fontSize=9.5, leading=13.5, textColor=INK, spaceAfter=4)
small = ParagraphStyle("small", parent=body, fontSize=8.5, leading=11.5)
cell = ParagraphStyle("cell", parent=body, fontSize=8.5, leading=11, spaceAfter=0)
cellb = ParagraphStyle("cellb", parent=cell, fontName="Sans-Bold")
h1 = ParagraphStyle("h1", fontName="Sans-Bold", fontSize=17, leading=21, textColor=ACCENT, spaceBefore=2, spaceAfter=8)
h2 = ParagraphStyle("h2", fontName="Sans-Bold", fontSize=12, leading=15, textColor=INK, spaceBefore=10, spaceAfter=5)
title = ParagraphStyle("title", fontName="Sans-Bold", fontSize=24, leading=29, textColor=INK, spaceAfter=4)
sub = ParagraphStyle("sub", fontName="Sans", fontSize=11, leading=15, textColor=MUTED, spaceAfter=12)
bullet = ParagraphStyle("bullet", parent=body, leftIndent=12, bulletIndent=2, spaceAfter=2, bulletFontName="Sans")
mono = ParagraphStyle("mono", fontName="Mono", fontSize=7.6, leading=10, textColor=INK)


def P(t, s=body): return Paragraph(t, s)
def bullets(items, s=bullet): return [Paragraph(i, s, bulletText="•") for i in items]


def table(rows, widths, header=True, zebra=True):
    data = [[c if not isinstance(c, str) else Paragraph(c, cellb if (header and r == 0) else cell)
             for c in row] for r, row in enumerate(rows)]
    t = Table(data, colWidths=widths, repeatRows=1 if header else 0)
    st = [("GRID", (0, 0), (-1, -1), 0.4, GRID), ("VALIGN", (0, 0), (-1, -1), "TOP"),
          ("LEFTPADDING", (0, 0), (-1, -1), 4), ("RIGHTPADDING", (0, 0), (-1, -1), 4),
          ("TOPPADDING", (0, 0), (-1, -1), 3), ("BOTTOMPADDING", (0, 0), (-1, -1), 3)]
    if header: st.append(("BACKGROUND", (0, 0), (-1, 0), colors.HexColor("#e3e9ee")))
    if zebra:
        for r in range(1 if header else 0, len(rows)):
            if r % 2 == 0: st.append(("BACKGROUND", (0, r), (-1, r), colors.HexColor("#f8fafb")))
    t.setStyle(TableStyle(st))
    return t


def callout(text, fill=TIPFILL, edge=ACCENT, label=None):
    p = Paragraph((f"<b>{label}</b> " if label else "") + text, body)
    t = Table([[p]], colWidths=[170 * mm])
    t.setStyle(TableStyle([("BACKGROUND", (0, 0), (-1, -1), fill), ("LINEBEFORE", (0, 0), (0, -1), 3, edge),
                           ("LEFTPADDING", (0, 0), (-1, -1), 8), ("RIGHTPADDING", (0, 0), (-1, -1), 8),
                           ("TOPPADDING", (0, 0), (-1, -1), 6), ("BOTTOMPADDING", (0, 0), (-1, -1), 6)]))
    return t


def warn(text): return callout(text, WARNFILL, RED, "Warning:")


def codeblock(text):
    t = Table([[Preformatted(text, mono)]], colWidths=[170 * mm])
    t.setStyle(TableStyle([("BACKGROUND", (0, 0), (-1, -1), colors.HexColor("#f4f4f2")),
                           ("BOX", (0, 0), (-1, -1), 0.4, GRID), ("LEFTPADDING", (0, 0), (-1, -1), 6),
                           ("TOPPADDING", (0, 0), (-1, -1), 5), ("BOTTOMPADDING", (0, 0), (-1, -1), 5)]))
    return t


# ---------- drawing helpers ----------
def box(d, x, y, w, h, label, fill=BOXFILL, size=9, sublabel=None):
    d.add(Rect(x, y, w, h, fillColor=fill, strokeColor=INK, strokeWidth=0.8, rx=3, ry=3))
    ty = y + h - 13
    d.add(String(x + w / 2, ty, label, fontName="Sans-Bold", fontSize=size, textAnchor="middle", fillColor=INK))
    if sublabel:
        for k, line in enumerate(sublabel.split("\n")):
            d.add(String(x + w / 2, ty - 11 - 10 * k, line, fontName="Sans", fontSize=7, textAnchor="middle", fillColor=MUTED))


def pin(d, x, y, name, side="r", color=INK):
    d.add(Circle(x, y, 2, fillColor=colors.white, strokeColor=INK, strokeWidth=0.7))
    if side == "r": d.add(String(x - 5, y - 3, name, fontName="Sans", fontSize=7.5, textAnchor="end", fillColor=color))
    else: d.add(String(x + 5, y - 3, name, fontName="Sans", fontSize=7.5, textAnchor="start", fillColor=color))


def wire(d, pts, color, w=1.6, dash=None):
    d.add(PolyLine(pts, strokeColor=color, strokeWidth=w, strokeDashArray=dash))


def dot(d, x, y, c=INK): d.add(Circle(x, y, 2.4, fillColor=c, strokeColor=c))


def label(d, x, y, t, color=MUTED, size=7, anchor="start", bold=False):
    d.add(String(x, y, t, fontName="Sans-Bold" if bold else "Sans", fontSize=size, textAnchor=anchor, fillColor=color))


def arrow(d, x1, y1, x2, y2, color=INK, w=1.4):
    d.add(Line(x1, y1, x2, y2, strokeColor=color, strokeWidth=w))
    import math
    a = math.atan2(y2 - y1, x2 - x1); L = 6
    d.add(Polygon([x2, y2, x2 - L * math.cos(a - 0.4), y2 - L * math.sin(a - 0.4),
                   x2 - L * math.cos(a + 0.4), y2 - L * math.sin(a + 0.4)], fillColor=color, strokeColor=color))


def resistor_h(d, x1, x2, y, text):
    d.add(Rect(x1, y - 4, x2 - x1, 8, fillColor=colors.white, strokeColor=INK, strokeWidth=0.8))
    label(d, (x1 + x2) / 2, y + 7, text, INK, 7.5, "middle", True)


def resistor_v(d, x, y1, y2, text):
    d.add(Rect(x - 4, y1, 8, y2 - y1, fillColor=colors.white, strokeColor=INK, strokeWidth=0.8))
    label(d, x + 8, (y1 + y2) / 2 - 3, text, INK, 7.5, "start", True)


def ground(d, x, y):
    for k, w in enumerate((8, 5, 2)):
        d.add(Line(x - w, y - 3 * k, x + w, y - 3 * k, strokeColor=INK, strokeWidth=1))


def legend(d, x, y, items):
    for k, (c, t) in enumerate(items):
        d.add(Line(x, y - 11 * k, x + 16, y - 11 * k, strokeColor=c, strokeWidth=2))
        label(d, x + 20, y - 11 * k - 2.5, t, INK, 7)


# ---------- diagrams ----------
def diagram_overview():
    d = Drawing(480, 180)
    box(d, 5, 115, 105, 50, "HC-SR04 #1", sublabel="Sensor 1")
    box(d, 5, 25, 105, 50, "HC-SR04 #2", sublabel="Sensor 2")
    box(d, 175, 50, 110, 90, "ESP32", fill=colors.HexColor("#e6f0f7"), sublabel="reads both sensors\nsets the fan speeds\n(PWM, 500 Hz)")
    box(d, 345, 105, 130, 60, "Group 1: F1–F4", sublabel="4 × (MOSFET module + fan)\nfans run on 5 V")
    box(d, 345, 15, 130, 60, "Group 2: F5–F9", sublabel="5 × (MOSFET module + fan)\nfans run on 5 V")
    arrow(d, 110, 140, 175, 115, GRN); label(d, 118, 145, "TRIG / ECHO", GRN)
    arrow(d, 110, 50, 175, 75, GRN); label(d, 118, 37, "TRIG / ECHO", GRN)
    arrow(d, 285, 115, 345, 137, YEL); label(d, 290, 131, "4 × PWM", YEL)
    arrow(d, 285, 75, 345, 47, YEL); label(d, 290, 52, "5 × PWM", YEL)
    return d


def diagram_sensor():
    d = Drawing(480, 215)
    box(d, 10, 45, 110, 150, "HC-SR04", sublabel="sensor 1 (sensor 2 the same)")
    for y, n in [(165, "VCC"), (135, "GND"), (105, "TRIG"), (75, "ECHO")]: pin(d, 120, y, n, "r")
    box(d, 360, 45, 115, 150, "ESP32", fill=colors.HexColor("#e6f0f7"))
    for y, n in [(165, "5V / VIN"), (135, "GND"), (105, "GPIO13 (2: GPIO33)"), (75, "GPIO34 (2: GPIO35)")]: pin(d, 360, y, n, "l")
    wire(d, [120, 165, 360, 165], RED); label(d, 240, 169, "+5 V", RED, 7.5, "middle")
    wire(d, [120, 135, 360, 135], BLK); label(d, 240, 139, "GND", BLK, 7.5, "middle")
    wire(d, [120, 105, 360, 105], BLU); label(d, 240, 109, "TRIG: direct, no resistor", BLU, 7.5, "middle")
    wire(d, [120, 75, 175, 75], GRN); resistor_h(d, 175, 215, 75, "1 kΩ")
    wire(d, [215, 75, 360, 75], GRN); dot(d, 260, 75, GRN)
    label(d, 300, 79, "≈ 3.3 V", GRN, 7.5, "middle", True)
    label(d, 150, 64, "ECHO = 5 V", GRN, 7, "middle")
    wire(d, [260, 75, 260, 55], GRN); resistor_v(d, 260, 25, 55, "2 kΩ  (or 2 × 1 kΩ)")
    wire(d, [260, 25, 260, 15], BLK); ground(d, 260, 15)
    label(d, 10, 28, "Divider: 5 V × 2k / (1k + 2k) ≈ 3.3 V.", INK, 7.5)
    label(d, 10, 17, "Never wire ECHO straight to the ESP32.", RED, 7.5, bold=True)
    return d


def diagram_fan():
    d = Drawing(480, 255)
    label(d, 5, 196, "+5 V bus", RED, 8, bold=True); label(d, 5, 156, "GND bus", BLK, 8, bold=True)
    box(d, 200, 60, 125, 190, "MOSFET module", sublabel="optocoupler type\n(AOD4184 / IRLR7843)")
    pin(d, 200, 190, "+ (blue)", "l", BLU); pin(d, 200, 150, "− (blue)", "l", BLU); pin(d, 200, 105, "LOAD (blue)", "l", BLU)
    pin(d, 325, 190, "PWM (green)", "r", GRN); pin(d, 325, 150, "GND (green)", "r", GRN)
    wire(d, [5, 190, 200, 190], RED); dot(d, 150, 190, RED); label(d, 150, 196, "Wago", RED, 7, "middle")
    wire(d, [5, 150, 200, 150], BLK)
    d.add(Circle(90, 55, 32, fillColor=colors.HexColor("#fff7e0"), strokeColor=INK, strokeWidth=0.9))
    label(d, 90, 58, "FAN", INK, 9, "middle", True); label(d, 90, 46, "(E27, board", MUTED, 6.5, "middle")
    label(d, 90, 38, "removed)", MUTED, 6.5, "middle")
    wire(d, [150, 190, 150, 70, 122, 70], RED); label(d, 130, 74, "fan red (+)", RED, 7)
    wire(d, [200, 105, 175, 105, 175, 40, 122, 40], BLK); label(d, 128, 30, "fan black (−) → LOAD", BLK, 7)
    box(d, 400, 130, 75, 90, "ESP32", fill=colors.HexColor("#e6f0f7"))
    pin(d, 400, 190, "GPIO", "l"); pin(d, 400, 150, "GND", "l")
    wire(d, [325, 190, 400, 190], YEL); label(d, 362, 194, "PWM", YEL, 7, "middle")
    wire(d, [325, 150, 400, 150], BLK)
    label(d, 215, 40, "No step-up: the fan runs straight on 5 V.", INK, 7.5, bold=True)
    label(d, 215, 28, "The module switches the fan's black wire on and off", MUTED, 7)
    label(d, 215, 18, "(PWM) to set its speed. Repeat for every fan F1–F9.", MUTED, 7)
    return d


def diagram_power():
    d = Drawing(480, 190)
    box(d, 5, 95, 60, 40, "Wall", sublabel="power strip\n(earth+switch)")
    box(d, 95, 80, 80, 70, "PSU S-75-5", sublabel="5 V 15 A")
    wire(d, [65, 115, 95, 115], BRN, 2.2); label(d, 80, 119, "220 V", BRN, 7, "middle")
    pin(d, 175, 130, "+V", "r"); pin(d, 175, 100, "−V", "r")
    for y, n in ((165, "FUSE A 10 A"), (125, "FUSE B 10 A")):
        d.add(Rect(215, y - 6, 50, 12, fillColor=colors.HexColor("#fff3d6"), strokeColor=INK, strokeWidth=0.7))
        label(d, 240, y - 3, n, INK, 6.5, "middle", True)
    wire(d, [175, 130, 195, 130, 195, 165, 215, 165], RED, 2); wire(d, [195, 130, 195, 125, 215, 125], RED, 2)
    dot(d, 195, 130, RED)
    wire(d, [265, 165, 300, 165], RED, 2); wire(d, [265, 125, 300, 125], RED, 2)
    box(d, 300, 150, 175, 32, "+5 V bus A", sublabel="modules + fans F1–F4")
    box(d, 300, 95, 175, 45, "+5 V bus B", sublabel="modules + fans F5–F9\nESP32 5V/VIN, both sensors' VCC")
    wire(d, [175, 100, 195, 100, 195, 40, 300, 40], BLK, 2)
    box(d, 300, 15, 175, 55, "GND bus (shared, no fuse)", sublabel="every module blue −, ESP32 GND,\nboth sensors' GND\n(module green GND → ESP32 GND)")
    label(d, 5, 55, "Never link bus A to bus B.", RED, 7.5, bold=True)
    label(d, 5, 44, "Only the GND side is shared.", INK, 7.5)
    return d


# ---------- page decoration ----------
def on_page(c, doc):
    c.saveState()
    c.setFont("Sans", 7.5); c.setFillColor(MUTED)
    c.drawString(20 * mm, 12 * mm, "Breeze Point · 2 sensors + 9 fans (5 V) · electronics & setup guide")
    c.drawRightString(190 * mm, 12 * mm, f"page {doc.page}")
    c.setStrokeColor(GRID); c.setLineWidth(0.5); c.line(20 * mm, 15 * mm, 190 * mm, 15 * mm)
    c.restoreState()


def numbered(items):
    return [Paragraph(t, bullet, bulletText=f"{k + 1}.") for k, t in enumerate(items)]


def checklist(items):
    return [Paragraph(t, bullet, bulletText="□") for t in items]


def build():
    doc = BaseDocTemplate(str(OUT), pagesize=A4, leftMargin=20 * mm, rightMargin=20 * mm,
                          topMargin=18 * mm, bottomMargin=22 * mm,
                          title="Breeze Point: 2 sensors + 9 fans (5 V) guide", author="etarr")
    frame = Frame(doc.leftMargin, doc.bottomMargin, doc.width, doc.height, id="f")
    doc.addPageTemplates([PageTemplate(id="p", frames=[frame], onPage=on_page)])
    s = []

    # ---- 1. Overview
    s += [P("Breeze Point: 2 sensors, 9 fans", title),
          P("Electronics, wiring, upload and debugging guide · 5 V version, no step-ups · 8 Tahun Ibu Arsitek, December 2026", sub),
          P("1. What it does", h1),
          P("Two HC-SR04 ultrasonic sensors are wired straight to one ESP32. Each sensor controls a group of fans: "
            "when someone stands in front of a sensor, its whole group speeds up as they come closer. "
            "All fans run straight from the 5 V power supply, each through its own MOSFET module."),
          diagram_overview(), Spacer(1, 6),
          table([["Sensor", "Controls", "Distance → speed (each group)"],
                 ["<b>Sensor 1</b>", "<b>F1–F4</b> (4 fans)", "50 cm or more: off"],
                 ["<b>Sensor 2</b>", "<b>F5–F9</b> (5 fans)", "48 → 10 cm: faster the closer you stand (from MIN_SPEED up)"],
                 ["", "", "10 cm or less: 100 %"]], [30 * mm, 40 * mm, 100 * mm]),
          Spacer(1, 6)]
    s += bullets(["When a group starts, it gets 0.3 s at full power (a \"kick\") so the motors don't stall, then speed changes ramp smoothly (about 1 s).",
                  "The fans only switch back on below 48 cm, so they don't flicker for someone standing at 50 cm.",
                  "The two sensors take turns (one every 60 ms), so they can't hear each other's echoes.",
                  "<b>5 V only:</b> the fans are weaker than on 9.5 V. Set MIN_SPEED to the slowest speed that still spins your fans (section 7).",
                  "<b>Not used:</b> step-ups (XL6009), NodeMCU boards, link cable, level shifters, breadboard behind the panel."])

    # ---- 2. Safety
    s += [PageBreak(), P("2. Read first: rules that prevent shorts and burned parts", h1),
          P("Most damage happens in the 2 seconds after power-on. These apply to every test and the final build.")]
    s += [P("Power", h2)] + bullets([
        "<b>Wire with everything unplugged.</b> No USB, no wall plug while you connect or move any wire.",
        "<b>Measure the 5 V supply before use:</b> 4.9–5.2 V on DC volts (black probe in COM, red in V).",
        "<b>Short check before first power-on:</b> continuity (beep) between +5 V and GND must NOT beep.",
        "<b>Power on and watch for 10 seconds.</b> Smell, smoke, heat or a dimming LED: unplug immediately.",
        "<b>One change at a time:</b> add one sensor or one fan, test, then the next.",
        "<b>No bare metal:</b> ferrules or tinned ends in screw terminals; heat-shrink on every joint.",
        "<b>Never work on the 220 V side with the plug in.</b> Close the PSU's cover; have the mains wiring checked."])
    s += [P("ESP32 and sensors", h2)] + bullets([
        "<b>ESP32 pins are 3.3 V only.</b> Never connect +5 V to a GPIO or to the 3V3 pin.",
        "<b>Never connect a fan to an ESP32 pin.</b> Fans only connect to a MOSFET module's blue <b>+</b> and <b>LOAD</b>.",
        "<b>HC-SR04 ECHO always goes through the 1 kΩ / 2 kΩ divider.</b> TRIG, VCC and GND connect directly.",
        "<b>Module grounds:</b> ESP32 GND → each module's green GND. Blue − → the 5 V supply's GND.",
        "<b>Don't use USB and the 5V/VIN wire at the same time:</b> disconnect the red wire to 5V/VIN before plugging in the laptop (keep GND).",
        "<b>Polarity:</b> measure with the red probe on + and the black probe on −. A <b>negative</b> reading means something is reversed (section 8)."])
    s += [Spacer(1, 6), P("Wire colours used in this guide", h2),
          table([["Colour", "Meaning", "Colour", "Meaning"],
                 ["<font color='#d62728'><b>red</b></font>", "+5 V", "<font color='#1f62c9'><b>blue</b></font>", "TRIG"],
                 ["<b>black</b>", "GND (0 V)", "<font color='#1e9e3e'><b>green</b></font>", "ECHO"],
                 ["<font color='#8c564b'><b>brown</b></font>", "220 V mains", "<font color='#d4a000'><b>yellow</b></font>", "PWM (fan speed)"]],
                [22 * mm, 63 * mm, 22 * mm, 63 * mm])]

    # ---- 3. Sensors
    s += [PageBreak(), P("3. Wiring: sensors", h1),
          P("Both sensors connect to the ESP32 the same way; only the GPIO numbers differ. Put the two dividers "
            "inside the electronics box, at the ESP32 end of the sensor cable. Solder them and cover them with heat-shrink."),
          diagram_sensor(), Spacer(1, 4),
          table([["HC-SR04 pin", "Sensor 1", "Sensor 2", "Notes"],
                 ["VCC", "+5 V", "+5 V", "From bus B (or the ESP32 5V/VIN pin)"],
                 ["GND", "GND", "GND", "GND bus"],
                 ["TRIG", "<b>GPIO13</b>", "<b>GPIO33</b>", "Direct, no resistor"],
                 ["ECHO", "<b>1 kΩ → GPIO34</b>, 2 kΩ to GND", "<b>1 kΩ → GPIO35</b>, 2 kΩ to GND", "Never direct. GPIO34/35 are input-only: fine for ECHO"]],
                [24 * mm, 42 * mm, 42 * mm, 62 * mm]),
          P("One UTP cable for both sensors", h2),
          P("Solid-core Cat5e, box → sensors (1–3 m). Solder each wire to half of a 4-pin female jumper at the sensor end; heat-shrink each joint."),
          table([["UTP wire", "Sensor 1", "UTP wire", "Sensor 2"],
                 ["orange", "VCC (5 V)", "blue", "VCC (5 V)"],
                 ["white-orange", "GND", "white-blue", "GND"],
                 ["green", "TRIG", "brown", "TRIG"],
                 ["white-green", "ECHO", "white-brown", "ECHO"]], [35 * mm, 50 * mm, 35 * mm, 50 * mm]),
          Spacer(1, 6),
          callout("Mount each sensor behind its peephole, pointing straight out at body height. The two sensors take "
                  "turns, so they may sit close together without disturbing each other.", label="Tip:")]

    # ---- 4. Fans
    s += [PageBreak(), P("4. Wiring: fans", h1),
          P("Every fan has its own MOSFET module and runs straight on 5 V. The ESP32 only sends the PWM signal."),
          diagram_fan(), Spacer(1, 4),
          table([["Fan", "ESP32 pin → module green PWM", "Follows", "Power bus"],
                 ["F1", "GPIO16", "Sensor 1", "A"], ["F2", "GPIO17", "Sensor 1", "A"],
                 ["F3", "GPIO18", "Sensor 1", "A"], ["F4", "GPIO19", "Sensor 1", "A"],
                 ["F5", "GPIO21", "Sensor 2", "B"], ["F6", "GPIO22", "Sensor 2", "B"],
                 ["F7", "GPIO23", "Sensor 2", "B"], ["F8", "<b>GPIO25</b>", "Sensor 2", "B"],
                 ["F9", "<b>GPIO26</b>", "Sensor 2", "B"]], [20 * mm, 60 * mm, 45 * mm, 45 * mm]),
          Spacer(1, 6)]
    s += bullets(["<b>Per fan:</b> +5 V bus → module blue <b>+</b>, GND bus → blue <b>−</b>, fan red → blue <b>+</b>, fan black → <b>LOAD</b>.",
                  "ESP32 <b>GND</b> → every module's green <b>GND</b> (one 5-port Wago pair works well).",
                  "Label every wire at both ends (F1…F9). Fan connectors (JST) let you swap a fan without unscrewing terminals."])
    s += [Spacer(1, 4), warn("Fan red always goes to the module's blue <b>+</b>, fan black to <b>LOAD</b>. "
                             "+5 V to blue <b>+</b>, GND to blue <b>−</b>. Reversed + / − at the module lets current flow "
                             "straight through it and can burn the module.")]

    # ---- 5. Power
    s += [PageBreak(), P("5. Wiring: power", h1),
          P("One S-75-5 (5 V 15 A) with two 10 A fused branches. On 5 V each fan draws roughly 0.5 A (measure one: "
            "multimeter in series, 10 A range, fan at 100 %), so 9 fans stay far under 15 A."),
          diagram_power(), Spacer(1, 4),
          table([["Branch", "Feeds"],
                 ["Fuse A → bus A", "Modules + fans F1–F4"],
                 ["Fuse B → bus B", "Modules + fans F5–F9, ESP32 5V/VIN, both sensors' VCC"],
                 ["GND bus (no fuse)", "Every module blue −, ESP32 GND, both sensors' GND"]], [45 * mm, 125 * mm]),
          Spacer(1, 6)]
    s += bullets(["<b>Order of power-on:</b> PSU alone → measure 5.0 V → then fans, one at a time.",
                  "Fuses as close to the PSU as possible. Mount the PSU screwed down with air gaps, terminals out of visitors' reach.",
                  "Power cables (red/black) and signal cables (UTP, yellow) in separate bundles; cross at right angles."])
    s += [P("Parts for this plan", h2),
          table([["Item", "Qty", "Notes"],
                 ["ESP32 DevKit V1 + terminal adapter", "1 (+1 spare)", "Runs everything"],
                 ["HC-SR04", "2 (+1 spare)", ""],
                 ["Resistors 1 kΩ and 2 kΩ", "2 each (+ spares)", "One divider per sensor. 2 × 1 kΩ = 2 kΩ"],
                 ["MOSFET module, optocoupler type", "9 (+1 spare)", "AOD4184 or IRLR7843 version"],
                 ["E27 fans, converted", "9 (+2 spare)", "Same model so speeds match"],
                 ["S-75-5 PSU, 2 fuse holders, 10 A fuses", "1 / 2 / spares", "As in the wiring guide"],
                 ["UTP Cat5e solid core", "≈ 3 m", "One cable for both sensors"],
                 ["Wago 221-415 / 221-413", "as needed", "+5 V buses, GND bus, signal GND, fan junctions"]],
                [70 * mm, 35 * mm, 65 * mm]),
          P("<b>Not needed:</b> step-ups (XL6009), NodeMCU boards, level shifters, breadboard, link cable.", small)]

    # ---- 6. Upload
    s += [PageBreak(), P("6. Upload the code", h1),
          P("The code is <b>one file</b>: <b>Breeze/Artifact/final/esp32_main/esp32_main.ino</b>. Keep it in a folder named "
            "exactly <b>esp32_main</b>. It's split into clearly marked parts: SETTINGS, PINS, SENSOR, FANS, DEBUG PRINT, COMMANDS, SETUP &amp; LOOP. "
            "You normally only change the SETTINGS part at the top."),
          P("Steps", h2)]
    s += numbered(["Arduino IDE → File → Preferences → Additional boards manager URLs: "
                   "<font name='Mono' size='8'>https://espressif.github.io/arduino-esp32/package_esp32_index.json</font>",
                   "Tools → Board → Boards Manager → install <b>esp32 by Espressif</b> (2.x or 3.x). No other libraries needed.",
                   "Open <b>esp32_main.ino</b>. Check <b>MIN_SPEED</b> in SETTINGS (section 7 shows how to find it).",
                   "<b>Disconnect the red wire to 5V/VIN</b> (keep GND). Then plug in USB.",
                   "Tools → Board: <b>ESP32 Dev Module</b>. Tools → Port: the ESP32's COM port.",
                   "Press <b>Upload</b>.",
                   "Open the Serial Monitor: <b>115200</b> baud, line ending <b>New Line</b>.",
                   "Unplug USB, reconnect the red 5V/VIN wire for normal running."])
    s += [P("Upload problems", h2),
          table([["Message", "Fix"],
                 ["<b>A device attached to the system is not functioning</b> / <b>Could not open port</b>",
                  "Close the Serial Monitor and other serial programs. Replug USB and re-select the port. If it persists, "
                  "it's the USB driver: Device Manager → Ports → USB-SERIAL CH340 → Properties → Driver → <b>Roll Back</b>, "
                  "or install an older CH340 driver (3.4 or 3.5). Windows Update may reinstall the new one later."],
                 ["<b>Port not listed</b>", "Charge-only cable: use a data cable. Plug straight into the laptop, not a hub."],
                 ["<b>Connecting........___</b> then fails", "Hold the <b>BOOT</b> button on the ESP32 when \"Connecting\" appears, release when the upload starts."]],
                [55 * mm, 115 * mm])]

    # ---- 7. Debug
    s += [PageBreak(), P("7. Debugging", h1),
          P("Fan test at power-on", h2),
          P("At every power-on the ESP32 spins <b>F1 to F9 one at a time at 100 % for 2 s each</b>, and names the fan that "
            "should be spinning. If one stays still on its turn:")]
    s += bullets(["<b>Module LED off:</b> the signal isn't arriving. Check the yellow PWM wire and the green GND to the ESP32.",
                  "<b>Module LED on, fan still:</b> power side. Check 5 V on blue + / −, fan red → +, fan black → LOAD."])
    s += [P("The ESP32 can't sense the modules electrically (it only sends the PWM signal), so you check by eye. "
            "Set FAN_TEST_AT_START = false to skip the test.", small),
          P("Report every second", h2),
          codeblock("--- 24 s ---\n"
                    "Sensor 1:  30.0 cm  -> F1-F4:  76%   | OK\n"
                    "Sensor 2:    --     -> F5-F9:   0%   | OK, nothing in front\n"
                    "Fans:  F1 76%  F2 76%  F3 76%  F4 76%  |  F5 0%  F6 0%  F7 0%  F8 0%  F9 0%"),
          Spacer(1, 4),
          table([["Sensor message", "Meaning", "What to check"],
                 ["<b>30.0 cm ... OK</b>", "Working", "Hold a book at 20 / 50 / 100 cm and compare with a tape measure"],
                 ["<b>OK, nothing in front</b>", "Working, nothing within ≈ 4 m", "Put your hand in front: a distance should appear"],
                 ["<b>NOT CONNECTED: no reply</b>", "Sensor never answers", "Sensor 5 V and GND, TRIG wire, ECHO wire, the divider's resistors"],
                 ["<b>NOT WORKING: ECHO always HIGH</b>", "ECHO input stuck high", "ECHO wire and divider. If all is plugged in: unplug the sensor's 5 V for a moment (it can freeze)"]],
                [45 * mm, 45 * mm, 80 * mm]),
          P("Commands", h2),
          P("Type in the Serial Monitor's message box and press Enter."),
          table([["Command", "What it does"],
                 ["<font name='Mono'>test</font>", "Spin every fan in turn again (2 s each)"],
                 ["<font name='Mono'>f3 60</font>", "Hold fan 3 at 60 % (f3 0 = off), ignoring its sensor"],
                 ["<font name='Mono'>auto</font>", "All fans follow their sensors again"]], [30 * mm, 140 * mm]),
          P("Finding MIN_SPEED", h2)]
    s += numbered(["Type <font name='Mono'>f1 30</font>. Does fan 1 spin by itself (give it a few seconds)?",
                   "If not, try <font name='Mono'>f1 40</font>, <font name='Mono'>f1 50</font>, <font name='Mono'>f1 60</font> … until it does.",
                   "Add about 10 to that number and put it in <b>MIN_SPEED</b> (default 50). Upload again.",
                   "Type <font name='Mono'>auto</font>."])

    # ---- 8. Checks
    s += [PageBreak(), P("8. Measuring and first power-on", h1),
          P("Voltage check for one fan", h2),
          P("Black probe in COM, red probe in V. Use <font name='Mono'>f5 100</font> / <font name='Mono'>f5 0</font> to hold a fan fully on or off while measuring (at other speeds the meter shows an average)."),
          table([["Red probe", "Black probe", "Should read", "If it reads −5 V"],
                 ["Module blue +", "Module blue −", "+5 V", "<b>Danger:</b> + and − swapped at the module. Unplug now, swap them, touch-check the module"],
                 ["Fan red", "Fan black", "f5 100: ≈ +5 V · f5 0: ≈ 0 V", "Fan wires swapped: red → blue +, black → LOAD (otherwise it blows backwards)"]],
                [30 * mm, 30 * mm, 40 * mm, 70 * mm]),
          P("Before every power-on", h2)]
    s += checklist(["PSU measured alone: 5.0–5.1 V.",
                    "Both 10 A fuses in place. Mains cover closed, earth connected.",
                    "Continuity +5 V ↔ GND does NOT beep. No loose strands at screw terminals.",
                    "On every module: +5 V → blue +, GND → blue −, fan red → blue +, fan black → LOAD.",
                    "Only 3.3 V or signal wires touch ESP32 GPIO pins. Both ECHO wires go through their divider.",
                    "ESP32 GND → every module's green GND."])
    s += [P("First power-on", h2)]
    s += checklist(["Plug in, watch 10 s: no smell, smoke, heat.",
                    "Fan test: each fan spins when it's named, and only that one.",
                    "Both sensors say <b>OK</b> in the report.",
                    "Hand in front of sensor 1: <b>F1–F4</b> speed up together, F5–F9 stay off. Same for sensor 2 → <b>F5–F9</b>.",
                    "Walk away past 50 cm: the group slows down and stops.",
                    "Wiggle-test the sensor cable and divider joints: the sensors keep saying OK.",
                    "Run 30 minutes, then touch-check the modules and fan motors: only slightly warm."])
    s += [Spacer(1, 6), callout("If something smells or smokes: unplug the wall plug first, then USB. "
                                "Don't touch parts for a few minutes. Replace any part that got hot or discoloured.", WARNFILL, RED),
          Spacer(1, 4), callout("During the exhibition: power off before swapping a fan. Re-check polarity before powering on.")]

    # ---- 9. Settings
    s += [PageBreak(), P("9. Settings (top of esp32_main.ino)", h1),
          P("Change values in the SETTINGS and PINS parts at the top of the file, then upload again."),
          table([["Setting", "Default", "Meaning"],
                 ["OFF_CM", "50", "This far or farther: fans off"],
                 ["FULL_CM", "10", "This close or closer: full speed"],
                 ["MIN_SPEED", "50", "Slowest speed (%) at which your fans still spin on 5 V"],
                 ["KICK_MS", "300", "Full power for this long when a group starts"],
                 ["RAMP_STEP", "2", "% change per 20 ms (2 → about 1 s from 0 to 100 %)"],
                 ["FAN_TEST_AT_START", "true", "Spin every fan in turn at power-on"],
                 ["TRIG / ECHO", "13, 33 / 34, 35", "Sensor pins"],
                 ["FAN_PIN", "16 … 26", "F1–F9 pins"],
                 ["FAN_GROUP", "0,0,0,0,1,1,1,1,1", "Which sensor each fan follows (0 = sensor 1, 1 = sensor 2). Change to regroup fans"],
                 ["PWM_FREQ", "500", "Keep 500–1000 Hz (the modules' optocouplers are slow)"]],
                [45 * mm, 38 * mm, 87 * mm]),
          Spacer(1, 8),
          callout("If you get step-ups (XL6009) later, the fans get stronger: each step-up goes between the +5 V bus and its "
                  "module's blue + / −, set to 9.5 V before connecting. The code doesn't change; just lower MIN_SPEED again.",
                  label="Later:")]

    doc.build(s)
    print("wrote", OUT)


if __name__ == "__main__":
    build()
