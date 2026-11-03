#!/usr/bin/env python3
"""Generate the three drumwise build guides as Word documents.

WHY A SCRIPT AND NOT THREE HAND-WRITTEN FILES
---------------------------------------------
Every number in these guides -- magnet span, standoff height, pin assignments,
the quiet-window default -- also exists in ENCLOSURE.md, PARTS.md, config.h or
the firmware. Hand-written .docx files are exactly where those numbers go stale,
because nothing checks them and nobody diffs a binary.

Constants live once, at the top of this file, with the source they came from
named. When the enclosure layout or a pin changes, this is the one place to
edit and all three documents follow.

Run:  python3 tools/make_build_guides.py
Figures are expected in docs/figures/ (see tools/make_build_figures.py).
"""
import pathlib
import sys

try:
    from docx import Document
    from docx.enum.section import WD_SECTION
    from docx.enum.table import WD_TABLE_ALIGNMENT
    from docx.enum.text import WD_ALIGN_PARAGRAPH
    from docx.oxml import OxmlElement
    from docx.oxml.ns import qn
    from docx.shared import Inches, Pt, RGBColor
except ImportError:
    sys.exit("python-docx is required:  pip install python-docx --break-system-packages")

ROOT = pathlib.Path(__file__).resolve().parent.parent
FIG = ROOT / "docs" / "figures"
OUT = ROOT / "docs"

# --- Brand, from BRAND.md ---------------------------------------------------
NAVY = RGBColor(0x28, 0x45, 0x61)
CYAN_TEXT = RGBColor(0x0B, 0x7A, 0x87)   # cyan darkened until it passes 4.5:1
INK = RGBColor(0x1A, 0x1D, 0x21)
MUT = RGBColor(0x5C, 0x65, 0x70)
RED = RGBColor(0xB0, 0x3A, 0x2C)
FONT = "Archivo"

# --- Facts. Each line names where it came from. -----------------------------
BOX = "LeMotech ABS, 82 x 65 x 24 mm internal"      # ENCLOSURE.md
MAGNET = "60 x 10 x 3 mm neodymium bar"             # COSTS.md, invoiced
MAGNET_COUNT = 4                                    # ENCLOSURE.md shear table; COSTS.md budgets 4/unit
MAGNET_SPAN = "58 mm of the 65"                     # (4 x 10) + 18 sensor
STANDOFF = "10 mm M2.5 nylon female-female"         # ENCLOSURE.md height stack
PIN_SDA, PIN_SCL, ADDR = "19", "18", "0x18"         # config.h
QUIET_DEFAULT = "6 minutes"                         # SETUP.md
LULL_MAX = "270 seconds"                            # replay of the recorded load
THRESHOLD_REC = "0.075"                             # replay recommendation
BOARD = "Adafruit ESP32-C6 Feather (PID 5933)"
SENSOR = "Adafruit LIS3DH (PID 2809)"
CABLE = "STEMMA QT cable, 100 mm (PID 4210)"
CELL = "LiPo 2000 mAh (PID 2011)"
WAKE_PIN = "A0 (GPIO0)"            # config.h: free and RTC-capable on this board
LIFE_NOWIRE = "about 5 months"     # PARTS.md
LIFE_WIRE = "about 2.8 years"      # PARTS.md
USB_HEIGHT = "10 to 14.8 mm"       # ENCLOSURE.md height stack


# --- Styling helpers --------------------------------------------------------
def _style(doc):
    n = doc.styles["Normal"]
    n.font.name = FONT
    n.font.size = Pt(10.5)
    n.font.color.rgb = INK
    n.paragraph_format.space_after = Pt(7)
    n.paragraph_format.line_spacing = 1.18
    # East-Asian font must be set too or Word substitutes for some glyphs.
    rpr = n.element.get_or_add_rPr()
    rf = rpr.find(qn("w:rFonts"))
    if rf is None:
        rf = OxmlElement("w:rFonts")
        rpr.append(rf)
    for a in ("w:ascii", "w:hAnsi", "w:eastAsia", "w:cs"):
        rf.set(qn(a), FONT)
    for name, size, colour, before in (("Heading 1", 19, NAVY, 20),
                                       ("Heading 2", 14, NAVY, 16),
                                       ("Heading 3", 11.5, CYAN_TEXT, 12)):
        s = doc.styles[name]
        s.font.name = FONT
        s.font.size = Pt(size)
        s.font.bold = True
        s.font.color.rgb = colour
        s.paragraph_format.space_before = Pt(before)
        s.paragraph_format.space_after = Pt(5)


