# Anet E10 — parts worksheet

**This is not a shopping list. It is the list of things to determine, with the
search terms attached** so that once you know what is broken you can order it
without guessing.

Do not order anything until the three unknowns at the top are answered. Two of
them are free to answer and one of them may make most of this list unnecessary.

---

## Answer these three first

**1. Does the previous owner still have the STL files? — HE CANNOT PRINT**

He printed these parts *on this machine*, and it is the only printer he has. So
when it broke he lost the ability to make its own spares. He cannot run you
replacements.

**Files are a separate question from printers.** Ask anyway:

> "Do you still have the STL files you printed those brackets from?"

With the files, a print service or a borrowed printer turns this into a job.
Without them, you are identifying someone else's remixes from photographs, which
is the expensive part — not the filament.

- [ ] Has the STLs: ______________________

If the answer is no, prefer **reverting to stock Anet parts** (below) over
hunting for the mods. Whatever you do print, print it in **PETG, not PLA** — the
parts appear to have crept rather than snapped, and PLA softens around 60 °C
sitting next to a 250 °C hotend. Reprinting in PLA repeats the failure.

**2. What voltage is the machine? — ANSWERED: 12 V**

PSU output confirmed **12 V 20 A** (240 W). Note this is the DC bus, not the
110 V AC wall input — the wall figure is the same on every machine sold in the
US and tells you nothing about parts.

**Every heater, fan and bed you buy must be 12 V.** A 24 V heater on this
machine simply never reaches temperature; 12 V parts on a 24 V machine burn out.
This is now decided, so buy accordingly and ignore any listing that does not
state the voltage.

Budget note: 240 W total is adequate but not generous for a 220 × 270 bed. Slow
bed warm-up is normal on this machine, not a fault. PETG wants only 70 °C, so it
is not a problem here — but do not expect ABS bed temperatures in a hurry, and
do not "fix" slow heating by fitting a higher-wattage bed without checking the
PSU headroom first.

**3. What is actually damaged?**

You have seen four parts on a table. You have not yet seen the frame, bed,
wiring or electronics. Fill in the inspection list below before buying anything.

---

## FINDINGS — inspection done

**Frame: passes.** Rocked ~1 mm corner to corner on granite, unchanged after
loosening and retightening all corner brackets. Resolved with a rubber pad
shim rather than bolting it flat. Tilt back/right per bubble level is
irrelevant — an FDM printer references its own geometry, not gravity.

**All three axes move freely.** No binding on X, Y or Z.

**Bed: repaired and verified.** The pigtail had torn off the pads (16 AWG
red/black heater, 24 AWG blue/green thermistor). Pads were intact, not lifted.
Rewired direct to the pads, connector abandoned. A solder whisker between the
thermistor pads caused a MAXTEMP error — MAXTEMP means *shorted*, not hot,
because an NTC reads low resistance as high temperature. Removed, error cleared.

Verified at 65 °C: all four wire sheaths read 18.5 °C on an IR gun. Consistent
across all four is the point — a single bad joint would run hotter than its
neighbours. Bed corners run cooler than centre, which is normal.

**Heatsink fan: working.** This is the mandatory one.

**Bed surface** is gold/yellow film — Kapton or the "3M Film" in the manual's
BOM. **PETG bonds to this far too well.** Use a PVA glue stick as a release
layer, and less first-layer squish than PLA, or you will tear the film off.

### Still needed — MOTION WEAR REFRESH

The machine is proven working, so the remaining spend is on wear items rather
than diagnosis. Doing them together removes variables from the dimensional
calibration instead of chasing them one at a time.

| Part | Status | Search term | Approx | Notes |
|---|---|---|---|---|
| **GT2 belt, 6 mm open** | **FITTED** | `GT2 belt 6mm open 5m` | $8 | Both X and Y were worn. Measure the lengths needed and cut long |
| **Motor drive pulleys** | **FITTED** | bundled in kit | — | 20T confirmed by measurement, see below. `X80 Y80` unchanged |
| **Idler pulleys** | **CLOSED — originals reused** | `GT2 idler pulley 6mm belt flanged 3mm bore` (and 5 mm) | $8 | Kit parts too wide to spin freely in these brackets. **Bores differ: X is 3 mm, Y is 5 mm** — a kit of five identical pulleys will not cover both axes. Must be **flanged**. Toothed or smooth both work here, because the belt's *toothed* face is what contacts the idler; smooth is what is fitted. A smooth idler is only mandatory where the belt's flat back runs against it |
| **LM8UU linear bearings** | **FITTED — Y axis, under the bed** | `LM8UU` | $10/10 | **Count yours first** — roughly 10 on this machine across X, Y and Z. Buy a spare pack; mixing old and new just relocates the problem |

