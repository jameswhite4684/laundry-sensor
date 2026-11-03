# Fit-check coupons

Two small test plates. Not an enclosure — the enclosure cannot be designed until
these come back with numbers on them.

## Why bother, when the box could just be printed

Because a printed enclosure has its standoffs printed *in*. A nylon standoff can
be nudged half a millimetre while the epoxy is still wet; a printed boss cannot
be moved at all. If the Feather's mounting-hole spacing is off by half a
millimetre, the box is landfill, and you find out three hours into the print.

These two plates cost about twenty minutes and a few grams. They answer the five
questions the box design depends on, and they answer them cheaply enough to be
wrong.

## Print settings

**PETG. Not PLA.** PLA softens around 60 °C and a dryer panel will exceed that —
a PLA mount creeps and walks down the machine over a summer. This applies to the
coupons as well, not just the finished box: tolerances measured in a material you
cannot ship are not measurements, they are trivia.

| Setting | Value | Why |
|---|---|---|
| Material | PETG | see above |
| Layer height | 0.2 mm | 0.28 will round the pocket corners enough to skew the fit results |
| Perimeters | 3 | the bosses take a screw; 2 walls will split |
| Infill | 30 % | it only has to be representative |
| Supports | **none** | nothing here overhangs. If the slicer wants supports, something is wrong — say so before printing |
| Brim | optional | plate 2 is wide and thin |

Print **flat on the bed as modelled**. Do not rotate the plates: the bosses are
designed to be loaded along the print's Z axis and turning them on their side
changes the answer to question 2 completely.

## Generating the STLs

macOS / Linux (bash, zsh):

```
openscad -o plate1.stl -D 'mode="plate1"' gauges.scad
openscad -o plate2.stl -D 'mode="plate2"' gauges.scad
```

Windows (PowerShell): the command above does **not** work as typed. PowerShell
strips the inner double quotes before they reach `openscad.exe`, so
`-D 'mode="plate1"'` silently arrives as `-D mode=plate1` — a reference to an
unknown bare variable, not the string `"plate1"`. OpenSCAD prints only a buried
`WARNING: Ignoring unknown variable "plate1"` and falls back to the last branch,
so a command that looks like it built one plate quietly builds both. Escape the
inner quotes with a backslash instead:

```
openscad.com -o plate1.stl -D 'mode=\"plate1\"' gauges.scad
openscad.com -o plate2.stl -D 'mode=\"plate2\"' gauges.scad
```

Or open the `.scad` file in the OpenSCAD GUI (free, all platforms) and change
the `mode` variable at the top — this sidesteps the quoting issue entirely.
`mode = "coupons"` lays the plates out side by side for a single print.

If 4 mm embossed text comes out as a smear on your friend's printer, set
`labels = false` and print again — the plates work fine unlabelled, you just have
to keep track of which pocket is which. They are ordered widest clearance at the
bottom.

## What each feature is asking

### Plate 1

**1 — Pin gauge (four cyan pins).** Drop the Feather over the pins. Does it seat
flat on all four?

This is the important one. The hole spacing is currently an *inference*, not a
citation: the Feather PCB size (2.0″ × 0.9″) is a published standard, but
Adafruit gives the authoritative hole spacing only inside the fab-print **image**
on the downloads page, dimensioned in inches, and it could not be read
mechanically. The assumed 1.8″ × 0.7″ is the conventional Feather pattern, and it
gets some corroboration from the arithmetic: it puts the holes 2.54 mm in from
each end — exactly 0.1″ — and 2.56 mm in from each side. That 2.56 is off only
because 22.9 is itself a rounded 0.9″; use the unrounded 22.86 and both insets
land on 0.1″ exactly. Two inch-based figures converging on the same round number
is unlikely to be coincidence. But it is still an inference, and it is the one
number that would waste a whole print.

The raised rectangle around the pins is the nominal PCB outline. If the board
seats on all four pins but overhangs that rectangle unevenly, the pattern is
*offset* rather than mis-spaced — a different problem with a different fix, and
one you cannot see without something to compare the edges against.

**2 — Boss test (four navy posts, 10 mm).** These are the real mount at the real
height. 10 mm is what the height stack in `ENCLOSURE.md` settled on: 12 mm leaves
about 1 mm under the battery and 15 mm does not fit.

