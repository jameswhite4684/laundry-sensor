# Internal cable lengths

Cut lengths for the four cables inside a drumwise sensor, so six units can be
built with identical harnesses instead of six one-offs trimmed by eye.

Companion to `ENCLOSURE.md` (geometry) and `PARTS.md` (what to buy). All
coordinates below are **case coordinates** as used in
`enclosure/dw-case.scad`: origin at the inside corner of the bottom, z = 0
at the inner floor, +X toward the USB end, +Y away from the connector wall.

---

## The rule that decides every length

> **One cable crosses the joint between the two halves. Three do not.**

That single fact sets the whole harness:

- **Cables living entirely in the bottom** (leak pigtail, accelerometer, INT
  wire) are cut as short as the bend radius allows. Excess wire in a sealed box
  is lint, chafe and RF, and buys nothing.
- **The battery lead crosses from the lid to the bottom.** It has to carry enough
  slack to lift the lid clear and **set it down beside the base** while both are
  still connected. Without that you cannot open the case to work on it — the
  lead becomes a 15 mm tether and the first thing you do on opening it is pull
  on a soldered joint.

Cut length is never the direct distance. It is:

```
cut = routed path + bend allowance + service loop + termination
```

`termination` is strip length plus the wire consumed inside the housing —
about 4 mm per end for XH/PH crimps. Add it per end, not once.

---

## Anchor points

Exact, derived from the model. These do not change unless the case does.

| Anchor | Position (x, y, z) | Notes |
|---|---|---|
| Inner cavity | 74.25 × 49.02 × 16.0 | bottom half |
| XH-3 male, rear face | x 5.70, y 6.95, z 1.50–7.25 | pin row centre z 4.38 |
| Feather PCB | x 22.45–73.25, y 13.08–35.94 | top face z 9.60, underside 8.00 |
| LIS3DH pocket | x 34.85–60.85, y 15.46–33.56 | board z −2.77 to 1.83 |
| LiPo corral (in lid) | x 6.72–67.53, y 9.62–47.92 | lid ceiling z 24.0, cell underside 16.5 |
| Lid cable channel | y 4.70, clips at x 25 and 50 | at the ceiling |

**Three things are NOT in this table and must be measured on your board**, because
they depend on the Feather variant and I have not calipered them:

1. JST-PH battery socket position on the Feather
2. STEMMA QT socket position on the Feather
3. Which header pin the leak signal lands on

Everything marked *provisional* below assumes plausible positions for those.
Measure them once, write them in here, and the provisional marks come off.

---

## A — Leak sensor pigtail

3 × 26 AWG, XH-3 male solder tails to the Feather header. Lives entirely in the
bottom half.

| | |
|---|---|
| Direct, connector to nearest header pin | **20.9 mm** |
| Direct, connector to a mid-board pin | **43.1 mm** |
| Bend + dress | +10 mm |
| Termination, 2 ends | +8 mm |
| **Cut length, nearest pin** | **≈ 40 mm** *(provisional)* |
| **Cut length, mid-board pin** | **≈ 62 mm** *(provisional)* |

The spread is entirely about which GPIO you pick. **Choose the wake pin near the
antenna end of the header and the pigtail halves in length.** That is worth
doing before you cut six of these.

No service loop. The connector is epoxied and the Feather is screwed down —
nothing moves relative to anything, so slack here is pure liability.

> **Check against §2 before committing.** The connector sits at x 5.70, which is
> inside the antenna keepout band in X. The pigtail's first centimetre runs
> through the region the enclosure doc says to keep clear of conductors. It is
> below the board and off to the side, so it may well be fine — but confirm it on
> a unit with RSSI before building five more.

---

## B — Accelerometer, LIS3DH to Feather

JST SH 1.0 4-pin (STEMMA QT). Lives entirely in the bottom half.

