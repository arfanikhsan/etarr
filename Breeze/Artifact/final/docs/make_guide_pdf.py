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
    d = Drawing(480, 175)
    box(d, 5, 110, 105, 50, "HC-SR04 #1", sublabel="Sensor 1")
    box(d, 5, 20, 105, 50, "HC-SR04 #2", sublabel="Sensor 2")
    box(d, 175, 45, 110, 90, "ESP32", fill=colors.HexColor("#e6f0f7"), sublabel="reads both sensors\nsets 9 fan speeds\n(PWM, 500 Hz)")
    box(d, 345, 100, 130, 65, "Group 1: F1–F4", sublabel="4 fans + 4 modules\nstep-ups XL1, XL2,\nXL3 (shared: F3+F4)")
    box(d, 345, 10, 130, 65, "Group 2: F5–F9", sublabel="5 fans + 5 modules\nstep-ups XL4, XL5, XL6,\nXL7 (shared: F8+F9)")
    arrow(d, 110, 135, 175, 110, GRN); label(d, 118, 140, "TRIG / ECHO", GRN)
    arrow(d, 110, 45, 175, 70, GRN); label(d, 118, 32, "TRIG / ECHO", GRN)
    arrow(d, 285, 110, 345, 132, YEL); label(d, 290, 126, "4 × PWM", YEL)
    arrow(d, 285, 70, 345, 42, YEL); label(d, 290, 47, "5 × PWM", YEL)
    return d


def diagram_sensor():
    d = Drawing(480, 215)
    box(d, 10, 45, 110, 150, "HC-SR04", sublabel="sensor 1 (sensor 2 the same)")
    pins = [(165, "VCC"), (135, "GND"), (105, "TRIG"), (75, "ECHO")]
    for y, n in pins: pin(d, 120, y, n, "r")
    box(d, 360, 45, 115, 150, "ESP32", fill=colors.HexColor("#e6f0f7"))
    esp = [(165, "5V / VIN"), (135, "GND"), (105, "GPIO13 (2: GPIO33)"), (75, "GPIO34 (2: GPIO35)")]
    for y, n in esp: pin(d, 360, y, n, "l")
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
    box(d, 60, 130, 90, 115, "XL6009", sublabel="step-up\nset to 9.5 V\nBEFORE connecting")
    pin(d, 60, 190, "IN+", "l"); pin(d, 60, 150, "IN−", "l"); pin(d, 150, 190, "OUT+", "r"); pin(d, 150, 150, "OUT−", "r")
    wire(d, [5, 190, 60, 190], RED); wire(d, [5, 150, 60, 150], BLK)
    box(d, 235, 60, 125, 185, "MOSFET module", sublabel="optocoupler type\n(AOD4184 / IRLR7843)")
    pin(d, 235, 190, "+ (blue)", "l", BLU); pin(d, 235, 150, "− (blue)", "l", BLU); pin(d, 235, 105, "LOAD (blue)", "l", BLU)
    pin(d, 360, 190, "PWM (green)", "r", GRN); pin(d, 360, 150, "GND (green)", "r", GRN)
    wire(d, [150, 190, 235, 190], MAG); dot(d, 195, 190, MAG); label(d, 195, 196, "3-port Wago", MAG, 7, "middle")
    label(d, 160, 180, "9.5 V", MAG, 7.5, bold=True)
    wire(d, [150, 150, 235, 150], BLK)
    # fan
    d.add(Circle(110, 55, 32, fillColor=colors.HexColor("#fff7e0"), strokeColor=INK, strokeWidth=0.9))
    label(d, 110, 58, "FAN", INK, 9, "middle", True); label(d, 110, 46, "(E27, board", MUTED, 6.5, "middle")
    label(d, 110, 38, "removed)", MUTED, 6.5, "middle")
    wire(d, [195, 190, 195, 70, 142, 70], MAG); label(d, 150, 74, "fan red (+)", MAG, 7)
    wire(d, [235, 105, 210, 105, 210, 40, 142, 40], BLK); label(d, 150, 30, "fan black (−) → LOAD", BLK, 7)
    box(d, 410, 130, 65, 90, "ESP32", fill=colors.HexColor("#e6f0f7"))
    pin(d, 410, 190, "GPIO", "l"); pin(d, 410, 150, "GND", "l")
    wire(d, [360, 190, 410, 190], YEL); label(d, 385, 194, "PWM", YEL, 7, "middle")
    wire(d, [360, 150, 410, 150], BLK)
    label(d, 250, 40, "The module's optocoupler keeps the ESP32 side", MUTED, 7)
    label(d, 250, 30, "and the fan power side separate.", MUTED, 7)
    label(d, 250, 15, "Repeat for F1, F2, F5, F6, F7 (shared: page 5).", INK, 7.5, bold=True)
    return d