def _shade(cell, hexval):
    el = OxmlElement("w:shd")
    el.set(qn("w:val"), "clear")          # never "solid" -- renders black
    el.set(qn("w:fill"), hexval)
    cell._tc.get_or_add_tcPr().append(el)


def para(doc, text, size=10.5, colour=INK, bold=False, italic=False,
         space_after=7, align=None):
    p = doc.add_paragraph()
    r = p.add_run(text)
    r.font.size = Pt(size)
    r.font.color.rgb = colour
    r.bold = bold
    r.italic = italic
    p.paragraph_format.space_after = Pt(space_after)
    if align is not None:
        p.alignment = align
    return p


def callout(doc, label, text, colour=RED):
    """A left-bordered note. Uses a paragraph border, not a table."""
    p = doc.add_paragraph()
    p.paragraph_format.left_indent = Inches(0.12)
    p.paragraph_format.space_before = Pt(8)
    p.paragraph_format.space_after = Pt(10)
    r = p.add_run(label + "  ")
    r.bold = True
    r.font.size = Pt(10)
    r.font.color.rgb = colour
    r2 = p.add_run(text)
    r2.font.size = Pt(10)
    r2.font.color.rgb = INK
    pbdr = OxmlElement("w:pBdr")
    left = OxmlElement("w:left")
    left.set(qn("w:val"), "single")
    left.set(qn("w:sz"), "18")
    left.set(qn("w:space"), "8")
    left.set(qn("w:color"), "%02X%02X%02X" % (colour[0], colour[1], colour[2]))
    pbdr.append(left)
    p._p.get_or_add_pPr().append(pbdr)
    return p


def table(doc, headers, rows, widths):
    t = doc.add_table(rows=1, cols=len(headers))
    t.alignment = WD_TABLE_ALIGNMENT.LEFT
    t.style = "Table Grid"
    for i, h in enumerate(headers):
        c = t.rows[0].cells[i]
        c.width = Inches(widths[i])
        c.text = ""
        r = c.paragraphs[0].add_run(h)
        r.bold = True
        r.font.size = Pt(9.5)
        r.font.color.rgb = RGBColor(0xFF, 0xFF, 0xFF)
        _shade(c, "284561")
    for row in rows:
        cells = t.add_row().cells
        for i, v in enumerate(row):
            cells[i].width = Inches(widths[i])
            cells[i].text = ""
            r = cells[i].paragraphs[0].add_run(str(v))
            r.font.size = Pt(9.5)
            r.font.color.rgb = INK
    return t


def figure(doc, filename, caption, width=6.4):
    path = FIG / filename
    if not path.exists():
        para(doc, "[missing figure: %s]" % filename, colour=RED, italic=True)
        return
    doc.add_picture(str(path), width=Inches(width))
    doc.paragraphs[-1].alignment = WD_ALIGN_PARAGRAPH.CENTER
    para(doc, caption, size=9, colour=MUT, italic=True, space_after=12,
         align=WD_ALIGN_PARAGRAPH.CENTER)


def steps(doc, items):
    for i, (title, body) in enumerate(items, 1):
        p = doc.add_paragraph()
        p.paragraph_format.space_before = Pt(9)
        p.paragraph_format.space_after = Pt(3)
        r = p.add_run("%d.  " % i)
        r.bold = True
        r.font.size = Pt(11)
        r.font.color.rgb = CYAN_TEXT
        r2 = p.add_run(title)
        r2.bold = True
        r2.font.size = Pt(11)
        r2.font.color.rgb = INK
        if body:
            b = doc.add_paragraph()
            b.paragraph_format.left_indent = Inches(0.26)
            b.paragraph_format.space_after = Pt(6)
            rb = b.add_run(body)
            rb.font.size = Pt(10.5)
            rb.font.color.rgb = INK