> **THIS IS NOT A STOCK QT CABLE IN THE FINISHED BUILD.** The first version of
> this document described it as one, which was wrong.
>
> At the **Feather end**, the **red** conductor is extracted from the connector
> shell and soldered into a **3.3V** header hole. The other three pins stay put,
> so the connector still clicks in and I²C is untouched.
>
> The extraction is the whole point, not tidiness. The QT red line lands on the
> Feather's *switched* rail — the one the second LDO cuts to reach 17 µA sleep.
> Tie the breakout to always-on 3.3 V with the red pin still seated and the two
> rails are shorted, the always-on rail back-feeds the switched one through the
> breakout, and the LDO can no longer cut anything.
>
> This is one of **three interdependent modifications** — INT wire, permanent
> sensor power, LED removal. `PARTS.md` has the full procedure and the reasoning;
> do not treat any of them as optional. Fitting only the INT wire yields a unit
> that reports motion wake as active and never wakes. Fitting the first two
> without removing the breakout's `On` LED takes a 2000 mAh pack from years to
> about two months.
>
> Add the red conductor's run to the 3.3V hole on top of the length below.

Direct distance is **10.1 mm**, and that number is a trap. The LIS3DH sits
*directly underneath* the Feather, so the cable cannot go straight anywhere:

```
rise, LIS3DH top (1.83) to Feather top (9.60)      7.8 mm
LIS3DH long edge to Feather long edge              2.4 mm
clear space under the Feather                      6.2 mm
```

The cable has to exit sideways, clear the board edge, climb ~8 mm and come back
over the top. **Bend radius governs, not distance.** JST SH ribbon does not like
tight turns, and a kinked 1.0 mm pitch ribbon is an intermittent I²C bus — which
will present as a sensor that works on the bench and drops out on a spin cycle.

| Option | Verdict |
|---|---|
| Make one at ~25 mm | **No.** Forces the ribbon into two hard bends back to back. |
| Make one at 35–40 mm | **Yes**, if you are crimping your own. Enough to sweep. |
| Stock 50 mm STEMMA QT | **Also fine.** Coil the excess flat in the 6.2 mm of space under the Feather — do not let it stand up into the lid. |

Given a crimp kit is already in the parts order, **40 mm** is the number. If the
first one fights you, fall back to the stock 50 and coil it.

---

## C — Battery lead — the one that crosses the joint

JST-PH 2.0, cell in the lid to the Feather in the bottom. Ships at **~98 mm**.

Direct distance from the pouch's lead exit to the Feather socket is **14.8 mm**
*(provisional)*. **Do not cut it to anything near that.**

The lid has to come off. To lift it clear of the rim, rotate it and lay it flat
beside the base — the only way to work on an assembled unit — the lead needs
roughly 55–65 mm beyond the seated path. That puts the working length at:

```
seated path          ~15 mm
service loop         ~60 mm
dressing + bends     ~10 mm
                     -------
                     ~85 mm
```

**Which is why the stock 98 mm lead is close to right, and shortening it is
mostly a mistake.** The instinct to trim it is the wrong instinct here.

### Orientation and dressing

Fit the cell with its **lead exiting the +X short edge** (x ≈ 67.5), the end
furthest from the antenna. Dress the slack back westward along the lid's channel
at y 4.70, through the clips at x 25 and x 50, then forward again to the socket.
The clips exist for exactly this excess — that is what they are holding.

### The RF question

A 98 mm conductor sits near 3λ/4 at 2.4 GHz (λ ≈ 125 mm), so it is a plausible
parasitic element. **The fix is position, not length.** Cutting it to ~60 mm
would land it nearer λ/2 — the worst case — *and* cost the service loop. Keep it
long, keep it at the +X end, and keep it dressed flat in the channel rather than
looping freely.

If RSSI on a built unit says otherwise, the lever to reach for is moving the
cell or adding a ferrite, not trimming the lead.

### Safety

> **Never cut both LiPo conductors at once.** Bridging them with the cutter
> shorts the cell. If you re-terminate, cut and crimp **one conductor at a
> time**, and never cut close to the pouch — leave enough tail that a mistake is
> recoverable.

---

## D — LIS3DH INT to Feather A0 — the one worth the most

Single conductor, LIS3DH `INT` pad to the Feather's **A0** (`MOTION_WAKE_PIN 1`).
Lives entirely in the bottom half. **This was missing from the first version of
this document**, found on DW-01's bench build when the firmware said so itself:

```
[power] no INT wire on GPIO1 -- timer polling only
[power] this works fine; expect ~5 months on a 2000mAh pack.
[power] solder LIS3DH INT to that pin for ~2-3 years instead.
```

**Five months against two to three years, for one wire.** No other single
decision in the build is worth as much. Without it the device wakes on a timer
and asks "is anything happening?"; with it the accelerometer wakes the device
only when something is.