def diagram_shared():
    d = Drawing(480, 230)
    # XL3
    box(d, 58, 70, 74, 105, "XL3", sublabel="shared\nstep-up\n9.5 V")
    pin(d, 58, 115, "", "l"); pin(d, 58, 85, "", "l"); label(d, 63, 112, "IN+", INK, 7.5); label(d, 63, 82, "IN−", INK, 7.5)
    pin(d, 132, 115, "OUT+", "r"); pin(d, 132, 85, "OUT−", "r")
    wire(d, [5, 115, 58, 115], RED); label(d, 5, 120, "+5 V bus", RED, 7, bold=True)
    wire(d, [5, 85, 58, 85], BLK); label(d, 5, 90, "GND bus", BLK, 7, bold=True)
    # rails
    wire(d, [132, 115, 145, 115, 145, 210, 462, 210], MAG, 2)
    label(d, 150, 215, "XL3 OUT+ = 9.5 V  →  both modules' blue +  and  both fan reds", MAG, 7.5, bold=True)
    wire(d, [132, 85, 139, 85, 139, 15, 372, 15], BLK, 2)
    label(d, 150, 3, "XL3 OUT−  →  both modules' blue −", BLK, 7.5, bold=True)
    for (mx, fx, fr, name, gpio) in ((160, 300, 22, "Module F3", "GPIO18"), (330, 458, 19, "Module F4", "GPIO19")):
        box(d, mx, 65, 100, 100, name, sublabel=f"green PWM ← {gpio}\ngreen GND ← ESP32")
        # + top, − and LOAD bottom
        px, nx, lx = mx + 20, mx + 40, mx + 80
        d.add(Circle(px, 165, 2, fillColor=colors.white, strokeColor=INK)); label(d, px - 5, 170, "+", BLU, 9, "end", True)
        d.add(Circle(nx, 65, 2, fillColor=colors.white, strokeColor=INK)); label(d, nx, 70, "−", BLU, 8, "middle", True)
        d.add(Circle(lx, 65, 2, fillColor=colors.white, strokeColor=INK)); label(d, lx, 70, "LOAD", BLU, 7, "middle", True)
        wire(d, [px, 167, px, 210], MAG); dot(d, px, 210, MAG)
        wire(d, [nx, 63, nx, 15], BLK); dot(d, nx, 15, BLK)
        d.add(Circle(fx, 110, fr, fillColor=colors.HexColor("#fff7e0"), strokeColor=INK, strokeWidth=0.9))
        label(d, fx, 107, "F" + name[-1], INK, 9, "middle", True)
        wire(d, [fx, 210, fx, 110 + fr], MAG); dot(d, fx, 210, MAG)
        wire(d, [lx, 63, lx, 40, fx, 40, fx, 110 - fr], BLK)
    label(d, 262, 180, "fan red", MAG, 6.5); label(d, 262, 32, "fan black → LOAD", BLK, 6.5)
    return d


