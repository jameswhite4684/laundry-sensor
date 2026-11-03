# enclosure/ — working rules

Parts for the drumwise laundry sensor, plus the printer that makes them.

## What is in here

| File | What it is |
|---|---|
| `dw-case.scad` | **The design.** Bottom, lid and blanking plug, selected by `part`. Everything else is supporting cast. |
| `export-batch.ps1` | Exports lid + bottom STLs for a range of `unit_id`s without editing the .scad |
| `gauges.scad` | **Everything that measures**, selected by `mode`: `pilot` and `insert` boss ladders (live — re-run for any new fastener), `plate1`/`plate2`/`coupons` fit-check plates (archived, their five questions answered — see `ENCLOSURE.md`) |
| `check_coupon.py` | Parses the coupon constants back out of `gauges.scad` and asserts the layout arithmetic. It reads only the text **above the first `module`**, so constants must stay in that region |
| `bed-knob.scad`, `sheet-scraper.scad`, `bed-*-clamp.scad` | Anet E10 maintenance parts, not product |
| `E10-PARTS.md` | Printer repairs, upgrades and open items |

Product documentation lives at the **repo root**: `ENCLOSURE.md` (geometry and
every measured tolerance), `CABLES.md` (internal cable lengths), `UNITS.md` (unit
ID → MAC register), `PARTS.md`.

## Edit .scad files IN PLACE

**This folder previously ran under a checkpoint convention that forbade
modifying a .scad file and required a new, differently-named copy per revision.
That rule is retired. Do not reintroduce it.**

It produced four abandoned copies of the coupon file, and every document that
referenced one — including `check_coupon.py`, which silently pointed at a file
that no longer existed and had stopped validating anything. The version history
it was protecting is not worth a folder where no filename can be trusted.

One part, one file, edited in place.

## Write the reasoning into the file, not just the number

This is the strongest convention here and the reason `dw-case.scad` is mostly
comments. Every parameter that cost a failed print carries the story of why it
is what it is — what was tried, what it measured, what breaks if you change it.

Concretely:

- A number that was **measured** says so, with the date and what measured it.
  Calipered values beat invoiced ones and the file should say which it holds.
- A value that has a **hard ceiling** names the ceiling and what it collides
  with. `lip_h_end` cannot exceed 3.0 without the lip going through the USB jack;
  the file says so at the parameter, not in a doc someone will not open.
- **Coupled parameters say what they are coupled to.** `hook_proj`, `hook_h` and
  `clip_h` move together or the barb stops printing. Changing one in isolation is
  the failure mode, so the coupling is written where someone would change it.
- A decision that **looks wrong but is right** gets a `DO NOT "FIX" IT` block
  with the evidence. The recessed USB jack is the example — it reads as an
  oversight in the render and is doing structural work.

## Tolerance is not one number

The single most expensive lesson in this project, relearned three times:

```
round through-holes      ~0.40 under nominal
small blind holes        ~0.25 under
rectangular pockets      ~0.50 under
external features        ~0.59 OVER, per side
```

Applying a compensation measured on one feature type to a different one cost
three 3½-hour prints on the boss pilot alone. A 1½-hour dedicated gauge answered
it outright. **When a fit is uncertain, print a gauge, not a part.**

Corollary: one tolerance number cannot serve two features made differently. The
blanking plug needed `plug_fit_w` and `plug_fit_h` split, because the aperture's
top edge is a bridge and sags while its sides do not.

## Both halves of a joint are one feature

Snap bump and groove, lid lip and rim rebate — each pair lives in two modules and
must be changed together. Both of this project's late-stage bugs were a change
made to one half only. **Render `part = "both"` before believing a joint works.**

## Print orientation is load-bearing on the geometry

The lid prints **ceiling-down**, the bottom **floor-down**. Overhang arguments
throughout `dw-case.scad` assume it. Flip the lid for a nicer top surface and
every barb and lip step becomes an unsupported ledge.

## Verify against the physical part, not the render

Repeatedly, a confident geometric argument has been overturned by someone
plugging a cable in. The render is evidence; a printed part is proof. Before
proposing a change that touches a validated dimension, ask whether an existing
printed unit already answers the question.

### And assess a fit CONSTRAINED, not loose

A part resting in its pocket tells you almost nothing. Screw it down, clip it
shut, plug the cable in — *then* judge it. Three separate false alarms in one
build came from reading a free-floating part:

| Looked wrong | Actually |
|---|---|
| USB jack "too recessed" in the render | three different cables seated fine, and the recess is doing structural work |
| Sensor pocket "much more wiggle room" at 240 °C | pockets are biased loose on purpose — everything in there is bonded |
| "Feather sits further back" | screwed down it sat correctly and USB plugged in fine |

Each of those nearly triggered a geometry change to a validated dimension. None
of them needed one. **The constrained state is the only one that counts**,
because it is the only one the finished device is ever in.