def mono(doc, text):
    p = doc.add_paragraph()
    p.paragraph_format.left_indent = Inches(0.15)
    p.paragraph_format.space_before = Pt(4)
    p.paragraph_format.space_after = Pt(9)
    r = p.add_run(text)
    r.font.name = "Consolas"
    r.font.size = Pt(9.5)
    r.font.color.rgb = NAVY
    rpr = r._element.get_or_add_rPr()
    rf = OxmlElement("w:rFonts")
    for a in ("w:ascii", "w:hAnsi", "w:cs"):
        rf.set(qn(a), "Consolas")
    rpr.append(rf)
    return p


def cover(doc, number, title, subtitle, blurb):
    if (FIG / "logo.png").exists():
        doc.add_picture(str(FIG / "logo.png"), width=Inches(2.3))
    para(doc, "BUILD GUIDE %d OF 3" % number, size=9, colour=CYAN_TEXT, bold=True,
         space_after=3)
    h = doc.add_paragraph()
    r = h.add_run(title)
    r.font.size = Pt(26)
    r.font.name = FONT
    r.bold = True
    r.font.color.rgb = NAVY
    h.paragraph_format.space_after = Pt(2)
    para(doc, subtitle, size=12, colour=MUT, space_after=14)
    para(doc, blurb, size=10.5, colour=INK, space_after=16)


def page_break(doc):
    doc.add_page_break()