def diagram_power():
    d = Drawing(480, 190)
    box(d, 5, 95, 60, 40, "Wall", sublabel="power strip\n(earth+switch)")
    box(d, 95, 80, 80, 70, "PSU S-75-5", sublabel="5 V 15 A")
    wire(d, [65, 115, 95, 115], BRN, 2.2); label(d, 80, 119, "220 V", BRN, 7, "middle")
    pin(d, 175, 130, "+V", "r"); pin(d, 175, 100, "−V", "r")
    # fuses
    for y, n in ((165, "FUSE A 10 A"), (125, "FUSE B 10 A")):
        d.add(Rect(215, y - 6, 50, 12, fillColor=colors.HexColor("#fff3d6"), strokeColor=INK, strokeWidth=0.7))
        label(d, 240, y - 3, n, INK, 6.5, "middle", True)
    wire(d, [175, 130, 195, 130, 195, 165, 215, 165], RED, 2); wire(d, [195, 130, 195, 125, 215, 125], RED, 2)
    dot(d, 195, 130, RED)
    wire(d, [265, 165, 300, 165], RED, 2); wire(d, [265, 125, 300, 125], RED, 2)
    box(d, 300, 150, 175, 32, "+5 V bus A", sublabel="XL1–XL3 + modules F1–F4  (≈ 4.8 A)")
    box(d, 300, 95, 175, 45, "+5 V bus B", sublabel="XL4–XL7 + modules F5–F9  (≈ 6 A)\nESP32 5V/VIN, both sensors' VCC")
    wire(d, [175, 100, 195, 100, 195, 40, 300, 40], BLK, 2)
    box(d, 300, 15, 175, 55, "GND bus (shared, no fuse)", sublabel="every XL6009 IN−, ESP32 GND,\nboth sensors' GND\n(module green GND → ESP32 GND)")
    label(d, 5, 55, "Never link bus A to bus B.", RED, 7.5, bold=True)
    label(d, 5, 44, "Only the GND side is shared.", INK, 7.5)
    label(d, 5, 25, "Total ≈ 11 A of the PSU's 15 A.", INK, 7.5)
    return d


# ---------- page decoration ----------
def on_page(c, doc):
    c.saveState()
    c.setFont("Sans", 7.5); c.setFillColor(MUTED)
    c.drawString(20 * mm, 12 * mm, "Breeze Point · 2 sensors + 9 fans · electronics & setup guide")
    c.drawRightString(190 * mm, 12 * mm, f"page {doc.page}")
    c.setStrokeColor(GRID); c.setLineWidth(0.5); c.line(20 * mm, 15 * mm, 190 * mm, 15 * mm)
    c.restoreState()