### Solder it BEFORE the boards go in the case

Both ends are pads on boards that end up stacked 6 mm apart, with the LIS3DH
*underneath* the Feather. Once the Feather is screwed to its bosses there is no
iron access to the LIS3DH at all. Retrofitting means removing the board — and on
a bonded unit, that is the whole case.

| | |
|---|---|
| Rise, LIS3DH pad to Feather header | ~8 mm, same geometry as cable B |
| Lateral | depends where A0 falls — **measure it** |
| **Cut length** | **≈ 45 mm** *(provisional)* |

Leave it slightly long and dress it with cable B. A single fine conductor with
some slack is easier to route than one cut exactly to length, and unlike the
battery lead there is no RF reason to keep it short — it is a static signal line,
not a 98 mm antenna.

> `PIN_IDENTIFY_MODE 1` in `config.h` drives `MOTION_WAKE_PIN` high at boot and
> halts, so a multimeter finds which physical header pin GPIO1 actually is.
> `config.h` notes that silkscreen, datasheet and variant header have disagreed
> on this before. **Use it rather than trusting the silkscreen**, and set it back
> to 0 afterwards — with it on the device never sleeps and never detects.

## E — Maintenance connector pigtail — NOT YET SPECIFIED

The 4-pin connector in the case wall. Its geometry is in `dw-case.scad` and
nothing else about it is written down anywhere, which is why this section exists
as a gap rather than a spec.

### What IS known — measured, from `dw-case.scad`

| | mm |
|---|---|
| `fem_l` female housing width | **8.70** |
| `fem_h` female height, **over the locking ribs** | **4.05** |
| `fem_clear` clearance each dimension | **0.5** |
| Aperture cut in the wall | **9.20 x 4.55** |
| `conn_l` male front section, width | **10.0** |
| `conn_d` male front section, depth | **5.95** (rear 6.35 floats behind) |
| `conn_h` male front section, height | **4.8** |
| Retaining land per side | **0.40** |

`fem_h` is the OVER-RIBS figure, not the body. That distinction cost a print
once; do not re-measure it off the housing and get a smaller number.

### What is NOT known, and blocks building any more units

**The part is a 2.0 mm JST-PH-compatible 4P + 4R cable-to-cable pair** —
identified 28 Sep 2026. `4P` is the plug housing (female crimps), `4R` the
shrouded housing (male crimps); they mate with each other. The 4R sits in the
case wall, the 4P is the pigtail end. Wire range AWG 32-22. See `PARTS.md` for
the sourcing caveat — the 4R is a kit-vendor part with no certain genuine JST
equivalent, and the wall aperture is cut for it.

**Pin assignment is undecided.** Four conductors, and the uses discussed so far
are: the leak sensor (cable A), and a maintenance signal that forces a bonded
unit into a full wake so it can be reached without the sealed BOOT button. That
is two. `HEALTH.md` wants a calibrated temperature sensor, and `ENCLOSURE.md`
names the same spare pins as the only route to an absolute charge temperature —
so the remaining two are already spoken for in spirit.

Nothing can be pre-wired until this is settled, and pre-wiring is the entire
reason the connector was chosen over a 2-pin.

**The leak-sensor GPIO is still unpicked.** It must be in the LP range 0-7 and
must not be GPIO1, which carries the LIS3DH INT.

**The blanking plug has not been re-laddered.** `plug_grow = 1.2` was measured on
19 Sep against the OLD aperture, not this one. Print the ladder in `gauges.scad`
before trusting it — a plug that will not enter is a failure already hit once.

### Length

Not measurable until the pin assignment exists. It follows the same rule as every
other cable here: measured on a real assembly, with the lid laid beside the base.

---

---

## Build order

These are provisional until one unit proves them. Six identical wrong cables is
the failure this document exists to prevent.

1. Measure the three board positions listed above and fill them in here.
2. Make **one** of each cable at the lengths above.
3. Assemble a complete unit. Close it, open it again, lay the lid beside the
   base. If that last step tugs anything, cable C is short.
4. Check RSSI with the lid closed and the cell fitted, against the same board
   bare on the bench. That tests A's keepout question and C's RF question at
   once.
5. Correct the numbers here, then batch the remaining five.