Machine dates from 2017 with an unknown service history, so treat all three as
routine maintenance rather than repair. Idlers contain bearings and wear; belts
stretch; LM8UUs go notchy.

Slide the carriage and bed by hand with the motors off before ordering. Anything
that feels notchy rather than smooth is a bearing due for replacement.

**The Y LM8UUs were replaced in the end**, during the bed surface swap, while
the bed was off and access was free. They had been deferred once the rods were
reseated — reseating cured the notchiness, so the old bearings were not clearly
faulty — but with the bed already stripped the marginal cost of fitting the new
ones was a few minutes, and it removes a suspect permanently.

> Reseat and align the rods **before** condemning any linear bearing.
> Notchiness is a symptom of geometry as often as of wear, and the rods cost
> nothing to check. That distinction still held here: the originals were fine
> once the rods were straight. The swap was opportunistic, not a repair.

**Symptoms that identified them:**

- **Y pops audibly near mid-travel** when the bed is pushed by hand — teeth
  skipping over the pulley, or a stretched section passing through
- **X belt jumped off the carriage while being tensioned** — either rounded
  teeth that cannot grip, or a clamp that is not holding

Both axes measured **~0.25 mm of backlash** with a 50 mm out-and-back test
(`G1 Y50` / `G1 Y100` / `G1 Y50`, reading a rule taped to the bed against a fixed
pointer). Identical figures on both axes pointed at a common cause rather than
one bad pulley, and worn belts fit exactly.

**That backlash is why the Y cube measurements wandered** — 19.90, then 20.64,
then 21.00 — rather than being consistently wrong. Do not calibrate around it;
replace the belts first, same reasoning as the zip-tied tensioner.

**RESOLVED — verified by xyzCalibration cube after the belt and pulley refresh:**

| Axis | Measured | Error |
|---|---|---|
| X | 19.99 | −0.01 |
| Y | 20.09 | +0.09 |
| Z | 19.99 | −0.01 |

Against a Y that previously swung over a full millimetre between measurements,
this is the belts doing exactly what was predicted. `X80 Y80 Z400` all confirmed
correct — no `M92` change was needed, which also independently confirms the new
drive pulleys are 20T.

The residual **+0.09 on Y is not worth correcting**. At 0.45% it sits inside what
extrusion width and elephant foot produce on any machine, and pulling steps/mm
to absorb a slicer effect only relocates the error into travel distance, where
it is harder to see. Calibrate steps/mm from measured *travel*, never from a
printed cube.

Inspect the old belts on removal: rounded tooth profiles, cracking at the tooth
roots, or a visibly stretched section confirms it and tells you whether a bad
idler caused it.

**Motor drive pulleys — REPLACED, 20T confirmed.** These were not a separate line
item; they arrived bundled in one of the kits above. Measured **12 mm across the
teeth**, which is the 20-tooth outer diameter (16T is ~9.7 mm). So `X80 Y80`
stays correct and no `M92` change was needed.

> **Any drive-pulley swap must be checked before printing.** Steps/mm is a
> function of tooth count: 20T gives 80 steps/mm at 1/16, 16T needs 100. Kits
> ship 16T often enough that this is worth measuring every time. A 16T pulley on
> 80 steps/mm prints every X and Y dimension 20% small, and nothing about the
> first layer looks wrong -- it is only caught by measuring the part.

Verify in place with a rule against a fixed pointer:

```
G28
G1 X10 F3000     mark the carriage
G1 X110 F3000    travel must measure 100 mm
```

Repeat on Y. This also catches a **grub screw sitting on the round of the motor
shaft instead of the flat** -- that holds until the first fast direction change,
then slips, and presents as layer shift that looks exactly like a tension
problem.

**Idler pulleys — CLOSED. Originals reused, verified good.** The kit idlers are
too wide to spin freely in this machine's brackets, so the originals went back
in. Each was spun by hand before refitting and again under full torque after,
and all run smooth. No action outstanding. The unused kit idlers stay in the
spares box in case a bore or width match turns up later.

These idlers **come apart into halves when removed**, which is normal and not
damage: a bearing with separate flange pieces that only becomes one assembly
once the shoulder screw is torqued. If they ever come out again, the check that
matters is done **after** reassembly, not before — a bearing that turns
perfectly in your fingers can bind once tight, if the flanges pinch the outer
race instead of clamping the inner.

### Repairs — done

Every item below was repaired or replaced. The machine printed most of its own
spares in PETG once it was limping.