def build():
    doc = BaseDocTemplate(str(OUT), pagesize=A4, leftMargin=20 * mm, rightMargin=20 * mm,
                          topMargin=18 * mm, bottomMargin=22 * mm,
                          title="Breeze Point: 2 sensors + 9 fans guide", author="etarr")
    frame = Frame(doc.leftMargin, doc.bottomMargin, doc.width, doc.height, id="f")
    doc.addPageTemplates([PageTemplate(id="p", frames=[frame], onPage=on_page)])
    W = doc.width
    s = []

    # ---- 1. Overview
    s += [P("Breeze Point: 2 sensors, 9 fans", title),
          P("Electronics, wiring, upload and debugging guide · 8 Tahun Ibu Arsitek, December 2026", sub),
          P("1. What it does", h1),
          P("Two HC-SR04 ultrasonic sensors are wired straight to one ESP32. Each sensor controls a group of fans: "
            "when someone stands in front of a sensor, its whole group speeds up as they come closer."),
          diagram_overview(), Spacer(1, 6),
          table([["Sensor", "Controls", "Distance → speed (each group)"],
                 ["<b>Sensor 1</b>", "<b>F1–F4</b> (4 fans)", "50 cm or more: off"],
                 ["<b>Sensor 2</b>", "<b>F5–F9</b> (5 fans)", "48 → 10 cm: faster the closer you stand"],
                 ["", "", "10 cm or less: 100 %"]], [30 * mm, 40 * mm, 100 * mm]),
          Spacer(1, 6)]
    s += bullets(["<b>7 step-ups for 9 fans:</b> F3 + F4 share XL3, and F8 + F9 share XL7. Every fan still has its own MOSFET module.",
                  "The fans of a group start <b>150 ms apart</b>, not all at once: gentler on the power supply and fuses. "
                  "Fans that share a step-up start further apart, so their start-up kicks never overlap.",
                  "Each fan starts with a 0.3 s kick, then speed changes ramp smoothly (about 1 s).",
                  "The fans only switch back on below 48 cm, so they don't flicker for someone standing at 50 cm.",
                  "The two sensors fire one after the other (60 ms apart), so they can't hear each other's echoes.",
                  "<b>Not used any more:</b> NodeMCU boards, link cable, level shifters, breadboard behind the panel."])

    # ---- 2. Safety
    s += [PageBreak(), P("2. Read first: rules that prevent shorts and burned parts", h1),
          P("Most damage happens in the 2 seconds after power-on. These apply to every test and the final build.")]
    s += [P("Power", h2)] + bullets([
        "<b>Wire with everything unplugged.</b> No USB, no charger, no wall plug while you connect or move any wire.",
        "<b>Measure every 5 V source before use:</b> 4.9–5.2 V on DC volts (black probe in COM, red in V).",
        "<b>Set every XL6009 to 9.5 V before a fan touches it:</b> power it with nothing on its output, measure OUT+ to OUT−, turn the trimmer. New modules are often set far higher. The fan motors take about 10 V max.",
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
        "<b>Polarity:</b> measure with the red probe on + and the black probe on −. A <b>negative</b> reading means something is reversed (see section 7)."])
    s += [Spacer(1, 6), P("Wire colours used in this guide", h2),
          table([["Colour", "Meaning", "Colour", "Meaning"],
                 ["<font color='#d62728'><b>red</b></font>", "+5 V", "<font color='#1f62c9'><b>blue</b></font>", "TRIG"],
                 ["<font color='#c2189b'><b>magenta</b></font>", "+9.5 V after a step-up (real wire is red: label it \"9.5 V\")", "<font color='#1e9e3e'><b>green</b></font>", "ECHO"],
                 ["<b>black</b>", "GND (0 V)", "<font color='#d4a000'><b>yellow</b></font>", "PWM (fan speed)"],
                 ["<font color='#8c564b'><b>brown</b></font>", "220 V mains", "", ""]],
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
          callout("Mount each sensor behind its peephole, pointing straight out at body height. The two sensors fire "
                  "one after the other, so they may sit close together without disturbing each other.", label="Tip:")]

    # ---- 4. Fans
    s += [PageBreak(), P("4. Wiring: fans", h1),
          P("Every fan has its own MOSFET module. Seven fans have their own XL6009 step-up (9.5 V); F3 + F4 and F8 + F9 share one "
            "(next page). The ESP32 only sends the PWM signal. This is the row for a fan with its own step-up:"),
          diagram_fan(), Spacer(1, 4),
          table([["Fan", "ESP32 pin → module green PWM", "Step-up", "Follows", "Power bus"],
                 ["F1", "GPIO16", "XL1", "Sensor 1", "A"], ["F2", "GPIO17", "XL2", "Sensor 1", "A"],
                 ["F3", "GPIO18", "<b>XL3 (shared)</b>", "Sensor 1", "A"], ["F4", "GPIO19", "<b>XL3 (shared)</b>", "Sensor 1", "A"],
                 ["F5", "GPIO21", "XL4", "Sensor 2", "B"], ["F6", "GPIO22", "XL5", "Sensor 2", "B"],
                 ["F7", "GPIO23", "XL6", "Sensor 2", "B"], ["F8", "<b>GPIO25</b>", "<b>XL7 (shared)</b>", "Sensor 2", "B"],
                 ["F9", "<b>GPIO26</b>", "<b>XL7 (shared)</b>", "Sensor 2", "B"]], [16 * mm, 50 * mm, 38 * mm, 36 * mm, 30 * mm]),
          Spacer(1, 6)]
    s += bullets(["ESP32 <b>GND</b> → every module's green <b>GND</b> (one 5-port Wago pair works well).",
                  "Label every wire at both ends (F1…F9). When a fan moves, its PWM wire stays with it.",
                  "Fan connectors (JST) let you swap a fan without unscrewing terminals."])
    s += [Spacer(1, 4), warn("Fan red always goes to the module's blue <b>+</b>, fan black to <b>LOAD</b>. "
                             "XL6009 OUT+ to blue <b>+</b>, OUT− to blue <b>−</b>. Reversed + / − at the module "
                             "lets current flow straight through it and can burn the module and the step-up.")]

    # ---- 4b. Shared step-ups
    s += [PageBreak(), P("4b. Shared step-ups: XL3 and XL7", h1),
          P("<b>XL3 feeds F3 + F4, XL7 feeds F8 + F9.</b> With 7 step-ups for 9 fans, two step-ups each feed two fans. Two fans need about 1.2 A at 9.5 V, which is about "
            "<b>2.5 A from the 5 V side</b>: under the XL6009's 4 A limit. One step-up for a whole group (4–5 fans, 5–6 A) would be too much."),
          diagram_shared(), Spacer(1, 4),
          P("Wiring", h2)]
    s += bullets(["XL3 OUT+ → 3-port Wago → module F3 blue <b>+</b> and module F4 blue <b>+</b>. A second Wago from the same OUT+ "
                  "feeds the two fan reds (or join all four wires on one 5-port Wago).",
                  "XL3 OUT− → 3-port Wago → module F3 blue <b>−</b> and module F4 blue <b>−</b>.",
                  "Fan 3 black → module F3 <b>LOAD</b>. Fan 4 black → module F4 <b>LOAD</b>. Each fan keeps its own module, "
                  "so the fan test still checks every fan on its own.",
                  "Use 20 AWG from OUT+ and OUT−: these wires carry both fans' current.",
                  "XL7 with F8 and F9: exactly the same."])
    s += [P("Check each shared step-up once", h2)]
    s += [Paragraph(t, bullet, bulletText=f"{k + 1}.") for k, t in enumerate([
        "Set it to 9.5 V with <b>nothing connected</b>, as for every step-up.",
        "Connect both modules and fans. In the Serial Monitor type <font name='Mono'>load 3</font> (or <font name='Mono'>load 7</font>): both fans on that step-up run at 100 %.",
        "Measure OUT+ to OUT−: it should stay at <b>9 V or more</b>. Much lower means the step-up is struggling.",
        "After 10 minutes, touch-check the XL6009: warm is fine. <b>Too hot to keep a finger on:</b> add a small heatsink on its chip or airflow in the box.",
        "Type <font name='Mono'>auto</font> when done."])]
    s += [Spacer(1, 6), callout("Two more XL6009s (one per fan) is still the safest option. If you get them, wire F4 and F9 "
                                "like every other fan and set FAN_STEPUP in config.h to 1,2,3,4,5,6,7,8,9. Nothing else changes.",
                                label="Later:")]

    # ---- 5. Power
    s += [PageBreak(), P("5. Wiring: power", h1),
          P("One S-75-5 (5 V 15 A) with two 10 A fused branches."), diagram_power(), Spacer(1, 4),
          table([["Branch", "Feeds", "Current"],
                 ["Fuse A → bus A", "Step-ups XL1–XL3 + modules F1–F4", "≈ 4.8 A"],
                 ["Fuse B → bus B", "Step-ups XL4–XL7 + modules F5–F9, ESP32 5V/VIN, both sensors' VCC", "≈ 6.2 A"],
                 ["GND bus (no fuse)", "Every XL6009 IN−, ESP32 GND, both sensors' GND", "–"],
                 ["Total", "", "≈ 11 A of 15 A"]], [40 * mm, 100 * mm, 30 * mm]),
          Spacer(1, 6)]
    s += bullets(["<b>Order of power-on:</b> PSU alone → measure 5.0 V → each XL6009 alone → 9.5 V → then fans, one at a time.",
                  "Fuses as close to the PSU as possible. Mount the PSU screwed down with air gaps, terminals out of visitors' reach.",
                  "Power cables (red/black) and signal cables (UTP, yellow) in separate bundles; cross at right angles."])
    s += [P("Parts for this plan", h2),
          table([["Item", "Qty", "Notes"],
                 ["ESP32 DevKit V1 + terminal adapter", "1 (+1 spare)", "Runs everything"],
                 ["HC-SR04", "2 (+1 spare)", ""],
                 ["Resistors 1 kΩ and 2 kΩ", "2 each (+ spares)", "One divider per sensor. 2 × 1 kΩ = 2 kΩ"],
                 ["XL6009 step-up", "7 (have 7)", "XL3 and XL7 each feed 2 fans. Spares recommended. Not MT3608 (too weak)"],
                 ["MOSFET module, optocoupler type", "9 (+1 spare)", "Ask for AOD4184 or IRLR7843, not FR120N"],
                 ["E27 fans, converted", "9 (+2 spare)", "Same model so speeds match"],
                 ["S-75-5 PSU, 2 fuse holders, 10 A fuses", "1 / 2 / spares", "As in the wiring guide"],
                 ["UTP Cat5e solid core", "≈ 3 m", "One cable for both sensors"],
                 ["Wago 221-415 / 221-413", "as needed", "Buses, signal GND, fan junctions, shared step-up outputs"]],
                [70 * mm, 35 * mm, 65 * mm]),
          P("<b>No longer needed:</b> NodeMCU boards, level shifters, breadboard, link cable.", small)]

    # ---- 6. Upload
    s += [PageBreak(), P("6. Upload the code", h1),
          P("All code is in the repository folder <b>Breeze/Artifact/final/esp32_main/</b>. Keep the 5 files together "
            "in a folder named exactly <b>esp32_main</b>."),
          table([["File", "What it is"],
                 ["<b>esp32_main.ino</b>", "Main program: open this one. The others open as tabs."],
                 ["config.h", "Pins, fan groups and settings"],
                 ["sensors.h", "Reads an HC-SR04 and says why when it can't"],
                 ["health.h", "Turns the last 8 readings into OK / unstable / not connected"],
                 ["fan_control.h", "Distance → fan speed"]], [40 * mm, 130 * mm]),
          P("Steps", h2)]
    steps = ["Arduino IDE → File → Preferences → Additional boards manager URLs: "
             "<font name='Mono' size='8'>https://espressif.github.io/arduino-esp32/package_esp32_index.json</font>",
             "Tools → Board → Boards Manager → install <b>esp32 by Espressif</b> (2.x or 3.x). No other libraries needed.",
             "Open <b>esp32_main.ino</b>. In the <b>config.h</b> tab set <b>MIN_RUN_PERCENT</b> to the lowest % where your fans keep turning (find it with the <b>test 1</b> command, section 7).",
             "<b>Disconnect the red wire to 5V/VIN</b> (keep GND). Then plug in USB.",
             "Tools → Board: <b>ESP32 Dev Module</b>. Tools → Port: the ESP32's COM port.",
             "Press <b>Upload</b> once: all 5 files are built and sent together.",
             "Open the Serial Monitor: <b>115200</b> baud, line ending <b>New Line</b>.",
             "Unplug USB, reconnect the red 5V/VIN wire for normal running."]
    s += [Paragraph(t, bullet, bulletText=f"{k + 1}.") for k, t in enumerate(steps)]
    s += [P("Upload problems", h2),
          table([["Message", "Fix"],
                 ["<b>config.h: No such file or directory</b>", "A file is missing, or the folder isn't named esp32_main."],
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
          P("At every power-on the ESP32 runs <b>F1 to F9 one at a time at 100 % for 2 s each</b>, and names the fan that "
            "should be spinning. Watch each fan. If one stays still on its turn:")]
    s += bullets(["<b>Module LED off:</b> the signal isn't arriving. Check the yellow PWM wire and the green GND to the ESP32.",
                  "<b>Module LED on, fan still:</b> power side. Check 9.5 V on blue + / −, fan red → +, fan black → LOAD."])
    s += [P("The ESP32 can't sense the modules electrically (it only sends the PWM signal), so you check by eye. "
            "Set STARTUP_FAN_TEST = false in config.h to skip the test.", small),
          P("Report every 2 seconds", h2),
          codeblock("==== 24 s ==== running\n"
                    "Sensor 1 (TRIG 13, ECHO 34)   30.0 cm  -> F1-F4 | OK\n"
                    "Sensor 2 (TRIG 33, ECHO 35)     --     -> F5-F9 | NOT CONNECTED: no reply. Check sensor 5V, ...\n"
                    "Fans:  F1 65%  F2 65%  F3 65%  F4 65%  |  F5 0%  F6 0%  F7 0%  F8 0%  F9 0%\n"
                    "Sensors working: 1 of 2. Type 'help' for fan tests."),
          Spacer(1, 4),
          table([["Sensor message", "Meaning", "What to check"],
                 ["<b>30.0 cm  OK</b>", "Working", "Hold a book at 20 / 50 / 100 cm and compare with a tape measure"],
                 ["<b>OK, nothing in front</b>", "Working, nothing within ≈ 4 m", "Put your hand in front: a distance should appear"],
                 ["<b>NOT CONNECTED: no reply</b>", "Sensor never answered", "Sensor 5 V and GND, TRIG wire, ECHO wire, the divider's resistors"],
                 ["<b>NOT CONNECTED: ECHO always HIGH</b>", "ECHO input stuck high", "ECHO wire and divider. If all is plugged in: unplug the sensor's 5 V for a moment (it can freeze)"],
                 ["<b>UNSTABLE: drops out</b>", "Works, but fails now and then", "Loose wire: wiggle-test the cable and the divider joints"]],
                [45 * mm, 45 * mm, 80 * mm]),
          P("Commands", h2),
          P("Type in the Serial Monitor's message box and press Enter."),
          table([["Command", "What it does"],
                 ["<font name='Mono'>test</font>", "Run every fan in turn again (2 s each)"],
                 ["<font name='Mono'>test 3</font>", "Step fan 3 through 0 → 40 → 70 → 100 → 0 %. Use it to find MIN_RUN_PERCENT"],
                 ["<font name='Mono'>f3 60</font>", "Hold fan 3 at 60 % (f3 0 = off), ignoring its sensor. Use it to measure voltages"],
                 ["<font name='Mono'>load 3</font>", "Run every fan on step-up XL3 (F3 + F4) at 100 %, to check a shared step-up under load. <font name='Mono'>load 7</font> = F8 + F9"],
                 ["<font name='Mono'>auto</font>", "All fans back to following their sensors"],
                 ["<font name='Mono'>status</font>", "Print the report now"],
                 ["<font name='Mono'>help</font>", "List the commands"]], [30 * mm, 140 * mm])]

    # ---- 8. Checks
    s += [PageBreak(), P("8. Measuring and first power-on", h1),
          P("Voltage check for one fan", h2),
          P("Black probe in COM, red probe in V. Use <font name='Mono'>f5 100</font> / <font name='Mono'>f5 0</font> to hold the fan fully on or off while measuring (at other speeds the meter shows an average)."),
          table([["Red probe", "Black probe", "Should read", "If it reads −9 V"],
                 ["XL6009 OUT+", "XL6009 OUT−", "+9.5 V", "Step-up output wires swapped"],
                 ["Module blue +", "Module blue −", "+9.5 V", "<b>Danger:</b> + and − swapped at the module. Unplug now, swap them, touch-check the module"],
                 ["Fan red", "Fan black", "f5 100: +9.5 V · f5 0: ≈ 0 V", "Fan wires swapped: red → blue +, black → LOAD (otherwise it blows backwards)"]],
                [30 * mm, 30 * mm, 40 * mm, 70 * mm]),
          P("Before every power-on", h2)]
    checks = ["PSU measured alone: 5.0–5.1 V. Every XL6009 measured alone: 9.5 V.",
              "Both 10 A fuses in place. Mains cover closed, earth connected.",
              "Continuity +5 V ↔ GND does NOT beep. No loose strands at screw terminals.",
              "Fan red → blue +, fan black → LOAD on every module.",
              "XL3 and XL7 each feed two modules: both blue + on OUT+, both blue − on OUT−.",
              "Only 3.3 V or signal wires touch ESP32 GPIO pins. Both ECHO wires go through their divider.",
              "ESP32 GND → every module's green GND."]
    s += [Paragraph(c, bullet, bulletText="□") for c in checks]
    s += [P("First power-on", h2)]
    first = ["Plug in, watch 10 s: no smell, smoke, heat.",
             "Fan test: each fan spins when it's named, and only that one.",
             "Report says <b>Sensors working: 2 of 2</b>.",
             "Hand in front of sensor 1: <b>F1–F4</b> speed up together, F5–F9 stay off. Same for sensor 2 → <b>F5–F9</b>.",
             "Walk away past 50 cm: the group slows down and stops.",
             "<font name='Mono'>load 3</font> and <font name='Mono'>load 7</font>: shared step-ups stay at 9 V or more and don't get too hot (section 4b).",
             "Wiggle-test the sensor cable and divider joints: no sensor turns UNSTABLE.",
             "Run 30 minutes, then touch-check modules, XL6009s and fan motors: only slightly warm."]
    s += [Paragraph(c, bullet, bulletText="□") for c in first]
    s += [Spacer(1, 6), callout("If something smells or smokes: unplug the wall plug (or charger) first, then USB. "
                                "Don't touch parts for a few minutes. Replace any part that got hot or discoloured.", WARNFILL, RED),
          Spacer(1, 4), callout("During the exhibition: power off before swapping a fan. Re-check polarity before powering on.")]

    # ---- 9. Settings
    s += [PageBreak(), P("9. Settings (config.h)", h1),
          P("Change values in the config.h tab, then upload again."),
          table([["Setting", "Default", "Meaning"],
                 ["FAN_SENSOR[]", "0,0,0,0,1,1,1,1,1", "Which sensor each fan follows (0 = sensor 1, 1 = sensor 2). Change to regroup fans"],
                 ["FAN_STEPUP[]", "1,2,3,3,4,5,6,7,7", "Which step-up feeds each fan (XL number). Shared step-ups start their fans further apart"],
                 ["START_STAGGER_MS", "150", "Delay between the fans of a group starting"],
                 ["DIST_OFF_CM / DIST_MAX_CM", "50 / 10", "Fan off / full-speed distance"],
                 ["MIN_RUN_PERCENT", "30", "Lowest running speed (measure with test N)"],
                 ["KICK_PERCENT / KICK_MS", "100 / 300", "Start-up kick (0 = off)"],
                 ["RAMP_MS_FULL", "1500", "Time for a 0 → 100 % change"],
                 ["NO_PERSON_HOLD_MS", "1000", "Fans keep their speed this long when the sensor briefly loses the person"],
                 ["PWM_FREQ", "500", "Keep 500–1000 Hz (the modules' optocouplers are slow)"],
                 ["STARTUP_FAN_TEST", "true", "Run every fan in turn at power-on"],
                 ["TEST_STEP_MS / STATUS_EVERY_MS", "2000 / 2000", "Test step length / report interval"]],
                [52 * mm, 35 * mm, 83 * mm])]

    doc.build(s)
    print("wrote", OUT)


if __name__ == "__main__":
    build()