Each boss has a **different pilot diameter** — 2.0, 2.1, 2.2, 2.3 mm, embossed
beside it. Pilot size does not affect whether the board seats, so varying it
costs nothing and answers "what pilot holds an M2.5 self-tapper in PETG" in one
print instead of four. Run a screw into each. Then **back them all out and run
them in a second time**, because you will open this enclosure again and the
failure mode that matters is stripping on reinsertion, not on the first go.

The pilots go right through the plate here so you can see thread engagement. In
the real box they will be blind — a screw tip breaking through the floor would
reintroduce exactly the air gap that putting the magnets inside was meant to
eliminate.

**Ruler.** 2 mm ticks, taller every 10 mm. Only useful if something has gone
wrong and you want to describe the error over a message. Calipers are better if
you have them.

### Plate 2

**3 — Magnet pockets.** Three stubs, 25 mm long, at +0.1, +0.2 and +0.4 mm on the
10 mm bar width. Slide a bar into each. You are looking for the loosest one that
still needs a deliberate push — that is the press fit, and which of the three it
turns out to be is a property of the printer, not of the design.

The pockets leave **1 mm of floor** between magnet and appliance panel. This is a
real gain that is only available on a printed part: the shear analysis in
`ENCLOSURE.md` derated a 1360 g bar to roughly 550 g through 2 mm of ABS, and
holding force falls off steeply with gap, so halving it recovers a good part of
that. Not zero, though — an exposed magnet marks a painted panel and there would
be nothing retaining the bar.

**4 — LIS3DH pocket.** 0.4 mm total clearance, 1 mm deep — a locating rim, not a
well. The breakout dimensions in `ENCLOSURE.md` are marked "approximate", so this
is as much a check on that figure as on the printer.

**5 — Tolerance ladder.** Seven holes, 2.0 to 3.2 mm in 0.2 steps, plus a
20 × 10 × 2 mm block that exists only to be measured.

This is the one people skip and then blame the model for. Printers put holes
undersize and outside dimensions oversize, by an amount specific to the machine
and the filament. Measure it once and every dimension in the real enclosure can
be corrected before it is printed instead of after.

## What to send back

Nine numbers and two yes/no answers. With these the box can be dimensioned
properly; without them it is guesswork wearing a CAD file.

```
PIN GAUGE
  Board seats flat on all four pins?        yes / no
  If no, measured hole centres:             ____ mm long axis, ____ mm short axis
  Board sits square within the outline?     yes / no

BOSSES
  Smallest pilot that took a screw
    without splitting:                      ____ mm
  Largest pilot that still gripped
    on the SECOND insertion:                ____ mm
  Measured boss height:                     ____ mm   (nominal 10.00)

MAGNETS
  Best press fit:                           +0.1 / +0.2 / +0.4

LIS3DH
  Breakout drops into the pocket?           yes / no
  Actual breakout size:                     ____ x ____ mm  (assumed 26.0 x 18.0)

LADDER
  Smallest hole an M2.5 screw passes:       ____ mm   (tells us hole shrinkage)
  Reference block measured:                 ____ x ____ mm  (nominal 20.00 x 10.00)

PRINTER
  Material actually used:                   ____________
  Largest part it can print (bed size):     ____ x ____ x ____ mm
```

Bed size matters because the finished box wants to be around 100 mm long rather
than 82 — printing it is what makes the USB-port-versus-antenna clash go away,
since there is no longer an off-the-shelf length to design around.

## Checking the model

```
python3 check_coupon.py --svg
```

This parses the constants back out of `gauges.scad` (set as `SCAD` in
`check_coupon.py`) — it does
not keep its own copy, which would drift the first time a dimension changed —
and asserts the layout arithmetic: nothing off the plate, nothing overlapping,
no wall below 1 mm, the magnet pocket leaving the floor thickness it claims,
the pin smaller than the hole it gauges. It also writes `coupon-plan.svg`, a
plan view.

> **The filename is stable now.** This used to be a moving checkpoint — a new
> `.scad` per revision, each with a name describing the change — and the `SCAD`
> constant had to be bumped every time or the checker silently validated the
> previous version. It stopped being bumped, and by 18 Sep 2026 it pointed at
> `measured-magnet-bars.scad`, a file that no longer existed. Four dead names
> were still referenced across these docs.
>
> The coupons now live at `gauges.scad` and are edited in place. Do not
> reintroduce per-revision filenames.

**What it does not check: whether the mesh is valid, printable, or good
looking.** There is no CAD kernel in the environment this was written in, so the
solid has never been rendered or inspected. Open it in OpenSCAD and look at it
before sending it to a printer.