| Part | Outcome |
|---|---|
| ~~Hotend~~ | MK8 kit, 12 V 40 W, $16.19. The original nozzle was carbonised solid — filament would not pass by hand at 210 °C, and the outside carried burn deposits. That was the cause of the under-extrusion, the ridged walls and the extruder skipping, all of which cleared on replacement |
| ~~X carriage~~ | Reprinted in PETG. The original was PLA sitting next to the hotend and had crept, which moves the nozzle off where firmware thinks it is — and drifts *during* a print, so it cannot be calibrated out |
| ~~X belt tensioner~~ | Reprinted and fitted. Was held with zip ties |
| ~~Y front belt holder~~ | Fitted |
| ~~Endstops (X, Y, Z)~~ | All three now properly mounted. The improvised X mount was not holding the switch where the carriage could reach it, which is what caused `G28 X` to fail and halt the printer after the reflash |
| ~~Blower / fan housing~~ | Reprinted, fitted first time |
| ~~Y smooth rods~~ | **Not bent — shifted in their rear mounts.** See the parallelism note in the inspection table |

**The machine printed its own replacements.** Improvised fixes — zip-tied belts,
a taped endstop — were good enough to bootstrap PETG prints of the real brackets,
and nothing else. They were never good enough to measure against: a shifting
endstop moves the origin between prints, and a belt at whatever tension a zip tie
happens to give adds backlash that creeps as the plastic relaxes and the frame
warms. That is dimensional error which varies run to run, and a *drifting* error
cannot be compensated the way a consistent one can.

That distinction is why the two calibration cubes taken mid-repair disagreed with
each other and with themselves — Y swung from 19.9 to 20.64 between them. Those
numbers were measuring the outstanding faults, not the calibration.

**Q5 assumes this printer's error is stable.** Only measure once nothing on the
machine is known-broken.

---

## Inspection — original checklist

Ordered cheapest-consequence to fatal.

| Check | How | Result |
|---|---|---|
| Z screw-support heights match | Straight ruler, both sides. Manual §E.1 | |
| Z lead screws straight | Roll on a flat surface | |
| Smooth rods straight | Roll on glass | |
| Smooth rods **parallel** | Push the bed/carriage through full travel by hand, motors off. Must feel uniform, no tight spots | **FOUND: Y rods shifted in their rear mounts.** Not bent — misaligned. The two rods were not parallel, so the bearings fought each other along the travel. Binds and produces inconsistent Y dimensions, and "roll it on glass" passes it happily |
| Frame diagonals equal | Tape measure, corner to corner | |
| Bed plate flat | Straight edge, both ways + diagonal | |
| Belts intact, pulleys tight | By hand | |
| Wiring intact, no chafe | Especially bed wiring, before power | |
| X carriage not deformed | Compare to the STL / eyeball for sag | |

**Two Z motors, two lead screws.** A drop can leave the sides at different
heights and rack the gantry. The manual documents the fix — rotate the flexible
couplings until both screw-nut supports measure equal — so check this *before*
concluding anything is bent.

**Deal-breaker:** a racked or bent frame. Everything else is cheap. A frame that
is out of square cannot produce trustworthy dimensions, which is the only reason
you would use this machine for the coupons.

---

## Printed parts — free if you can print them

All four parts in the photo are aftermarket PLA, not stock Anet. **Reprint in
PETG.** Sources: Printables and Thingiverse both carry E10 brackets; search must
say E10, not A8 — the A8 is an acrylic single-Z-screw machine and its brackets
do not fit.

| Part | Status | Notes |
|---|---|---|
| X carriage (orange, holds hotend) | | Deformation here moves the nozzle off where firmware thinks it is |
| Belt tensioner (orange, spring + thumbscrew) | | |
| Black bracket | | Visible fracture at the lower edge |
| Fan housing + green arm | | |

**Alternative to printing: revert to stock.** These replace Anet originals,
which are buyable. Often simpler than identifying someone else's remix.

---

## Commodity parts — generic, not Anet-specific

Buy by specification. Anet's internal codes (e.g. hot end `1100100042`) resolve
only on Anet's own store.

| Item | What to search | Approx |
|---|---|---|
| Hot end, complete | "Anet A8 E10 hotend kit MK8 1.75mm 0.4mm **12V**" | $10–20 |
| Nozzles | "MK8 brass nozzle 0.4mm 1.75mm" — buy a 10-pack | $8 |
| Heater cartridge | "heater cartridge **12V** 40W" | $6 |
| Thermistor | "100k NTC 3950 thermistor cartridge" | $6 |
| ~~PTFE liner~~ | **REPLACED.** Was the cause of the original extrusion failure — a cold pull produced a flat, full-diameter tip, proving the filament never reached the nozzle taper | $6 |
| Extruder drive gear | "MK8 extruder drive gear 1.75mm" | $6 |
| Linear bearings | "LM8UU" | $10/10 |
| Smooth rod | "8mm hardened smooth rod" — measure length first | $12 |
| Belt | "GT2 belt 6mm open" | $8 |
| Lead screw | "T8 lead screw + brass nut" — measure length | $12 |
| Coupling | "5x8mm flexible shaft coupling" | $6 |
| Stepper | "NEMA 17" | $12 |