# ===========================================================================
# GUIDE 1 - Physical assembly
# ===========================================================================
def guide1():
    doc = Document()
    _style(doc)
    for s in doc.sections:
        s.page_width, s.page_height = Inches(8.5), Inches(11)
        s.left_margin = s.right_margin = Inches(0.85)
        s.top_margin = s.bottom_margin = Inches(0.8)

    cover(doc, 1, "Physical assembly",
          "From a box of parts to a sealed unit on the machine",
          "Everything here is mechanical. Nothing is powered on and no software is "
          "involved. At the end you have an assembled sensor mounted to an appliance, "
          "ready to flash in Guide 2.")

    doc.add_heading("What you need", level=1)
    table(doc,
          ["Part", "What it is", "Notes"],
          [[BOARD, "The mainboard", "Charger and fuel gauge built in"],
           [SENSOR, "The accelerometer", "Hardware FIFO for diagnostic bursts"],
           [CABLE, "The entire wiring harness", "Keyed; only fits one way"],
           [CELL, "Battery", "JST-PH, plugs straight in"],
           [BOX, "Enclosure", "Checked against these parts"],
           [MAGNET + " x%d" % MAGNET_COUNT, "Mounting",
            "Bars, not discs. Four, not two - see the shear note"],
           [STANDOFF + " x4", "Raises the board off the floor", "10 mm, not 12 or 15"],
           ["Two-part epoxy", "Bonds magnets, sensor and standoffs", "5-minute is fine"]],
          [2.0, 2.5, 2.2])
    para(doc, "")
    para(doc, "Tools: a small screwdriver, something to mix epoxy on, and calipers if "
              "you have them. No soldering is required for the standard build.",
         colour=MUT)

    doc.add_heading("Two things that ruin a build", level=1)
    callout(doc, "The magnets go INSIDE the box.",
            "Stuck to the outside they hold the box off the panel by their own "
            "thickness, and the mounting wall becomes an unsupported diaphragm that "
            "rings at its own resonance. You would be measuring the enclosure instead "
            "of the machine, and every spectral feature would be quietly wrong.")
    callout(doc, "Span, not symmetry.",
            "Bars close to the sensor clamp the wall and push its first mode into the "
            "kHz range, safely above anything measured. Bars at the box edges leave an "
            "80 mm span that resonates in the low hundreds of Hz, landing exactly on "
            "the bearing-defect band the health monitoring looks for. With the pairs "
            "abutting the sensor the unsupported span is just its own 18 mm, which is "
            "as far inside the clamp regime as this box allows. Close is a clamp. "
            "40 mm away is a drum skin.")

    doc.add_heading("Decide this before you glue anything", level=1)
    para(doc, "One optional soldered wire, from the LIS3DH INT pad to the Feather's "
              "%s, lets the accelerometer wake the chip only when the machine moves. "
              "Without it the sensor polls on a timer." % WAKE_PIN)
    table(doc,
          ["", "No wire (timer poll)", "One soldered wire (motion wake)"],
          [["Idle current", "~295 microamps", "~20 microamps"],
           ["Life on 2000 mAh", LIFE_NOWIRE, LIFE_WIRE],
           ["Tools", "None", "Soldering iron, one joint"]],
          [1.5, 2.6, 2.6])
    para(doc, "")
    callout(doc, "It is A0, not A1.",
            "Deep-sleep wake needs an RTC-capable pin, and MOTION_WAKE_PIN is set to 0 "
            "to match. A wire to any other pin wakes nothing. You would find out - the "
            "firmware prints 'no INT wire on GPIO0' at boot - but only after the sensor "
            "was already epoxied in.")
    callout(doc, "If you are doing it, it has to be step 1.",
            "Once the sensor is bonded to the floor with the Feather on standoffs "
            "10 mm above it, getting an iron onto the INT pad is unpleasant. Solder "
            "first, bond second.", colour=CYAN_TEXT)

    doc.add_heading("Step by step", level=1)

    doc.add_heading("1.  Solder the INT wire  (skip if not doing motion wake)", level=2)
    para(doc, "One joint: LIS3DH INT pad to the Feather's %s. Two things about the wire "
              "itself matter more than the joint does." % WAKE_PIN)
    para(doc, "Leave slack, so it cannot pull on the joint or stress the sensor's bond "
              "line when the lid goes on. And use thin stranded wire, not solid core: "
              "the sensor is rigidly bonded to the floor while the Feather sits on "
              "compliant standoffs, so a stiff wire between them is a mechanical "
              "coupling path that can feed board resonance into the very thing "
              "measuring vibration. Stranded is compliant enough not to care.")
    para(doc, "The firmware confirms the wire at boot, and it does not guess: it briefly "
              "disables the accelerometer's interrupt high-pass filter so gravity alone "
              "forces INT to assert, then checks whether the pin went high.", colour=MUT)

    doc.add_heading("2.  Bond the magnets and the sensor to the floor", level=2)
    para(doc, "The floor is the face that touches the appliance, and it is the only "
              "surface with a stiff path into the machine. Nothing else competes for it.")
    figure(doc, "fig1-floor.png",
           "Figure 1 - Floor layout. Four bars in abutting pairs, %s; the far end "
           "stays clear for the antenna." % MAGNET_SPAN)
    para(doc, "Mix the epoxy and bond all %d bars and the LIS3DH directly to the inside "
              "of the floor, in the arrangement above. Keep the sensor flat and fully "
              "seated - a rocking sensor measures its own bond line." % MAGNET_COUNT)
    callout(doc, "Four bars, not two.",
            "A rated pull figure is for lifting a magnet straight off thick steel. "
            "Nothing here pulls straight off - the box hangs on a vertical panel and "
            "gravity tries to slide it down, which only friction resists. Working a "
            "3 lb bar through the real load case: 1360 g rated, ~550 g through a 2 mm "
            "ABS wall, ~350 g on a thin painted panel, then x0.3 for friction leaves "
            "about 105 g. Against an 85 g assembly that is no margin at all, and "
            "vibration causes micro-slip that erodes friction further. This is how a "
            "mount creeps down a machine over months.")

    doc.add_heading("3.  Fit the standoffs to the board FIRST, then epoxy them down",
                    level=2)
    para(doc, "Never screw up through the floor. The floor is the mounting face: a "
              "protruding screw head reintroduces exactly the air gap that putting the "
              "magnets inside was meant to eliminate, and gives the box a pivot to rock "
              "on. The standoffs get bonded flat instead.")
    callout(doc, "Attach the board before you glue anything.",
            "Bond the standoffs first and they have to land within a fraction of a "
            "millimetre of the PCB's holes, with five-minute epoxy and no chance to "
            "adjust. Screw the board on first and the alignment is guaranteed by the "
            "board itself - you are using the part as its own jig. Then butter the "
            "standoff bases and lower the whole assembly in.", colour=CYAN_TEXT)
    para(doc, "The constraint that is not obvious: every foot has to land on bare ABS. "
              "The bars and the sensor are both about 3 mm proud, so a standoff perched "
              "on a bar sits 3 mm high and the board rocks. Bare floor is available at "
              "the antenna end beyond the bars' 60 mm length, and in the strip either "
              "side of the sensor.")
    steps(doc, [
        ("Screw the Feather to all four standoffs", ""),
        ("Set it in the box, antenna end at the clear end, and look underneath",
         "Check each foot lands on bare floor - not a bar, not the sensor."),
        ("If a foot does not clear, slide the board along the long axis",
         "It is 50.8 mm in an 82 mm box, so there is about 31 mm of travel."),
        ("Mark the foot positions, lift out, then epoxy",
         "Minimal epoxy - too much wicks out when you lower it back in."),
    ])
    callout(doc, "Three is fine if only three clear.",
            "Three points define a plane and will not rock; four with one perched on a "
            "magnet is worse than three flat. The board is not in the signal path - the "
            "accelerometer is bonded to the floor, not to it - so the standoffs only "
            "have to stop it rattling.", colour=CYAN_TEXT)
    para(doc, "Once cured you can unscrew the board for service and the standoffs stay "
              "put, which is the other reason to do it in this order.", colour=MUT)
    figure(doc, "fig2-stack.png",
           "Figure 2 - Height stack. The 24 mm internal depth is what forces a 10 mm "
           "standoff rather than 12 or 15.")

    doc.add_heading("4.  Connect the two boards", level=2)
    figure(doc, "fig3-wiring.png",
           "Figure 3 - The complete wiring. One keyed cable, one battery connector.")
    para(doc, "Click the %s between the Feather and the LIS3DH, then plug the LiPo into "
              "the Feather's JST-PH port. There is no polarity to get wrong and no "
              "breadboard. The I2C pins (SDA %s, SCL %s) and the sensor address (%s) are "
              "already set in config.h." % (CABLE, PIN_SDA, PIN_SCL, ADDR))

    doc.add_heading("5.  Mount the Feather, antenna end clear", level=2)
    para(doc, "Screw the Feather onto the standoffs with its antenna at the end of the "
              "box furthest from the magnets. All the conductive mass - magnets and "
              "battery - clusters at one end, leaving the antenna alone in clear air. "
              "A laundry room is already a poor RF environment; the case alone can "
              "cost 10 dB.")

    doc.add_heading("6.  Battery on the lid side, at the magnet end", level=2)
    para(doc, "The cell hangs from the lid, above the Feather, at the same end as the "
              "magnets. Two reasons: it keeps conductive mass away from the antenna, "
              "and it moves the cell as far as possible from a dryer's hot panel.")

    doc.add_heading("Openings in the case", level=1)
    para(doc, "The LeMotech box arrives sealed. Three things need to get through it, "
              "and one of them is not obvious.")
    table(doc,
          ["Opening", "Why", "Minimum that works"],
          [["USB-C", "Charging, and flashing through Phase 0 and 1",
            "Slot at %s above the floor" % USB_HEIGHT],
           ["BOOT button", "Maintenance mode is a brief hold; factory reset is 8 seconds",
            "4 mm hole you can reach with a pen"],
           ["LED", "The blink pattern is the only local diagnostic once it is on a wall",
            "Small hole, optionally filled with clear hot glue as a light pipe"]],
          [1.3, 3.0, 2.4])
    para(doc, "")
    callout(doc, "Do not cut the finished openings yet.",
            "Phase 0 runs on USB anyway - calibration wants POWER_MODE 0, which streams "
            "vibration at 1 Hz for replay.cpp and the benchmark chart - and you will be "
            "reflashing constantly. Nothing about the measurement depends on the lid: "
            "the floor bonding and the magnets do the mounting, and the lid only holds "
            "the battery, which you can leave out while on USB. Run the cable out "
            "through the lid seam, collect the baseline, and commit to a proper opening "
            "once you know the layout survives a real machine.", colour=CYAN_TEXT)
    para(doc, "When you do cut them:")
    steps(doc, [
        ("Mark from the assembled stack, not from a drawing",
         "Put the Feather on its standoffs in the box and mark through the wall. The "
         "USB-C jack sits %s above the floor and protrudes past the PCB edge - a "
         "combination that is easy to get wrong on paper and obvious with the board in "
         "front of you." % USB_HEIGHT),
        ("Drill and file for the cleanest finish",
         "Two pilot holes at the ends of the slot, then file between them. ABS cuts "
         "easily but grabs, so use a slow speed, a sharp bit, and back the wall with "
         "scrap so it cannot crack out."),
        ("Or melt it, with two precautions",
         "A fine soldering iron tip works. Use a scrap tip rather than your good one - "
         "ABS residue is hard to remove and will contaminate solder joints afterwards. "
         "And ventilate: melting ABS gives off styrene, and a fine tip means leaning "
         "over it."),
        ("Finish the port with a dust cover",
         "The silicone USB-C covers keep lint out, which matters more in a laundry room "
         "than it sounds."),
    ])

    doc.add_heading("Mount to the machine", level=1)
    figure(doc, "fig4-mount.png",
           "Figure 4 - Side panel, upper third, antenna end pointing up.")
    para(doc, "Side panel, upper third. The panel is stiffest away from the base, and "
              "there is less low-frequency chassis rumble up there. Avoid the door and "
              "any panel that visibly flexes - you would measure the panel rather than "
              "the drum.")

    doc.add_heading("Before you move on", level=1)
    table(doc,
          ["Check", "Why it matters"],
          [["Magnets and sensor are inside, bonded to the floor",
            "An external magnet turns the wall into a diaphragm"],
           ["Four bars fitted, not two",
            "Two leaves ~105 g of grip for an 85 g assembly on a shaking panel"],
           ["Pairs abut the sensor, %s" % MAGNET_SPAN,
            "Clamps the wall above the measured band"],
           ["No screw heads protrude from the floor",
            "Any bump reintroduces the air gap"],
           ["INT wire, if fitted, goes to %s and has slack" % WAKE_PIN,
            "Any other pin wakes nothing; a taut wire stresses the bond"],
           ["Antenna end has no magnets or battery near it",
            "Metal detunes a PCB antenna"],
           ["USB-C and BOOT reachable, even if only through the lid seam for now",
            "Flashing and recovery both depend on it"],
           ["Box sits flat against the panel, no rocking",
            "Direct contact is the whole point"]],
          [3.4, 3.3])
    para(doc, "")
    para(doc, "Guide 2 covers flashing the firmware and confirming the sensor responds.",
         colour=CYAN_TEXT, bold=True)
    return doc


