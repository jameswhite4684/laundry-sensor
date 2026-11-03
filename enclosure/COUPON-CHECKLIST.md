# Coupon print & measurement checklist

One print, five answers. Work through it with calipers and a pencil; the numbers
you write here are the ones that go back into the `.scad`.

Every value below is read from the active coupon model. If you change a constant
there, re-run `python3 check_coupon.py` — it re-parses the `.scad` and re-verifies
the layout arithmetic, so a change that breaks a clearance gets caught before it
gets printed.

---

## Before you print

**PETG. Not PLA.** PLA softens around 60 °C and a dryer panel will exceed that.
This applies to the coupons themselves, not just the enclosure — tolerances
measured in a material you cannot use are not tolerances.

- Both plates lie flat, printed face up. No supports needed.
- **Do not scale, and do not "fit to plate".** The entire purpose of plate 2 is
  to measure this printer's dimensional error. Any scaling destroys that.
- Same nozzle, filament, layer height and flow you intend to use for the real
  enclosure. A coupon printed with different settings answers someone else's
  question.

### Slicing

You want **both plates in one print**, which is the model's default, so no `-D`
argument is needed at all:

```powershell
cd C:\dw\laundry-sensor\enclosure
openscad.com -o coupons.stl gauges.scad
```

Expect ~14k vertices and Genus 10. If you get Genus 4 you have exported one
plate only. (`gauges.scad` always mirrors the current checkpoint; the checkpoint
files themselves get renamed on every revision.)

---

## Plate 1 — does the board mount?

### Q1. Is the Feather hole spacing really 45.72 × 17.78 mm?

This is the assumption the whole enclosure rests on, and it is an *inference*,
not a datasheet figure. Drop the Feather over the four pins.

- [ ] Board drops over all four pins without forcing
- [ ] Board sits flat — no rocking, no corner lifted

| Measure | Nominal | Yours |
|---|---|---|
| Pin centres, long axis | 45.72 mm | |
| Pin centres, short axis | 17.78 mm | |

**If it does not fit:** do not force it. Read the mismatch off the printed ruler
between the two clusters (2 mm ticks, taller every 10 mm) and record the error
rather than just "it failed". Update `feather_hole_dx` / `feather_hole_dy`.

Also check the PCB outline witness lines around the pins. If the board seats on
all four pins but overhangs those lines unevenly, the pattern is **offset**, not
mis-spaced — a different correction entirely, and invisible without them.

### Q2. What pilot diameter holds an M2.5 self-tapper in PETG?

Four bosses, four pilots, labelled beside each. Drive a screw into each.

| Pilot | Result — split / stripped / holds firm | Notes |
|---|---|---|
| 2.0 mm | | |
| 2.1 mm | | |
| 2.2 mm | | |
| 2.3 mm | | |

- [ ] Backed each screw out and re-driven it **at least twice**

That second insertion matters: you will open this enclosure again, and a pilot
that strips on re-entry is useless even if it felt perfect the first time. Pick
the largest diameter that still holds firm on the second pass, and set
`boss_pilots` in the real design to it.

> On the coupon these pilots go all the way through, so you can see how far the
> screw engaged and whether the boss split. **In the enclosure the pilot must be
> blind** — the floor is the face that touches the appliance, and a screw tip
> breaking through reintroduces the air gap the internal magnets exist to remove.

---

## Plate 2 — does everything else fit?

### Q3. What press-fit clearance does this printer need?

Three magnet pocket stubs, labelled with their clearance. Slide a 60 × 10 × 3 mm
bar partway into each.

| Clearance | Result — won't enter / firm press / slides out | Chosen |
|---|---|---|
| +0.1 mm | | |
| +0.2 mm | | |
| +0.4 mm | | |

You want the tightest one that goes in with firm thumb pressure and stays.
Record it as `mag_clearance` for the enclosure.

### Q4. Does the LIS3DH drop into a nominal pocket?

- [ ] Breakout sits in the pocket without forcing
- [ ] It does not rattle

The board size in `ENCLOSURE.md` is marked "approximate", so this is the check
that turns it into a measurement.

| Measure | Assumed | Yours |
|---|---|---|
| LIS3DH board length | 26.0 mm | |
| LIS3DH board width | 18.0 mm | |

### Q5. How far off nominal does this printer actually print?

**This is the one people skip, and then blame the model.** Answer it once and
every later part fits first try.

Measure the plain reference block — it has no function except to be measured —
and the tolerance ladder.

| Measure | Nominal | Yours | Error |
|---|---|---|---|
| Reference block, X | 20.00 mm | | |
| Reference block, Y | 10.00 mm | | |
| Reference block, Z | 2.00 mm | | |

Ladder — find the smallest hole a 2.5 mm pin gauge or drill shank enters cleanly:

| 2.0 | 2.2 | 2.4 | 2.6 | 2.8 | 3.0 | 3.2 |
|---|---|---|---|---|---|---|
| | | | | | | |

Holes print undersize and outside dimensions print oversize; the two errors are
different numbers and you need both.

- **Outside error** = measured block − nominal → mm
- **Hole error** = ladder hole that passes 2.5 mm − 2.5 → mm

---

## Then what

- [ ] Written the corrected constants into the active `.scad`
- [ ] Re-run `python3 check_coupon.py` — layout still OK, no clearance broken
- [ ] Created a **new** checkpoint file (never edit an existing `.scad` — see
      `CLAUDE.md`; every file is permanent version history)

**Do not design the enclosure until Q1 and Q5 are answered.** A printed
enclosure has its standoffs printed *in*: if the hole spacing is out by half a
millimetre the whole part is scrap. A nylon standoff can be nudged in wet epoxy;
a printed boss cannot be moved at all. That asymmetry is the entire reason these
coupons exist.