**A8 parts that DO cross over:** hot end, heater, thermistor, nozzles, drive
gear, and all the motion commodities above.

**A8 parts that DO NOT:** anything structural. Brackets, carriages, mounts, bed.

---

## E10-specific — must match exactly

| Item | Spec | Why it matters |
|---|---|---|
| Heated bed | **220 × 270 mm, 12 V** | The A8/A6 bed is 220 × 220 and will not cover your Y travel or match the mounts |
| Mainboard | Anet, revision-specific | Multiple revisions shipped; identify before firmware or replacement |
| Display | E10 | |

**Do not buy** anything listed as "for Anet A8 / A6" that is structural or
bed-related. The 220 × 220 bed is the most common trap.

---

## Confirmed specs (from the manual)

- Build volume **220 × 270 × 300 mm**
- Nozzle **max 260 °C**, hot bed **max 100 °C** — PETG at 235/70 is well inside
- Nozzle 0.4 mm, filament 1.75 mm
- Offline printing via SD card; the printer reads **G-code only**
- Anet lists PLA/ABS only, but the temperature range covers PETG fine

---

## Firmware and mainboard — AS FOUND

**Mainboard: ANET3D V1-5** (silkscreened on the board edge). ATmega1284P in
TQFP-44, 16 MHz, **128 KB flash / 16 KB RAM**. Builds under PlatformIO as
`sanguino_atmega1284p`. There is a 6-pin ICSP header if the bootloader ever
needs replacing, but V1.x boards normally flash over USB.

### RESOLVED — reflashed to Marlin 2.1.2.8

**Firmware as found was `ANET2.0.0`, compiled Jul 5 2017**, from a 2016 Marlin
fork. Its entire `M115` response was:

```
ANET; http://www.anet3d.com
```

A proper Marlin reports `FIRMWARE_NAME`, `PROTOCOL_VERSION` and a capability
list. That build had the reporting stripped, so thermal runaway protection could
not be confirmed from software — and Anet's firmware of that era is widely
documented as shipping with `THERMAL_PROTECTION_HOTEND` and
`THERMAL_PROTECTION_BED` disabled. Without them, a thermistor that works loose
from the heater block reads cold and the firmware applies full power
indefinitely. On a machine that was dropped, with a bed pigtail rewired by hand,
that was not a theoretical concern.

**Now running Marlin 2.1.2.8**, built from `config/examples/Anet/E10` in
Configurations `release-2.1.2.8`. Confirmed by `M115`:

```
FIRMWARE_NAME:Marlin 2.1.2.8
Cap:THERMAL_PROTECTION:1
Cap:EMERGENCY_PARSER:1
Cap:EEPROM:1
```

`EMERGENCY_PARSER` is a second real gain: `M112` is now parsed on arrival rather
than queuing behind buffered moves, so an emergency stop actually stops.

Build for reference — fits without trimming any features:

```
env:   sanguino1284p          (NOT sanguino_atmega1284p, that is the board name)
RAM:   29.9%  4900 / 16384
Flash: 94.2%  119638 / 126976
```

**Rebuilding after a config edit** — run from the folder holding
`platformio.ini`, which is the *parent* of the `Marlin` source folder:

```
cd C:\dw\Marlin\Marlin-2.1.2.8
pio run -e sanguino1284p
```

Running this one level down in `...\Marlin-2.1.2.8\Marlin` gives
`NotPlatformIOProjectError`. That folder holds `Configuration.h`, not the
project file.

The hex lands at `.pio\build\sanguino1284p\firmware.hex`. Feed that to the
OctoPrint updater below — do **not** use `-t upload`, since flashing goes
through the Pi, not this PC.

Flashed from the Pi with OctoPrint's **Firmware Updater** plugin: avrdude at
`/usr/bin/avrdude`, MCU `atmega1284p`, programmer `arduino`, **57600 baud**. No
ISP programmer needed; the stock bootloader accepted it over USB.

**`BAUDRATE` is now 250000** — OctoPrint's serial setting must match, or the
printer appears dead when it is fine.