# ===========================================================================
# GUIDE 2 - Flash and first power-on
# ===========================================================================
def guide2():
    doc = Document()
    _style(doc)
    for s in doc.sections:
        s.page_width, s.page_height = Inches(8.5), Inches(11)
        s.left_margin = s.right_margin = Inches(0.85)
        s.top_margin = s.bottom_margin = Inches(0.8)

    cover(doc, 2, "Flash and first power-on",
          "Getting firmware onto the board and proving the sensor responds",
          "Picks up from an assembled unit. At the end the sensor is running, the "
          "accelerometer is confirmed talking, and the setup hotspot is visible. "
          "Calibration is Guide 3.")

    doc.add_heading("Before you plug anything in", level=1)
    callout(doc, "Keep the project path short.",
            "The Windows 260-character path limit is a real constraint here. Build "
            "artefacts nest deeply, and a project sitting under a long path fails "
            "while writing dependency files - with errors that point at the compiler "
            "rather than at the path. C:\\dw\\laundry-sensor works. A folder buried "
            "under AppData does not.", colour=CYAN_TEXT)

    doc.add_heading("Flash it", level=1)
    steps(doc, [
        ("Connect USB-C", "No button dance is needed. esptool puts the C6 into "
         "download mode over USB-Serial-JTAG by itself, and Windows needs no driver - "
         "it appears as a COM port on its own."),
        ("Build and upload", "From the project folder, with the monitor attached so "
         "you see the boot output immediately."),
    ])
    mono(doc, "pio run -e feather_c6 -t upload -t monitor")
    para(doc, "If pio is not on your PATH - which is normal with the VS Code extension "
              "- call it directly, or use the checkmark in the PlatformIO toolbar:",
         colour=MUT)
    mono(doc, '& "$env:USERPROFILE\\.platformio\\penv\\Scripts\\pio.exe" run '
              '-e feather_c6 -t upload -t monitor')

    doc.add_heading("What a good boot looks like", level=1)
    para(doc, "The first lines out of the serial monitor tell you whether the hardware "
              "came up. The one that matters most is the accelerometer.")
    mono(doc, "=== Laundry Sensor 1.0.0 (washer) ===\n"
              "[accel] LIS3DH ready, +/-4g @ 50Hz\n"
              "[power] cold start, RTC state initialised\n"
              "[portal] setup AP open: drumwise-setup-a4b3c2")
    para(doc, "A slow-blinking LED means the same thing the log does: not set up yet, "
              "waiting for someone to join the hotspot.")

    doc.add_heading("If it does not", level=1)
    table(doc,
          ["Symptom", "Cause", "Fix"],
          [["No LIS3DH line, or an I2C error",
            "Cable not fully clicked in, or seated in the wrong port",
            "Reseat both ends of the STEMMA QT cable"],
           ["Nothing on serial at all",
            "Monitor opened before the board enumerated",
            "Close the monitor, replug, reopen"],
           ["Board not found during upload",
            "Another program holding the COM port",
            "Close other serial monitors and retry"],
           ["Errors about writing .d files",
            "Project path too long for Windows",
            "Move the project to a short path such as C:\\dw"],
           ["esptool crashes with a Python TypeError",
            "rich-click and click versions mismatched in PlatformIO",
            "Pin them: click 8.1.8 with rich-click 1.8.x"]],
          [2.2, 2.3, 2.2])

    doc.add_heading("Confirm the sensor is actually moving", level=1)
    para(doc, "The accelerometer reporting ready is not the same as the accelerometer "
              "being usefully mounted. Tap the machine panel firmly with the unit "
              "attached and watch the serial output - the live reading should jump. "
              "If it barely moves, the box is not making proper contact, or it is "
              "mounted somewhere that does not transmit vibration.")
    callout(doc, "Worth doing now, not later.",
            "This is the cheapest possible check of the mechanical build. A sensor "
            "that reads nothing when you thump the panel will read nothing during a "
            "wash cycle either, and you would rather discover that before spending an "
            "hour on calibration.", colour=CYAN_TEXT)

    doc.add_heading("Before you move on", level=1)
    table(doc,
          ["Check", "What you should see"],
          [["Firmware uploaded without error", "SUCCESS, and the board reboots"],
           ["Accelerometer initialised", "[accel] LIS3DH ready, +/-4g @ 50Hz"],
           ["Setup hotspot visible", "drumwise-setup-xxxxxx in your phone's WiFi list"],
           ["LED blinking slowly", "Means 'not configured yet'"],
           ["Reading responds to a thump", "Live value jumps, then settles"]],
          [3.2, 3.5])
    para(doc, "")
    para(doc, "Guide 3 covers joining the hotspot, setting it up, and running the "
              "calibration load.", colour=CYAN_TEXT, bold=True)
    return doc