`Cap:HOST_ACTION_COMMANDS:0` makes OctoPrint show a warning at connect. It is
informational. Enabling it costs flash and buys little without a filament runout
sensor; revisit only if a runout sensor is ever fitted.

### Stock settings — restore point before reflashing

Captured with `M503`. Reflashing wipes EEPROM, so these are the starting values.

```
M92  X80.00 Y80.00 Z400.00 E95.00      steps per mm
M203 X400.00 Y400.00 Z4.00 E25.00      max feedrates (mm/s)
M201 X9000 Y5000 Z50 E10000            max acceleration
M204 S500.00 T1000.00                  print / retract acceleration
M205 S0.00 T0.00 B20000 X10.00 Z0.30 E10.00
M206 X0.00 Y0.00 Z0.00                 home offset
M301 P22.20 I1.08 D114.00              hotend PID
```

**X80 / Y80 / Z400 are correct** for GT2 20-tooth pulleys and a T8x8 lead screw
at 1/16 microstepping. Leave them alone.

**Two of these are known-bad and must be redone after reflashing:**

| Value | Why it is wrong |
|---|---|
| `E95.00` | Anet's stock figure, never verified on this machine, and the extruder has been apart since. Calibrate with the 120 mm mark / `G1 E100 F100` method |
| `M301 P22.20 I1.08 D114.00` | Marlin's *default* PID, not a tuning. The hotend has since been replaced with a different MK8 kit, so these describe a heater that is no longer fitted. Re-tune with `M303 E0 S210 C8` |

Untuned PID means the nozzle temperature swings around its setpoint, and
temperature swings show up directly as inconsistent extrusion. Worth doing even
before chasing dimensional accuracy.

There is no `M304` in the dump, so the bed runs bang-bang rather than PID. Normal
for this firmware, and fine.

### Calibrated values — MEASURED, restore these after any M502

An `M502` (or a future reflash) resets everything below to Marlin defaults.
These were measured on this machine and are the values to put back.

```
M92  E98.70                             extruder steps per mm
M301 P13.80 I0.74 D64.75                hotend PID, tuned at 240 C with 40% fan
M500
```

**E-steps: 98.70.** Anet's stock figure was 95 — about 4% low, which does not
sound like much until you notice that 4% extra plastic in every wall is exactly
what closes a 1.5 mm belt slot and splits a nut pocket. Measured by marking the
filament at 120 mm, `M83` + `G1 E100 F100`, and measuring the remainder; verified
by repeating and landing dead on 20 mm.

> **Extrude at the temperature the loaded filament actually wants.** Three
> attempts at this were wasted running PETG at 200 C. It is 35-40 C below where
> PETG flows, so the extruder fights it and under-delivers, and no two runs
> agree. Heat to 240 for PETG before measuring anything.

**PID: `P13.80 I0.74 D64.75`.** Roughly 40% lower on every term than Marlin's
`P22.20 I1.08 D114.00` defaults, because those describe a heater that is no
longer fitted -- the original hotend was replaced with an MK8 kit of different
thermal mass. Running the old constants meant overshoot and oscillation around
the setpoint, and temperature swings show up directly as inconsistent extrusion.

Tuned with `M303 E0 S240 C8 U1` at 40% part cooling fan, so the values are valid
under actual printing conditions rather than in still air.

### Y axis direction — `INVERT_Y_DIR false`

```c
// Marlin/Configuration.h
#define INVERT_Y_DIR false   // stock value on this build was true
```

This is a **source** change, not EEPROM, so it survives `M502` but is lost if the
config is ever re-downloaded fresh. Set it again after any clean Marlin pull.

**The symptom that led here.** Homing drove the bed toward the front of the
machine, never reached the switch, and ended in `echo:Homing Failed` /
`Error:Printer halted. kill() called!`. Before that -- while the Y switch was
still improvised at the *front* of the frame -- homing did succeed, but Y=0 was
landing with the bed forward and the nozzle over the **back** edge of the bed.
Every print came out mirrored front-to-back. The complaint at the time was that
"the printer thinks the bed front is the back," which was exactly correct.

**Why it changed.** Relocating the Y endstop to the rear of the frame was the
right repair. It just left `INVERT_Y_DIR` matching the old, wrong switch
position. Nothing was wrong with the belts, the motor, or the wiring.

**The test that settles Y orientation, and the one to use first.** Push the bed
by hand and read the switch at a *known* end of travel:

```
M119
```

- Bed shoved fully **back**, `y_min: TRIGGERED` -> switch is on the correct end.
  Y=0 belongs where the bed is fully back and the nozzle sits over the bed's
  front edge. If homing runs the other way, the fix is `INVERT_Y_DIR`.