# ===========================================================================
# GUIDE 3 - Setup and calibration
# ===========================================================================
def guide3():
    doc = Document()
    _style(doc)
    for s in doc.sections:
        s.page_width, s.page_height = Inches(8.5), Inches(11)
        s.left_margin = s.right_margin = Inches(0.85)
        s.top_margin = s.bottom_margin = Inches(0.8)

    cover(doc, 3, "Setup and calibration",
          "Getting on the network, then tuning to the actual machine",
          "Picks up from a flashed unit with its hotspot visible. At the end the "
          "sensor is on your WiFi, calibrated against a real load, and sending "
          "notifications.")

    doc.add_heading("Connect it", level=1)
    steps(doc, [
        ("Join the hotspot", "On any phone, open WiFi settings and join "
         "drumwise-setup-xxxxxx. The last six characters are the device id, so two "
         "units are never confusable."),
        ("Wait for the page", "The setup page opens by itself - no app, no typing an "
         "IP address. If it does not, open any http:// address in a browser."),
        ("Name the machine and pick its type", "The name is what appears in "
         "notifications, so 'Kitchen washer' beats 'Sensor 1'. Type sets the duty "
         "profile and the machine indicator."),
        ("Choose your WiFi and enter the password", "2.4 GHz only - the C6 does WiFi 6 "
         "but still on 2.4 GHz."),
        ("Save", "The hotspot vanishes. That disappearance IS the confirmation it "
         "worked."),
    ])
    callout(doc, "There is no account and no cloud sign-up.",
            "Notifications go to the free ntfy app on a random topic the device "
            "generates, or to your own MQTT broker. Nothing to register, nothing that "
            "can be discontinued later and take the product with it.", colour=CYAN_TEXT)

    doc.add_heading("The calibration readout", level=1)
    para(doc, "The setup page carries a live vibration display - current reading, "
              "trigger level, a bar, and the detected state, polled once a second. The "
              "portal keeps sampling at the full 50 Hz the whole time it is open, "
              "specifically so that readout is real rather than decorative.")
    para(doc, "This is the part that beats an off-the-shelf vibration sensor. Those "
              "give you four fixed sensitivity levels and no feedback: you pick one, "
              "wait three days, and find out whether you guessed right. Here you start "
              "a load, watch the number rise, and see immediately whether the sensor is "
              "mounted somewhere that actually moves.")

    doc.add_heading("Run a real load", level=1)
    para(doc, "Calibration means one full cycle with the portal open, watching. What "
              "you are looking for:")
    table(doc,
          ["Phase", "What you should see", "What it tells you"],
          [["Machine idle", "Reading sits near the noise floor",
            "Your baseline, and whether the mount picks up room vibration"],
           ["Fill and soak", "Long quiet stretches, sometimes minutes",
            "Exactly why the quiet window has to be generous"],
           ["Wash and spin", "Reading well above the trigger line",
            "Confirms the mount transmits real vibration"],
           ["Cycle ends", "Reading drops and stays down",
            "The quiet window starts counting from here"]],
          [1.5, 2.6, 2.6])

    doc.add_heading("The one setting worth your attention", level=1)
    para(doc, "'Wait this long after the machine stops', defaulted to %s." % QUIET_DEFAULT)
    callout(doc, "Do not shorten it without evidence.",
            "The simulator shows why: at 3 minutes a single wash cycle produces three "
            "false 'done' alerts, because washers go quiet for up to %s mid-cycle "
            "during soak and fill. The recorded load used to validate the detector had "
            "a longest mid-cycle lull of exactly that, and the recommended setting "
            "adds 90 seconds of margin on top." % LULL_MAX)
    # QUIET_DEFAULT reads as a noun ("6 minutes"), so it cannot be dropped in
    # front of "quiet window" without producing "a 6 minutes quiet window".
    para(doc, "For reference, replaying that recorded load recommended a threshold of "
              "%s and a quiet window of %s. If your live calibration lands near those "
              "numbers, the detector is validated end to end - the recorded trace and "
              "the live sensor agree about the same machine."
              % (THRESHOLD_REC, QUIET_DEFAULT))

    doc.add_heading("Record this for the baseline", level=1)
    para(doc, "Phase 0 is 15 mixed loads with a notebook. For each one, note:")
    table(doc,
          ["Record", "Why"],
          [["Machine and load type", "Towels behave nothing like a delicates cycle"],
           ["Cycle length by the clock", "The ground truth to check detection against"],
           ["Whether the 'done' alert arrived", "And how long after the machine stopped"],
           ["Any false alert, and roughly when", "A false alert mid-cycle means the "
            "quiet window is too short"],
           ["Peak reading seen", "Tells you the headroom above the trigger"]],
          [2.6, 4.1])
    para(doc, "")
    callout(doc, "Do not tune after every load.",
            "One cycle is one sample. A threshold changed to fix a single odd result "
            "is usually fitting noise, and you lose the ability to compare loads "
            "against each other. Collect the set first, then decide.", colour=CYAN_TEXT)

    doc.add_heading("Recovery, if you need it", level=1)
    table(doc,
          ["Action", "How", "Effect"],
          [["Maintenance mode", "Hold BOOT briefly at power-on",
            "Portal reopens, every setting kept"],
           ["Factory reset", "Hold BOOT for 8+ seconds",
            "Settings wiped. Recovery only"]],
          [1.9, 2.4, 2.4])
    para(doc, "")
    para(doc, "The firmware blinks the LED while you hold and prints a countdown to "
              "serial, so the two are distinguishable without guessing.", colour=MUT)
    return doc


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    for fn, name in ((guide1, "drumwise-guide-1-assembly.docx"),
                     (guide2, "drumwise-guide-2-flash.docx"),
                     (guide3, "drumwise-guide-3-calibration.docx")):
        d = fn()
        p = OUT / name
        d.save(str(p))
        print("  wrote %-42s %6.0f KB" % (p.relative_to(ROOT), p.stat().st_size / 1024))


if __name__ == "__main__":
    main()