- Bed shoved fully back, `y_min: open` (trips coming forward instead) -> the
  switch is on the wrong end. Move the switch. Flipping `INVERT_Y_DIR` in this
  case homes fine and silently mirrors every print.

Pressing the switch by hand without noting *which end of travel you are at*
proves the switch works and nothing else. That distinction cost several rounds
here.

**Confirmation after flashing**, no filament needed:

```
G28
G1 X110 Y135 F3000
```

Nozzle lands dead center of the bed. Hanging off the back edge means still
mirrored.

> A closed-loop toothed belt **cannot** reverse an axis. The teeth face inward
> the whole way round, so there is exactly one geometry and motor rotation maps
> to carriage direction by construction. A belt swap is never the cause of a
> reversed axis -- do not go looking there.

**Re-tram after this change.** The bed reference moved to the opposite end of
travel, so previously set corner heights are now on the wrong corners. Any
first-layer defect diagnosed before the fix was also mapped to the wrong
physical location -- the "globs on the far left" observation predates this and
should be re-observed, not trusted.

### X carriage — the heatsink bolts had nothing to thread into

The printed X carriage (Nystao's E10/E12 design) has through holes for the
hotend heatsink but **no nut traps behind them**, so the bolts free-spun and the
heatsink was never actually clamped. The whole hotend could be wobbled by hand.

**Fixed by adding nuts on the back face**, captive so they cannot spin.

Why it matters more than it sounds: that plate is what holds the nozzle
position. Anything loose there goes straight into every printed dimension, and a
nozzle that can deflect will dig into the part instead of gliding over it —
which is enough resistance to stall an axis and skip belt teeth.

**Suspected cause of a skipped-belt print failure** during the first coupon
attempt: the print walked sideways mid-job and ended with the head out at the
bed edge. Initially misdiagnosed as the gcode being sliced against the old
220 mm bed width — but the coupon plates are only 100 x 76 and 80 x 52 mm, so
nothing in the model could reach the edge. The offset was the *result* of a
skip, not the cause of one.

> A printed part that gets screwed into needs nut traps or heat-set inserts.
> Screwing into bare PETG holds for a few cycles at best, and a fastener that
> was never tight looks exactly like a part that has come loose.

**If nut traps are not practical**, M3 heat-set brass inserts are the proper
alternative: open the hole to ~4.0 mm (melt it out with the iron rather than
drilling, which grabs and splits PETG) and press the insert in at about 250 C.

**After any work on this plate, re-check Z.** Remounting the heatsink moves the
nozzle tip relative to the carriage, and a shift there reads as a bed problem.

### Bed surface — textured PEI spring steel, and the X offset it forced

Original glued-on surface stripped; magnetic base bonded to the bare aluminium;
270 x 200 double-sided textured PEI sheet fitted. Stack is **1.9 mm** (1.20
magnet + 0.40 steel + 0.15 PEI each face), so the Z endstop was raised to match.

The sheet is 200 mm wide on a 220 mm plate, so it cannot be centred exactly —
it sits roughly 10 mm in from the left and 8.85 mm from the right. Rather than
remember to keep parts inboard, the coordinate system was moved so the slicer
physically cannot place a part off the sheet:

```c
#define X_MIN_POS  -10     // endstop is 10 mm left of the sheet's edge
#define X_BED_SIZE 196     // usable width, both ends land ON the sheet
```

Cura's machine width must match at **196**. Depth stays 270 — the sheet covers
front to rear.

**Measured, not assumed.** After flashing, `G28` reports `X:-10.00 Y:-5.00`,
and jogging to the extremes lands:

| Command | Lands |
|---|---|
| `G1 X0 Y135` | ~1.85 mm inside the sheet's left edge |
| `G1 X196 Y135` | ~2 mm inside the right edge |

The first attempt used `X_BED_SIZE 200` and overshot the right edge by 1.5 mm —
onto bare plate, where PETG does not stick. Deriving the number from the sheet's
nominal width was wrong; jogging to the limit and measuring was right.

> Use the textured (powder-coated) face for PETG at 70–80 C bed, no glue. The
> smooth amber film side needs glue with PETG to avoid tearing the film, per the
> manufacturer's own dual-side table. Demold only at room temperature.

### Bed levelling knobs — printed, `bed-knob.scad`

One stock knob was missing and the corner was being adjusted with a bare nut,
which makes a controlled quarter-turn impossible. Replaced with four printed
knobs from `enclosure/bed-knob.scad`.

```
16.0 mm  across the lobes   (matches the stock knob)
18.0 mm  base flange
 6.0 mm  body height        (7.2 mm overall with the flange)
 3.4 mm  through hole       (M3 screw -- the bed bolts are M3, NOT M4)
 5.7 mm  nut pocket AF      (M3 nut, 5.5 nominal + clearance)
 5.2 mm  nut pocket depth   (TWO stacked M3 nuts, 2.4 mm each)
```

**Two nuts per knob, not one.** A single M3 nut is 2.4 mm thick, and that was
the failure on the earlier knobs — too little thread engagement and too little
area resisting spin, so the nut stripped out of the pocket. Stacking two
doubles both and costs nothing in height, because the pocket sits in material
that was solid anyway. Seat the first nut flat, then align the second one's
flats to it; misaligned flats jam and split the pocket.

> **The bed levelling bolts on this machine are M3.** Most published knobs and
> every off-the-shelf upgrade kit are M4, which is part of why nothing bought
> would have fitted.

Two things that make this better than the designs found online:

- **The base flange.** Without a fixed visual reference you cannot tell a
  quarter turn from a half turn while reaching under a hot bed. Most published
  knobs omit it.
- **Sized to this machine.** Off-the-shelf Creality knobs are 22–25 mm and the
  E10's screws sit close to the bed corners, so a large knob overhangs the plate
  and risks fouling the frame at the extremes of Y travel.

> **Do not scale the STL in the slicer to change the size.** Scaling shrinks the
> nut pocket along with everything else and the nut stops fitting. Change the
> parameter at the top of the `.scad` and re-export.

**Print all four.** One new knob against three old ones gives every corner a
different feel, which makes levelling harder rather than easier.

PETG is fine here — the knob sits below the plate on the end of a screw, well
cooler than the 75 C bed. It would not survive ABS bed temperatures.

### OPEN — endstop switches and a proper carriage actuator

**Deferred until the parts arrive. Do the whole job in one session.**

Ordered: Gikfun 20-pack, 3-pin long hinge lever microswitches, ~$7. The levers
come off, and underneath is the switch's own plunger.

**Plungers, not levers.** A plunger trips at a fixed depth regardless of where
it is touched; a lever's trigger point depends on where along the arm contact
lands, and the arm flexes. On Z that difference *is* first-layer height. The
trade is overtravel — a plunger has almost no give once tripped — but this
machine has not overshot since it was calibrated, so the accuracy is worth more
than the protection.

**The X carriage actuator needs designing properly.** It is currently an M3 nut
slid into a slot. That works until it moves, and when it moves the origin moves
with it, silently, mid-batch. What the replacement needs:

| | Why |
|---|---|
| A flat face, not an edge | The plunger must be struck squarely and centrally. A nut contacts at whatever angle it is sitting, which is a repeatability error no calibration removes |
| Bolted or T-nutted, not wedged | Anything friction-held creeps |
| Slotted for setup, then tightened | Set the origin once and it stays |

**Everything here moves the origin.** X or Y shifts where prints land on the
sheet; Z changes first-layer height. So: all three switches at once, new
actuators, then re-home, re-check the sheet edges against `G1 X0` / `G1 X196`,
and re-level. Not partway through a batch of cases.

> Design these rather than downloading them. The published E10 parts have
> consistently needed modifying to fit this machine anyway — the X carriage, the
> tensioner, the rod holder — and a part built around measured dimensions fits
> first time.

### Order of work

Reflash **first**, then calibrate once. E-steps and PID both live in EEPROM and
both get wiped, so calibrating before the reflash is wasted effort.

1. ~~Flash Marlin 2.x~~ **done** — 2.1.2.8, fits without trimming
2. ~~Confirm `M115` reports thermal protection~~ **done**
3. ~~`M502` / `M500` for a clean EEPROM~~ **done**
4. ~~Calibrate E-steps~~ **done** — 98.70
5. ~~Tune hotend PID~~ **done** — 13.80 / 0.74 / 64.75
6. Re-tram, then the PETG calibration cube ← **next**

Homing was the one hiccup: `G28 X` failed and halted the printer. `M119` showed
correct polarity on all three axes, so it was mechanical — the improvised endstop
mount was not holding the switch where the carriage could reach it. Worth
remembering that `M119` distinguishes a wiring or polarity problem from a
mounting one in about ten seconds.

---

## Slicer profiles — saved in Cura as "E10 Parts"

Both verified on this machine after the hotend replacement. PETG is the one to
use for anything that goes on a machine; PLA is for test prints and jigs.

| Setting | PLA | PETG |
|---|---|---|
| Nozzle | 210–215 °C | 235–240 °C |
| Bed | 60 °C | 70–80 °C |
| Print speed | 40 mm/s | 30–35 mm/s |
| Outer wall speed | 30 mm/s | 25 mm/s |
| First layer speed | 20 mm/s | 20 mm/s |
| Fan | 50–70 % | 30–50 % |
| Retraction | — | **6.5 mm** @ 25 mm/s |
| Layer height | 0.2 mm | 0.2 mm |
| Walls | 4 | 4 |
| Infill | 30 % gyroid | 30 % gyroid |
| Top/bottom layers | 5 | 5 |
| Initial layer horizontal expansion | −0.2 mm | −0.2 mm |
| Brim distance | 0.1 mm | 0.1 mm |

### Supports, when a part needs them

PETG welds to itself, so supports printed in it fuse to the part far harder than
PLA supports do. Left at Cura's defaults they have to be cut off rather than
peeled, and they mar the surface underneath.

| Setting | Value | Why |
|---|---|---|
| Support Placement | **Touching Buildplate** | "Everywhere" builds supports on the part itself — the worst ones to remove |
| Support Overhang Angle | **55–60°** | At 50° it supports overhangs that PETG bridges fine unaided |
| Support Z Distance | **0.3 mm** | The vertical gap. The single biggest factor in whether supports snap or tear |
| Support Interface | **off** | The dense layer right under the part. Nicer finish, welds hardest |
| Support Density | **10–15 %** | |
| Support Pattern | **Zig Zag** | One continuous line, so it peels off whole instead of shattering into stuck fragments |

Most of these live behind Cura's setting-visibility filter. Preferences →
Configure Cura → Settings → **Expert** or **All**, or the icon beside the search
box in the Print Settings panel.

**Better still, reorient the part.** Supports you never print are supports you
never remove. Check Cura's preview before accepting a model's recommendation to
enable them — many parts that "need support" simply need turning over.

### The 240 °C ceiling is not a preference

This hotend has a **PTFE liner running down to the nozzle**. PTFE begins
degrading around 240 °C: it off-gasses, and the liner deforms and shrinks back
from the nozzle, leaving a gap that fills with melt and carbonises. That is a
description of the clog this machine arrived with.

So 240 °C is a hard ceiling, not a suggestion, and it is a property of the
hotend rather than the filament. An all-metal hot end would lift it — but would
also be unsuitable for PLA, which is most of what gets printed here. The manual
quotes a 260 °C nozzle maximum; ignore it, that figure is about the heater and
thermistor, not the liner they sit next to.

### Why PETG for anything mounted on a machine

**A dryer cabinet gets warm.** PLA's glass transition is around 60 °C and the
upper panels of a running dryer can approach that. A PLA enclosure does not melt
— it creeps, slowly, under the load of its own magnets, and the failure looks
like a mounting problem rather than a material one.

PETG holds to roughly 80 °C, is tougher, and survives vibration fatigue better.
The same reasoning applies to the printer's own replacement brackets: the parts
that failed on this machine were PLA sitting next to the hotend.

### Notes that cost time to learn

**Walls beat infill.** 2 walls → 4 does more for strength than 20 % → 50 %
infill, for less material and less time. Above ~50 % infill the returns are
negligible, and 100 % is often worse — trapped stress and over-extrusion.

**Orientation beats both.** Printed parts are weakest between layers, and a
part under load almost always fails along a layer line. Lay the case flat on
its largest face so the layers stack across the direction of least stress.

**Cooling fights layer adhesion.** Full fan gives a nicer surface and a weaker
part. For functional pieces, back it off. This matters much more for PETG than
PLA.

**PETG bonds to this bed's gold film far too well** — see the bed note above.
Glue stick as a *release* agent, and less first-layer squish than PLA.

**A gappy top surface is not a top-layer-count problem** once you are at 5. It
is under-extrusion, and the fix is E-steps calibration, not more layers.

**This is a BOWDEN machine.** The filament travels a long PTFE tube between the
extruder and the nozzle, so retraction has to be far longer than the 1-2 mm a
direct-drive printer uses. 5-7 mm is the normal range and **6.5 mm** is what
works here. Most retraction advice online is written for direct-drive printers;
following it on this machine leaves you stringing badly and puzzled.

---

## Where to buy

- **eBay** — anything E10-specific. Discontinued machine, so parted-out units
  are the main supply. Message the seller to confirm the model.
- **Amazon** — commodity parts. Costs more, arrives in days, easy returns.
- **AliExpress / Banggood** — cheapest, 2–4 weeks. For stocking spares, not for
  fixing something now.
- **shop.anet3d.com** — genuine parts, different domain from the main site that
  returned 403. Worth a look, not worth depending on.
