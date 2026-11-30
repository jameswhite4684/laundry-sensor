# Enclosure

Four pieces to house: the Feather, the LIS3DH breakout, a 2000 mAh LiPo, and the
magnets. Plus the INT wire if you soldered it.

Before the route, four constraints. Two of them are counter-intuitive enough that
getting them wrong wastes a print run.

---

## 1. Do NOT vibration-isolate it

Every instinct in enclosure design says protect the electronics from shock and
vibration — rubber feet, foam padding, compliant mounts.

**That would break the product.** Vibration is the signal. Any softness between
the appliance panel and the accelerometer acts as a mechanical low-pass filter,
attenuating exactly what we are trying to measure and blurring the high-frequency
content that `HEALTH.md` relies on to spot a failing roller.

So:

- **Rigid case.** Stiff plastic, no foam, no rubber, no gel pads.
- **The accelerometer must be bonded or screwed to the inside of the wall that
  touches the appliance** — not floating in the middle of the box on the end of a
  STEMMA cable. A breakout dangling inside an enclosure measures the enclosure.
- Keep that wall thin, 1.5–2 mm, so it transmits rather than damps.
- Magnets clamp hard, right around the accelerometer, so the coupling path is
  short and stiff.

This single decision matters more than anything else about the case.

### The magnets go INSIDE the box

The instinctive arrangement — magnets stuck to the outside, gripping the panel
directly — is wrong, and wrong in a way that silently corrupts every spectral
feature.

An external magnet holds the box off the panel by its own thickness, 3 mm for a
typical bar. **The mounting wall no longer touches the appliance.** With the
accelerometer bonded to the middle of that now-unsupported wall, the wall becomes
a **diaphragm**: it flexes and rings at its own resonance, and you measure the
enclosure rather than the machine. The exact failure this section exists to
prevent, arriving through the mount instead of through foam.

Mount them **inside**, bonded to the mounting wall. The field grips the steel
through 2 mm of ABS quite happily, and the wall then sits in direct full contact
with the panel:

```
  OUTSIDE (wrong)            INSIDE (right)
  panel                      panel
   | 3 mm air gap             | direct contact
  magnet                     wall  2 mm
  wall  2 mm                 LIS3DH   <- magnet bonded alongside, clamping
  LIS3DH                              
```

You lose roughly half the pull force through the wall, which does not matter: a
60 × 10 × 3 bar pulls a couple of kg in contact, and the whole assembly weighs
about 85 g.

### Span, not symmetry, is what matters

"Magnets around the accelerometer" is fine — at the right distance.

| Bars placed | Unsupported span | First wall mode | Verdict |
|---|---|---|---|
| 10 mm either side of the LIS3DH | ~30 mm | kHz range | **Fine.** Above the 672 Hz Nyquist ceiling of the fastest burst, so it cannot fold into anything measured |
| At the box edges | ~80 mm | low hundreds of Hz | **Bad.** Plate resonance scales as 1/L², so this lands on the bearing defect band `HEALTH.md` looks for |

10 mm away is a clamp. 40 mm away is a drum skin.

### Choosing magnets

**60 × 10 × 3 mm nickel-plated bars work well.** Two of them flanking the LIS3DH
at the accelerometer end, inside the box, is the arrangement to build.

**The 10 mm width is the reason, and it is not obvious.** The 2000 mAh cell is
36 mm wide in a 65 mm box, leaving a **29 mm strip** for everything else that must
touch the mounting wall. The battery cannot rotate out of the way — it is 66 mm
long against a 65 mm width. So anything wider than about 28 mm is disqualified
regardless of how strong it is. Common **32 mm disc magnets do not fit**, and with
a typical ±2 mm tolerance could arrive at 34 mm.

### Size the magnets for shear, not pull

The easy mistake. A rated pull figure is the force to lift the magnet straight off
thick steel in direct contact. **Nothing in this application pulls straight off.**
The box hangs on a vertical panel and gravity tries to slide it *down*, which
friction resists — roughly 0.3 × the normal force.

Working a typical 3 lb bar all the way through:

| Step | Remaining |
|---|---|
| Rated pull, direct contact on thick steel | 1360 g |
| Through a 2 mm ABS wall (a 3 mm magnet is near its limit at that gap) | ~550 g |
| Thin painted appliance panel, not a test plate | ~350 g |
| **× 0.3 for friction — the actual load case** | **~105 g** |

Against an 85 g assembly, **two bars is not enough margin**, and vibration causes
micro-slip that erodes friction further. A dryer panel shakes for 45 minutes at a
time. This is how a mount creeps slowly down a machine over months — a failure
mode this document previously blamed on PLA sag alone.

**Use four bars.** They come in packs of 24 and it roughly doubles the margin.

Ratings are also ambiguous — "withstands 3 lb of weight" may already be a hanging
figure rather than a perpendicular pull, in which case the table above is
pessimistic. Not worth resolving on paper: assemble one, mount it, and leave it a
week before trusting it.

Two things worth checking on arrival:

- **Rigid, not flexible.** A bar that bends is rubber ferrite mis-sold as rare
  earth, and the real holding force is nowhere near the rating. Neodymium snaps.
- **Plated, not bare.** Ni+Cu+Ni or epoxy coating. Bare sintered neodymium
  corrodes and crumbles, and a laundry room is humid. Dull grey is a bad sign;
  bright nickel is what you want.

Use epoxy rather than any supplied adhesive backing — springy foam tape lets the
wall move relative to the magnet. Mounted inside, that tape is no longer in the
signal path, so this is a durability question rather than a data-quality one, but
epoxy is still the right call on a warm vibrating surface.

| Check | Why |
|---|---|
| **Rigid, not flexible** | If it bends, it is rubber ferrite strip mis-sold as rare earth, and the holding force is nowhere near the spec. Real neodymium is brittle — it snaps |
| **Keep clear of the antenna end** | 60 mm is roughly half a wavelength at 2.4 GHz, which makes a conductive bar an efficient parasitic radiator |
| **Field near the LIS3DH is fine** | It is a MEMS capacitive accelerometer, not a magnetometer. No interference |

### Rigid for the sensor, damped for everything else

The "no foam, no rubber" rule above is **only about the coupling path** — panel →
wall → accelerometer. Read as an absolute it produces a worse device, because
anything loose inside rattles during a spin cycle, and that rattle couples back
into the box wall and lands in your data as noise. Damping is correct everywhere
except the path being measured.

| Part | What it needs | Why |
|---|---|---|
| **LIS3DH** | Epoxy or CA, bonded flat to the floor. **No tape of any kind** | Even thin acrylic transfer tape is compliant. This is the one place the rule is literal |
| **Magnets** | Epoxy to the floor | Springy mounting lets the wall move relative to the magnet |
| **Feather** | M2.5 nylon F-F standoffs, 10 mm, **epoxied** to the floor | Must not rattle. Nylon is non-conductive, so posts under the antenna have no RF effect |
| **LiPo** | Foam tape or VHB to the lid | Foam is *correct* here: it cushions and damps. Never rigid adhesive on a pouch cell — the casing is thin aluminised film |
| **Box ↔ panel** | **Nothing.** Bare plastic on steel | Any interlayer is a mechanical low-pass filter on the signal |

**Scuff every bond area before you epoxy anything.** Injection-moulded ABS comes
out glossy and usually carries mould-release agent, and epoxy applied to that
peels away in one piece. Sand each spot with 120–220 grit until dull, wipe with
isopropyl, let it flash off. Thirty seconds per bond.

This matters most under the accelerometer, because a partially released bond there
does not fail visibly — it just adds compliance to the coupling path and quietly
degrades every spectral feature, which is indistinguishable from the machine
simply being quiet.

Two omissions that bite later:

- **Leave the STEMMA cable slack.** Taut between a Feather 15 mm up and a sensor
  on the floor, it becomes a second mechanical path — vibration travels down it
  from the board into the accelerometer, and it can torque the breakout off its
  bond line. A loose arc, never stretched.
- **Anchor the INT wire if you soldered it.** A fine wire on a solder pad,
  vibrating for years, is a textbook fatigue failure. A dab of hot glue over the
  joint moves the flexing from the wire into the blob. When this one fails you get
  no error — you get the silent floating-pin battery drain described in
  `PARTS.md`.

**Do not pot the enclosure.** Filling the void couples the Feather rigidly to the
sensor, traps heat against a LiPo, and makes service impossible.

A trade worth naming: bare ABS on painted steel has low friction, and a grippy pad
would help the shear margin discussed under magnets — but a pad under the sensor
is precisely the forbidden interlayer. If you want one, put it at the far end
only. Four magnets is the cleaner fix.

## 2. Keep the antenna away from the steel

You are magnet-mounting a WiFi device to a large grounded steel panel. Metal near
a PCB antenna detunes it and absorbs the radiation pattern, and a laundry room is
already the worst RF environment in the house — often a basement, behind an
appliance.

- **Antenna at one end, magnets at the other.** Do not distribute magnets evenly.
- Nothing conductive near the antenna: not the battery, not the magnets, not a
  metallic paint or coating.
- If range is marginal, standing the antenna end off the panel by 10–15 mm helps
  more than anything else you can do in firmware.

`PARTS.md` already notes the RSSI threshold: worse than about −75 dBm and
notifications start dropping. The case can easily cost you 10 dB.

### The antenna standoff was measured, 26 Sep 2026 — §2's band is conservative

§2 says standing the antenna 10–15 mm off the panel "helps more than anything
else you can do in firmware". `boss_h = 3.8` gives **7.57 mm**, well under that,
taken deliberately to solve a QT-connector collision with the battery.

Measured, same BSSID and channel throughout:

| Configuration | RSSI |
|---|---|
| Lid off, bench | −77 dBm |
| Lid on, bench | −71 dBm |
| Assembled, magnets on the dryer panel | **−67 dBm** |

**No penalty is detectable.** Not from the case, not from four magnet bars, not
from a steel panel 7.57 mm behind the antenna. A real problem would be 10–20 dB
and could not hide in a few dB of wander.

Note §2's wording is conditional — *"if range is marginal"*. At −67 dBm in situ
it isn't, and that is the condition the advice attaches to.

> **RSSI without a BSSID is not a measurement.** The first attempt at this
> compared −53 against −75 and proved nothing: the device had roamed between two
> of the house's three access points. `/api/status` now reports `bssid` and
> `chan` alongside `rssi` so a reading is self-describing.

## 3. Heat, and therefore no PLA

A dryer's side panel runs warm. PLA has a glass transition around 60 °C and will
**sag and deform** — you would get a warped case and a mount that slowly slides
down the machine.

| Material | Verdict |
|---|---|
| **PLA** | **No.** Softens around 60 °C. Will fail on a dryer. |
| **PETG** | Good. ~80 °C, prints easily, handles humidity well. Default choice. |
| **ABS/ASA** | Good. ~95 °C, tougher, needs an enclosed printer. |
| **Nylon / PA12 (SLS)** | Best. Tough and heat-tolerant, but pricier per part. |
| **Polycarbonate** | Overkill and awkward to print. |

Also relevant: the LiPo. `PARTS.md` says keep it off the hot zone and check with a
thermometer before committing. A sealed case makes heat worse, so favour a lightly
vented design over a fully sealed one unless you move to a non-LiPo chemistry.

## 4. Access without opening it

Two things must be reachable with the case closed, because the whole update and
recovery story depends on them:

- **USB-C** — charging, and flashing during Phase 0/1
- **BOOT button** — maintenance mode is a brief hold, factory reset is 8 seconds
  (`SETUP.md`). If this needs a screwdriver, your recovery path is broken.

A small hole with a printed plunger, or just a 4 mm hole you can reach with a
pen, is enough. Also worth a light pipe or a hole over the LED, since the blink
pattern is the only local diagnostic.

### 4b. A cable exit for a floor-level leak sensor

Design in a **side exit for three conductors** — power, ground and signal for a
water detection sensor sitting on the floor (`PARTS.md`, optional add-on). It
costs nothing to include and cannot be added later without drilling a bonded,
magnet-loaded case.

| Requirement | Why |
|---|---|
| **~6 mm hole, or a 6 × 3 mm slot** | Three 20 AWG silicone conductors side by side. Size against the wire you actually have, not a nominal figure |
| **On the DOWNWARD-FACING edge** | The case mounts high on the machine's side panel, so floor water never reaches it. An opening that faces down sheds water running down the case exterior, where one on a vertical face would let it track in — the same reason outdoor fittings point their entries downward. It also lets the cable leave straight down with no bend at the exit |
| **Not the USB face** | With the unit mounted, USB faces the room wall behind the machine. Keep the two apart so a cable run does not foul the charging port |
| **Strain relief inside** | A zip-tie post, a printed pinch, or a simple knot behind the wall. The cable runs to the floor behind a vibrating machine and will get pulled; without relief the load lands on the solder joints |
| **Away from the magnet pockets** | A hole through the magnet region weakens the wall that carries the entire shear load — see the shear table above |
| **Away from the antenna keepout** | §2. A cable running past the module's antenna is a metal object in the near field |

**Signal wire length is a real constraint, not a detail.** That conductor lands on
a deep-sleep wake pin, so a long unshielded run past a washing machine motor can
pick up enough noise to trip it. The firmware defends against this by configuring
the pin `INPUT_PULLDOWN` — the same measure that stopped a floating
`MOTION_WAKE_PIN` waking the chip continuously — but keep the run as short as the
installation allows regardless.

**On the Phase 0 hand-drilled box:** drill it before bonding anything. Swarf
inside a case you have already epoxied a sensor into is not recoverable.

### 4c. The leak sensor needs a FOOT, not an enclosure

The water sensor (`4965`, 65 x 20 x 7.7 mm) detects by letting water physically
bridge interlocking traces across its face. **Anything that encloses the trace
area destroys the sensor.** No lid, no cover, no potting, no conformal coating.

What it needs is a printed **foot** — a stand that positions it correctly and
stops it being kicked around.

**Orientation is the design decision, and it decides sensitivity.**

Laid flat with traces upward, water must pool deep enough to submerge the board
face — several millimetres — before anything triggers. Stood **vertically, or
steeply angled, with one short edge at floor level**, the lowest traces are wet at
roughly a millimetre.

That is the difference between catching a leak and catching a flood.

So: a wide, stable base holding the board upright with its bottom edge just clear
of the floor. Broad enough not to tip when the cable is pulled.

| Requirement | Why |
|---|---|
| **Bottom edge within ~1 mm of the floor** | Earliest possible detection. The whole value is in the warning time |
| **Wide base, low centre of mass** | It lives on a floor behind a machine and will be knocked and dragged by its own cable |
| **Strain relief at this end too** | The header pins are the weakest joint in the chain, and this is the end that gets pulled when the machine is moved |
| **Electronics end uppermost** | The transistor and header sit at one end. Keep them out of the water the other end is measuring |
| **Trace face completely open** | Bears repeating. Covering it is the one thing that stops it working |

Prints in ten minutes and goes on the same plate as the case.

### 4d. Mould orientation markings into the case

Model directional markings straight into the case walls. They cost nothing on a
printed part and they are not merely tidiness — **they protect the data.**

**Why it matters: baselines are only comparable if units are mounted alike.**

The detector works from RMS deviation, which is orientation-independent, so a
rotated unit still detects cycles correctly. But the health work in `HEALTH.md`
and the burst capture in `spectrum.h` look at per-axis vibration signatures, and
those *do* change with orientation. Phase 1 asks whether baselines generalise
across machines and households. If Dusty mounts his rotated 90 degrees from
Leny's, some of the difference you measure is mounting, not machines — and there
is no way to separate the two after the fact.

An arrow moulded into the case is the cheapest possible defence against that.

**What to mark — keep it to one arrow**

| Marking | Where | Meaning |
|---|---|---|
| **DOWN arrow, large** | Outward face | Point it at the floor. That is the entire instruction |
| **Unit ID recess** | Flat area, outward face | A pocket for a label. `f64a80`, `f55fa0` and the rest — six units across three households and otherwise identical |

**One arrow, not four labels.** A single down arrow fixes the rotation completely,
and because the cable exit is on the floor-facing edge, aiming the arrow at the
ground puts the exit where it belongs automatically. The two constraints
reinforce each other instead of needing separate instructions.

The USB port and the magnet face need no marking — both are self-evident on
sight. Every additional label is another thing a tester can misread, and the
whole point is that Dusty and Leny mount theirs identically to yours without
having to think about it.

**Print-practical details**

- **Engrave, do not emboss.** Raised text on the outward face catches on
  everything and prints with elephant's foot at the base of each stroke. Recessed
  reads cleanly and cannot snag.
- **Minimum 1 mm stroke width** with a 0.4 mm nozzle. Thinner and the slicer
  either drops the feature or renders it as a single wobbling line.
- **0.4-0.6 mm deep.** Deeper adds nothing legible and costs top layers.
- **Keep clear of the magnet pockets.** Those walls carry the whole shear load —
  see the shear table above. Do not thin them for decoration.
- Arrows survive being read in a dark laundry room better than text does. Prefer
  a large arrow with a short word to a sentence.

## Dimensions

| Part | Size | Confidence |
|---|---|---|
| Feather ESP32-C6 **PCB** | **50.8 × 22.9 mm** (2.0″ × 0.9″) | Feather form-factor standard |
| Feather, assembly height | ~8 mm no headers (1.6 mm board; USB-C jack and module are the tallest parts) | Approximate |
| LIS3DH breakout | **25.6 × 17.7 × 4.6 mm** (PCB 1.6) | Re-measured 15 Sep 2026 |
| Feather **hole spacing**, X | **45.72 mm** (1.8″) | Coupon pin gauge |
| Feather **hole spacing**, Y at USB end | **17.78 mm** (0.7″) | First article, fitted |
| Feather **hole spacing**, Y at module end | **19.25 mm** | Measured 15 Sep — *not* 0.7″ |
| LiPo 2000 mAh | **60 × 37.5 × 7.5 mm**, lead ~98 mm | Calipered, 14 Sep 2026 |
| Magnets ×4 | **58.95 × 9.71 × 2.77 mm** (invoiced 60 × 10 × 3) | Calipered |

### Fourth article, 18 Sep 2026 — square steps in a thin wall

> **CONFIRMED 19 Sep 2026.** Reprinted with both fixes. Locks and clicks, the
> tab walls are noticeably stiffer and no longer flex easily, and the lid snaps
> and holds. No breakage.
>
> **Two things changed at once and both should be kept.** The geometry above,
> *and* the nozzle went 235 → 240 °C. Since the failure was a crack across layer
> lines at a stress riser, both plausibly contributed: the fillet and ramps
> removed the risers, the extra 5 °C improved interlayer strength. Neither costs
> anything, so the batch gets both. Fan stayed at 40 %, which protects the 45°
> overhangs on the snap lead-in and the cable barbs.


The lid printed with the stepped lip **broke in two places**: the snap tabs
snapped off, and the lip cracked near the corners. Same plate arrangement as the
lid that had worked, so this was geometry, not printing.

Both failures were the same mistake — **an abrupt transition in a 1.2 mm wall,
at the point of highest stress.**

| Where | What was there |
|---|---|
| Snap tab root | `snap_reliefs()` cut the slots with a plain `cube`, leaving a square internal corner at z 0 — the root of the cantilever, where bending stress peaks, concentrated a further ~2.5–3× |
| Lip corners | `lip_end_steps()` cut the ±X ends from 5.0 to 3.0 with a square-sided box: four sharp height changes, one per corner |

And the lid prints ceiling-down, so both sit **across layer lines** — PETG's weak
direction.

**Fix 1: round the relief slot ends.** `r = relief_w/2 = 0.8`. Costs nothing —
deflection, engagement and stiffness are all unchanged.

> Reducing `snap_proj` was considered and rejected. Deflection-to-insert and
> engagement-depth are the *same* distance here: bump tip 1.9 out, rebate face
> 1.2 out, so both are 0.70 mm. Taking stress out that way takes retention with
> it. The fillet is free, which is why it went in alone.

**Fix 2: invert the lip.** Depth is not a property of which side you are on —
it's a property of what the lip is *doing* there. 5 mm is needed only where a
bump has to hang low enough to leave a catch above its groove, which is two
~20 mm zones out of a 245 mm perimeter.

```
ring        3.0 uniform, no steps anywhere    lip bottom z 13.0
tabs        5.0 via ramped local extensions   lip bottom z 11.0
ramp        2.0 drop over 4.0 = 27°
catch       1.75 mm, unchanged
```

`lip_end_steps()` is deleted; `lip_tab_extensions()` replaces it. The USB
clearance (jack tops out at 12.6) now holds *by construction* rather than by a
corrective cut.

> **The rebate keeps its steps, and that is not inconsistent.** The rebate is a
> pocket in a 2.4 mm wall; a step there leaves *more* material at the transition,
> not less. The lip is a free-standing 1.2 mm rib, where the same step leaves a
> crack starter. Same shape, opposite effect, because one is a hole and the other
> is a wall.

### Third article, 18 Sep 2026 — the plug would not enter, and only in one axis

Lid, bottom and connector all good. The blanking plug would not go in, and the
observation that solved it was **"it seems taller"** — width was fine.

Nothing had changed. `fem_ap_h` and the aperture were untouched; every edit that
round was on the lid or on the bottom's rim between z 11 and 16, and the aperture
sits at z 1.5–7.2. **The fit simply never had margin, and the previous print was
luck.**

Both axes were given the same 1.6 mm of drawn undersize, against a process where
the aperture finishes ~0.52 under nominal and the plug ~1.18 over. That leaves
about 0.1 mm of interference — fine as a grip, hopeless as a tolerance.

**Height loses more than width, and always will.** The aperture's top edge is a
bridge, drawn flat-topped on purpose because gabling it would nearly double the
height of a hole that faces the floor. The slicer spans 8.75 mm unsupported and
the result sags *downward*. That sag comes off the height and never off the
width — same nominal gap, one axis quietly poorer, by an amount that moves with
cooling and speed.

> **ANSWERED on the plug ladder, at 240 °C.** `plug_grow = 1.2` — it pops in;
> 0.8, 0.4 and 0.0 were all loose. Final body **8.35 × 4.90** against an
> 8.75 × 5.70 nominal aperture.
>
> It's the top rung, but there is very little room above it: at 1.4 the body is
> 8.55 wide, and at **1.6 it equals the nominal aperture outright** and cannot
> enter. So 1.2–1.4 was the entire remaining window, and 1.2 already seats with
> a detent.
>
> The two fits are now one knob — `plug_grow`, with width and height holding a
> fixed `plug_sag` offset — so this can never again be tuned on one axis while
> the other drifts.

**Fix: one number became two.**

| | | |
|---|---|---|
| `plug_fit_w` | 1.6 | ~0.1 interference — this is what retains it |
| `plug_fit_h` | 2.4 | +0.8 bridge-sag allowance, ~0.7 slack |

> **Grip on width, clear on height.** Width has no bridge over it, so it is the
> dimension this process can actually hold — give it the retention job. Height
> has a bridge in it, so stop asking it to hold a fit it cannot repeat. Slack
> costs nothing there: the flange covers the gap and the face points at the floor.

The general lesson is the one this file keeps relearning in new clothes: **a
single tolerance number cannot serve two features that are manufactured
differently.** Same error as applying a through-hole's shrinkage to a blind hole,
which cost three case prints.

### Second article, 17 Sep 2026 — the lid closed but would not stay closed

> **CONFIRMED 18 Sep 2026.** Reprinted with the changes below. The lid snaps
> down and holds. The 1.75 mm catch, the stepped lip and the 14 mm asymmetric
> snaps are measured-good, not theoretical — treat these numbers as settled and
> do not re-derive them.


All three parts (bottom, lid, plug) printed and assembled. Screws, pockets,
connector aperture and plug all good. One fault, and it was a real one:

> "the lid clips need to be a little wider to make a better connection. its easy
> to pull off and would fall off."

and then the actual cause:

> "the bottom half, I noticed there is no notch at the top, there is no overhang
> to catch."

**There was 0.25 mm of catch.** The groove ran z 12.5–15.75 against a 16 mm rim,
so the material above the groove — the only thing a snap bump can hook under —
was thinner than one extrusion. The lid was not snapping shut at all; it was
being held by friction on the lip.

The root cause was `lip_h` (3.0) being equal to `snap_h` (3.0). If the lip is
only as deep as the bump is tall, the bump has to sit at the very top of the
lip, and there is nowhere for a catch to live above it.

**Fix — make the lip deeper than the bump, and hang the bump low in it:**

| | Was | Now |
|---|---|---|
| `lip_h` (long sides only) | 3.0 | **5.0** |
| `snap_w` | 10.0 | **14.0** |
| bump profile | symmetric | **asymmetric**: `lead_rise` 0.5 in, `ret_rise` 1.5 out |
| catch above groove | 0.25 mm | **1.75 mm** |

The governing relationship, now written into the file:

```
catch = snap_drop - snap_h - snap_tol
```

`snap_drop` measures from the rim down to the **bottom** of the bump and groove,
which is the one datum both halves share. Change it and the catch follows.

Resulting stack:

```
rim                          z 16.0
catch                             1.75 mm
groove top                   z 14.25
groove / bump                     3.25 mm
groove bottom                z 11.0
lip reaches down to          z 11.0
```

**Engagement depth is not the lever here.** `snap_proj` is capped near 0.7 mm of
real engagement by the wall thickness available — there is only so much material
to cut a groove into. Angle and width are what remain, hence the asymmetric
profile: a shallow 0.5 mm lead-in so it pushes closed with a thumb, and a steep
1.5 mm retention face so it does not back out.

**The deeper lip then collided with the USB port**, which is the kind of thing a
parameter change does silently. At `lip_h` 3 the lip stopped at z 13 and cleared
the jack at 9.5–12.6; at 5 it reaches z 11 and runs straight across it.

The first fix was a narrow relief cut around the port. It worked, and it was the
wrong fix — it left `lip_h` and the USB geometry entangled, so every future
change to the snap depth would need someone to remember to re-check the port.
That coupling is what caused the collision in the first place.

**The lip only needs to be deep where a snap has to hook.** The snaps are on the
two long (±Y) sides. The short (±X) ends carry none and never will — one is the
USB face, the other the antenna face. Their only job is to stop the lid sliding
in Y, and 3 mm does that as well as 5.

| | Depth | Carries snaps | Reaches down to |
|---|---|---|---|
| Long sides (±Y) | `lip_h` 5.0 | yes | z 11.0 |
| Short ends (±X) | `lip_h_end` 3.0 | no | z 13.0 |

**The rebate in the bottom has to be stepped to match.** This was missed on the
first pass and caught on inspection. Cut to one depth, the rebate thinned the ±X
end walls to 1.2 mm over the full z 11–16, while the stepped lip only fills
13–16 — leaving 2 mm of wall holding nothing, at the rim, on the end you push a
USB cable into. `rim_rebate()` now fills that back in.

> The rebate's step sits **1.6 mm further out** than the lip's
> (`step = end_cut - lip_fit`). Landing both on the same plane would butt the two
> step faces together with zero clearance when the lid seats.

The rebate and the lip are **one joint drawn in two places**. If they ever
disagree, either the lid will not seat or the wall is thin for nothing. Any
change to `lip_h_end` has to go through both.

The +X end now clears the jack at 12.6 by 0.4 mm **by construction**, and stays
clear no matter what `lip_h` does. `lip_end_steps()` cuts the step; `end_cut`
2.5 places it past the lip's 1.5 mm corner radius so it lands on the straight
run rather than mid-curve.

Nothing here is an overhang. The lid prints ceiling-down, so the lip builds
*downward* from the first layers — a shallower end is material that stops early,
not a ledge starting in mid-air.

> Still worth knowing: the lip's inner face clears the Feather's board edge by
> 0.2 mm on the +X end. That gap is a function of `lip_t` and `lip_off`, not of
> depth, so the stepped ends don't affect it — but it is tight, and anything that
> thickens the lip eats it.

**Cable clips got barbs.** The lid is upside down for the whole of assembly —
cavity up, acting as a tray — and a plain post does nothing in that orientation.
The lead drops straight back out as soon as the lid is lifted.

Each post now carries a barb on its free end, projecting 0.7 mm toward the lip
rib. The lead pushes past a 1.7 mm throat into the 2.4 mm channel and is
trapped.

**The barb's retaining face has to be 45°, not horizontal.** The lid prints
top-face-down, so the posts grow *downward* in model Z and the face pointing
back at the ceiling — the face that does the retaining — is the unsupported one.
A shelf there is a 90° overhang and will not print. `hook_proj` and `hook_h` are
held equal for exactly that reason; change one and change the other.

`clip_h` came down 4.0 → 3.6 so the top of the barb lands at z 5.5, which is
where the underside of a 2.5 mm lead sits when it is lying against the ceiling
at z 8. Too tall and the barb closes above the cable and never touches it.

### First article, 15 Sep 2026 — every pocket was too tight

The first printed case bottom would not accept a single part. Measured against
the printed pockets:

| Pocket | Printed | Part | |
|---|---|---|---|
| Sensor | 25.25 × 17.56 | 25.60 × 17.70 | too small both ways |
| Magnet | 9.40 wide | 9.71 | too small |
| XH header | 6.85 deep | 6.95 | too small |
| USB | 10.25 wide | 8.90 | too large, cosmetic |
| Boss pilot | ~2.2 finished | M2.5, core 2.05 | too large, no thread cut |

**Rectangular pockets finish about 0.5 mm under nominal on this printer** — the
same effect the coupon measured at 0.4 mm for round holes, slightly worse for
slots. The model now carries a single `pocket_comp` added to every pocket
dimension, so the clearances stay readable as clearances and one number tracks
the printer.

**Boss pilot is 1.9 mm, with M2 × 4 screws. CONFIRMED on a printed case**, 17 Sep
— not just on the ladder. Measured on a dedicated boss ladder after three case
prints failed to settle it: 1.9 cuts thread and holds,
2.0 holds less firmly, and everything from 2.1 up spins.

**Why it took three attempts.** Every earlier value was derived by applying the
coupon's measured hole shrinkage — 0.4 mm, taken on a 2.8 mm *through-hole* — to
a 2 mm *blind* hole. That model predicted 2.6 nominal would finish near 2.0. The
ladder shows a 1.9 nominal is what actually finishes near an M2's 1.6 mm core,
so a small blind hole shrinks about **0.25**, not 0.6.

> Shrinkage is not one number. It varies with diameter, and with whether the
> hole is blind or through. Extrapolating a compensation measured on one feature
> to a differently-shaped one is what went wrong here, three times running — and
> each attempt cost a 3½-hour print. A 1½-hour ladder answered it outright.

**It varies with nozzle temperature too — added 19 Sep 2026.** The case moved
235 → 240 °C to stop the snap tabs cracking, and the first part off that profile
came back with a **noticeably tighter boss pilot at the same nominal 1.9**.
Hotter PETG flows more, so holes finish smaller.

1.9 still takes a screw at 240, so nothing needs changing there. But it means
**every shrinkage figure in this document is implicitly "at 235 °C"**, and the
insert-bore ladder in `gauges.scad` was widened to 2.8–3.3 because the right
answer moves up with the temperature.

> Any gauge must be printed at the temperature the part will be printed at.
> That was already the rule for filament and machine; temperature belongs on
> the same list.

**The board's own holes differ as well.** The module end is sized for M2; the
USB end is larger and accepts M2.5. M2 is the only screw that passes all four,
so it is the one to standardise on. (Two boards have had their rear holes
drilled out — M2 still fits those.)

**M2 × 4, specifically.** The board is 1.6 mm thick and the pilot is 6 mm deep,
so a 4 leaves about 2.4 mm of thread in the boss — six threads at M2's 0.4 mm
pitch. An M2 × 8 bottoms out against the end of the pilot before its head
reaches the board: tight in the hand, clamping nothing.

> The first diagnosis here was "the hole is too big, tighten it to 2.4." That
> would have made a working joint fail. When a fastener spins, check the
> fastener against the hole it passes *through* before changing the hole it
> threads *into*.

> A coupon cannot answer everything. This one correctly gave hole shrinkage,
> hole spacing and magnet clearance — but its boss ladder was aimed 0.5 mm too
> low to bracket an M2.5, and it had no rectangular pockets on it at all. Both
> gaps only showed up on a real part.

**Compensation is set to 0.8, not the measured 0.5, on purpose.** A test tile was
drafted to pin the number down to a tenth and then abandoned, because the
question does not need answering: **nothing in this case is a press fit.** The
magnets are epoxied, the accelerometer is epoxied, the connector is held by ribs
and epoxy.

So the pockets do not need to be the right size — they need to be big enough. A
pocket 0.3 mm loose is filled by adhesive and holds exactly as well. A pocket
0.1 mm tight stops the build and costs another 3½-hour print. The error is
asymmetric, so the design biases loose.

> Worth remembering next time a measurement feels urgent: ask what decision it
> changes. A press-fit experiment on a bonded assembly measures something real
> and uses it for nothing.

This row said "×2–4, 10 × 3 mm discs" until it was caught — the same stale
two-magnet assumption that had already been corrected in the floor diagram below,
surviving in a second place. The part actually invoiced is a 60 mm bar, and the
shear table settled the count at four. If a third copy of the disc figure turns
up anywhere, it is wrong too.

**The Feather mounting-hole spacing is now verified.** It was deliberately kept
out of this table while it was only an inference — the conventional Feather
pattern, read off a fab-print image, never checked against the board. Putting it
in a table headed "Confidence" would have laundered a guess into a fact.

The coupon appeared to settle it — and then the first article showed it had only
half-settled it.

**The four holes are not a rectangle.** The pair at the module end is **19.25 mm**
apart, not the 17.78 the conventional Feather pattern assumes. The USB-end pair
is 17.78 and fitted first time; the module-end screws would not line up.

The coupon's pin gauge read as a pass because two of its pins printed oversize
and it snapped during handling, so in practice it only ever had to seat on one
pair. **A partial pass looked identical to a full one** — which is the thing to
watch for in any go/no-go gauge: it tells you nothing about the checks it never
performed.

### Coupon results — 14 Sep 2026

Printed on the E10 in PETG at 0.2 mm layers, 6 walls, after the bed, carriage and
levelling work. These numbers are properties of **this printer** and should be
re-derived if the machine changes materially.

| Question | Answer |
|---|---|
| Feather hole spacing | **45.72 × 17.78 confirmed** |
| LIS3DH breakout size | **25 × 17**, not the assumed 26 × 18 |
| Magnet pocket clearance | **0.2 mm** — slides in, wants adhesive |
| Hole shrinkage | **~0.4 mm** — add it to every clearance hole |
| M2.5 clearance hole | draw it **3.0 mm** |
| Boss pilot for M2.5 | see below |

**Hole shrinkage, measured off the ladder.** A nominal 2.8 mm hole grips an M2.5
screw hard enough that it has to be driven; a nominal 3.0 passes freely. So
holes finish roughly 0.4 mm under nominal, and every clearance hole in the case
is drawn at its true size plus 0.4.

This is the single most reusable number on the coupon. It corrects the Feather
mounting holes, the cable exit, and anything else that has to pass a fastener —
and it is a property of nozzle, layer height and wall count, so it holds only
while those stay put.

> The ladder holes carry no individual labels, only a "5 LADDER" heading, so the
> value has to be counted out: smallest first, 5 mm pitch, 2.0 / 2.2 / 2.4 / 2.6
> / 2.8 / 3.0 / 3.2. **Emboss the value beside each hole if this is ever
> re-run** — the magnet stubs are labelled and the ladder should be too.

**The sensor pocket was 0.5 mm oversize per side**, and that was the assumed
board dimensions being wrong rather than a clearance error. Corrected above.

**Magnet fit: 0.2 mm clearance seats the bar but does not grip it.** A tighter
press fit was not established, so the design assumes **adhesive retention**, not
interference. That is acceptable here — the bars sit in closed pockets with a
1 mm floor and cannot migrate once the case is shut. Note also that the 60 mm
bar must be **cut to length** for the case; it does not fit as supplied.

**The pin gauge snapped during handling** — 2.2 mm diameter at 4 mm tall is too
slender in PETG, and two pins also printed oversize for the board's holes. It
still answered its question before breaking. For any re-run: **2.0 mm diameter,
2.5 mm tall.** Short and fat survives handling, and you only need enough pin to
feel whether the board drops over it.

### The USB jack is recessed 2.4 mm, on purpose — tested, leave it

The jack face sits flush with the wall's **inner** face, so it is recessed by the
full wall thickness. In a render this reads as a mistake and invites moving the
Feather forward. It is not a mistake.

**Tested 17 Sep 2026 with three different cables from three different products.**
All seated fully. The plug housing comes right up to the case and stops without
bearing on it.

That is the whole argument. A recess this deep, against an opening only ~0.3 mm
per side wider than the plug shell, means **the case rim caps how far a plug can
be levered sideways** before the housing fouls it. The bending moment goes into
the wall rather than into the jack's solder pads — the least repairable joints in
the assembly. A flush jack hands that load straight to the board.

So the recess is structural, and `usb_w` is part of the same mechanism: opening
the hole up gives the plug room to tilt.

If a cable ever does foul, the work is already done, cheapest first:

| | Buys | Cost |
|---|---|---|
| Embed the +X bosses in the wall | ~0.7 mm of shift | none — a half-buried boss is stronger |
| Pocket the wall's inner face 1.4 mm × 22.9 mm | jack flush with the outer face | 1.0 mm of wall on that patch |
| Flare the outer opening instead | clears a fat overmould | nothing moves |

> The first two move `feather_cx`, which drags `lis_x` with it. Confirm the
> accelerometer pocket still sits inside the magnet gap before committing.

### The connector overhang will cost you a print if you miss it

**The USB-C jack protrudes past the PCB edge**, and the JST-PH battery connector
plus its cable bend radius eats space at the other end. A cavity cut to the 50.8 mm
PCB length will not seat the board, and the port will not be reachable.

**MEASURED 14 Sep 2026: the USB-C jack protrudes just 1 mm past the PCB edge.**
The 56–58 mm allowance above was pessimistic — it assumed 5–7 mm. The board plus
jack is about 51.8 mm, which is what the printed case is now built around.

Still confirm the **JST-PH battery connector** end separately. A plug and its
cable bend radius stick out considerably further than a USB-C jack does, and
that end has not been measured.

### Getting authoritative numbers

Adafruit publishes exact dimensions only inside the **fab print image** on the
[downloads page](https://learn.adafruit.com/adafruit-esp32-c6-feather/downloads) —
and note it is dimensioned **in inches**.

Better than transcribing: import the real outline and mounting-hole positions from
the [EagleCAD files on GitHub](https://github.com/adafruit/Adafruit-ESP32-C6-Feather-PCB)
straight into your CAD. Removes a whole class of transcription error.

### A box that has been checked against these parts

**LeMotech ABS, 82 × 65 × 24 mm internal** (~87 × 70 × 30 external). Sold in
5-packs. This is the recommended Phase 0/1 enclosure.

The width is what makes it work, but **the battery does not belong on the mounting
wall.** That floor is the only surface with a stiff path to the appliance, and it
is needed for the accelerometer and the magnets. Everything else stacks above it.

**Floor — the wall that touches the appliance:**

```
   <-------------- 82 mm -------------->
  ┌──────────────────────────────────────┐   ^
  │ ▓▓▓▓▓▓▓▓ bar 60 x 10 ▓▓▓▓▓▓▓         │   |
  │ ▓▓▓▓▓▓▓▓ bar 60 x 10 ▓▓▓▓▓▓▓         │   |
  │   ┌────────┐                         │   |
  │   │ LIS3DH │          clear          │  65 mm
  │   │  26x18 │                         │   |
  │ ▓▓▓▓▓▓▓▓ bar 60 x 10 ▓▓▓▓▓▓▓         │   |
  │ ▓▓▓▓▓▓▓▓ bar 60 x 10 ▓▓▓▓▓▓▓         │   |
  └──────────────────────────────────────┘   v
    magnet end                    antenna end
```

**Four bars, in abutting pairs.** (4 × 10) + 18 = 58 mm of the 65 available,
leaving about 3.5 mm at each edge. The far 22 mm of length stays magnet-free for
the antenna.

This diagram showed **two** bars until it was caught — a leftover from before the
shear table above, which concluded that two does not carry an 85 g assembly on a
vibrating vertical panel with any margin. The box-selection table below and the
per-unit cost in `COSTS.md` had already moved to four; only the picture had not.
If you are reading an older printout, count the bars.

With the pairs abutting the sensor the unsupported span is just the sensor's own
18 mm, which is *tighter* than the two-bar layout and further inside the clamp
regime — so the acoustic argument above holds with more room to spare, not less.

**Above it:** Feather on **10 mm M2.5 nylon F-F standoffs**, antenna at the clear
end. LiPo on the lid side, at the *magnet* end.

Height stack, which is what sets the standoff:

| | Occupies |
|---|---|
| Magnets flush in the floor | 0 mm |
| LIS3DH, 1 mm down in its locating pocket | −1 – **3.6 mm** |
| Standoffs | 0 – **8 mm** |
| Feather PCB and its tallest component (JST) | 8 – **15.05 mm** |
| Clearance | ~3 mm |
| LiPo hanging from the lid | **18 – 25.5 mm** |

**Standoffs are 8 mm, not 10 or 15.** The floor is the accelerometer at 3.6 mm,
so the board cannot go below ~4.5. The ceiling is section 2: antenna height off
the panel is standoff plus the 3.77 mm floor, and 8 puts it at **11.8 mm** —
inside the 10–15 mm band that section says helps more than anything in firmware.
6 mm standoffs would give 9.8 and fall out of that band, which is not worth 2 mm
on a device whose antenna already slightly overlaps a magnet bar.

8 also leaves 4.4 mm above the sensor for its leads to reach the Feather.

**Measured 14 Sep 2026, and the tallest part is not the USB jack.** Board bottom
to the top of the **JST battery connector is 7.05 mm** — PCB 1.5, USB-C jack
3.1 thick, and the JST standing 2.5 mm proud of the jack. The table previously
assumed 4.8 mm and stopped at the USB.

So the board occupies 10–17 rather than 10–14.8, and everything above it moves
up by about 2 mm. The USB jack itself still tops out at 14.6, comfortably inside
a 16 mm wall; it is the JST that projects into the lid's space.

**The JST faces sideways, not out past the board edge**, so it costs nothing in
length — the case stays 76 mm. But the battery lead leaves the board sideways,
so the LiPo should sit on that side of the lid rather than across the case, or
the cable has to loop back over the Feather.

**Do not clamp the cell.** LiPo pouches swell with age and with charge state, and
a pouch squeezed between a lid rib and the Feather is both a failure and a fire
risk. Retain it against sliding, leave it free to grow — a strap, a shallow
tray, or foam, not a tight pocket cut to 7.5 mm.

**The 98 mm battery lead needs a defined route.** Half a wavelength at 2.4 GHz is
about 62 mm, so a loose 98 mm conductor is long enough to act as a parasitic
element — section 2's "nothing conductive near the antenna" applies to the cable
as much as to the cell. Keep the whole run at the +X end, stow the slack in the
clearance gap above the board, and keep it out of the -X third. That end of the
floor is clear precisely *because* it is the antenna keepout; it is the one
place the cable must not go.

Do not shorten it by re-crimping unless you must. That means both conductors of a
charged 2000 mAh cell exposed at once. If it is unavoidable: one conductor at a
time, insulated before the second is cut.

**10 mm, not 15.** A 12 mm standoff leaves only about 1 mm under the cell, and
15 mm does not fit at all. 10 mm is still inside the 10–15 mm antenna standoff
range recommended above, so nothing is lost.

**Epoxy the standoffs to the floor — do not screw through it.** The obvious
approach is a screw up from underneath, but the floor is the mounting face: a
protruding screw head reintroduces exactly the air gap that putting the magnets
inside was meant to eliminate, and gives the box a pivot to rock on. Hex nylon
bonds flat and needs no penetration.

**Screw the board to the standoffs BEFORE bonding them.** This said what and why
but never the order, and the order is the part that decides whether it works.
Bond the standoffs first and they must land within a fraction of a millimetre of
the PCB's holes, with five-minute epoxy and no chance to adjust. Attach the board
first and alignment is guaranteed by the board — it becomes its own jig. Butter
the bases, lower the assembly in, leave it alone until cured.

**Every foot must land on bare ABS.** The bars and the sensor both stand about
3 mm proud, so a standoff perched on a bar sits 3 mm high and the board rocks.
With the four-bar layout the bare regions are:

| Region | Size |
|---|---|
| Antenna end, beyond the bars' 60 mm length | 19 × 65 mm |
| Right of the sensor | 25 × 18 mm |
| Left of the sensor | 9 × 18 mm |

Dry-fit before mixing anything. The Feather is 50.8 mm in an 82 mm box, so there
is about 31 mm of travel along the long axis to find a position where the feet
clear. If only three clear, use three — three points define a plane and will not
rock, and four with one on a magnet is worse. The board is not in the signal
path, so the standoffs only have to stop it rattling.

Three things this arrangement gets right at once:

- **All the conductive mass clusters at one end.** Magnets and battery together,
  antenna alone in clear air at the other. That is constraint 2 satisfied by
  layout rather than by compromise.
- **The LiPo moves away from the hot panel.** `PARTS.md` warns about cell
  temperature on a dryer; the lid side is the coolest place in the box.
- **The floor is reserved for what needs it.** Nothing competes with the
  accelerometer for the one surface that has to be rigid.

In a 45 mm-wide box none of this is possible, because a 66 mm cell dominates
whichever layer it sits on.

### Boxes that were considered and rejected

| Internal | Verdict |
|---|---|
| 65 × 37 × 18 mm | **No.** The 2000 mAh cell is 66 mm — longer than the entire box |
| 75 × 45 × 20 mm | **No.** Everything fits once the battery moves to the lid — except the magnets. Four bars flanking the sensor need 58 mm of width and this box has 45 mm, so it tops out at two, which the shear table below shows is not enough |
| **82 × 65 × 24 mm** | **Recommended.** 58 of 65 mm takes four bars, and the antenna end stays clear |

**Width is the deciding dimension, and not for the reason it first appears.** The
initial read was that 65 mm was needed to lay the battery and sensor side by side.
Moving the battery to the lid removed that requirement — but the same 65 mm turned
out to be what fits four magnets, which is a firmer constraint because it is a
safety margin rather than a packing convenience.

Two traps found while checking these, worth repeating:

- **Listing height and detail-image height disagree.** One box showed "box 22 mm +
  cover 6 mm" in its diagram, which reads as 28 mm but exceeds the 26 mm external
  height. Those are external portions with an overlapping lip; the listing's
  internal figure was right and the diagram was misleading. Trust the internal
  number, and sanity-check it against the external.
- **Amazon's "Product Dimensions" field is often wrong.** On the 75 × 45 box it
  contradicted the seller's own size bullet. Trust the bullet.

---

## Open items — raised 17 Sep 2026, deliberately deferred

Three things came out of a design-framework review. None blocks the DW-01 print;
all three are recorded so they are not rediscovered the hard way.

### 1. Charge temperature gating — FIRMWARE, SAFETY, DO FIRST

§3 rules out PLA because the room reaches 80 °C. **The cell has a tighter limit
than the plastic does.** Charging a LiPo above roughly 45 °C is the actual
hazard, and this design puts one in a sealed box, bonded to an appliance panel
that gets warm, on a board that will charge whenever USB is connected.

Nothing currently gates charging on temperature.

**CORRECTED 18 Sep 2026.** This was first written as "the fix is firmware — read
the LIS3DH temperature and inhibit charge." Half of that is wrong, and the wrong
half is the half that matters.

| | Status |
|---|---|
| Temperature sensing in firmware | **None.** `grep` finds one comment in `datalog.h` reserving space for a reading `HEALTH.md` wants. Planned, never built |
| Firmware control of the charger | **Does not exist.** `PARTS.md` records the charger-disable as a *solder jumper on the underside* of the Feather. There is no GPIO |

So firmware can **sense** but cannot **prevent**. Anything built on the LIS3DH's
temperature channel is a warning, not a guard, and must be described that way —
a safety interlock that cannot actually interlock is worse than none, because it
invites trust it has not earned.

**What actually decides this is a measurement nobody has taken.** §3 already says
to check the mounting spot with a thermometer before committing, and that has not
been done. Until it is, the size of the risk is unknown:

- **Below ~40 °C** at the mount: charging is fine, this whole item shrinks to a
  note.
- **Above ~45 °C**: charging there is unsafe, *and* a cell merely living there
  degrades and swells — which connects to the 1.45 mm swelling headroom below.
  At that point the fix is hardware, not code: the charger-disable jumper, moving
  the cell, or a thermal cutoff in the lead.

**Interim operating rule, free and effective now: do not charge a unit on a hot
appliance.** The device is battery-powered by design; USB is for setup and
occasional top-ups. Charging it off the machine, or while the machine is cold,
removes the acute hazard without a line of code.

What firmware should still do, once someone builds it: read the LIS3DH channel —
it is bonded to the mounting wall, so it measures exactly the surface in
question — and push an alert down the existing `battery.h` notification path,
plus log it. Useful, and honest about being an alarm rather than a brake.

### RESOLVED 28 Sep 2026 — the channel works, and the alarm is ON

The verdict below ("does not respond to heat") was wrong, and so was the reason
given for it. Both were measured while the `BDU` bit was freezing the LIS3DH's
output registers. Re-run on 1.6.2 with that removed:

| | `hi` |
|---|---|
| Room | **31** |
| Blow dryer on the mounting face | **1** |
| Cooled again | **31** |

Thirty counts, fully reversible, at roughly 1 count per degree — about a 30 °C
excursion, which is what a blow dryer should do. The channel was never flat; it
was locked.

**It reads inverted.** Hotter gives a *lower* number. Every piece of logic built
for it assumed the opposite — a reference that is the coldest reading seen, an
alarm on a rise — so it could never have fired however hot the unit got. It would
have looked installed and been incapable of working. `thermal.h` now flips the
sign once at the sensor boundary so everything downstream means what it says.

**The second fault was the trigger, not the sensor.** The alarm gates on
`onExternalPower`, which is inferred from charge rate — and a full battery on USB
charges at ~0 %/hr, so a unit left plugged in with a full pack reads as "on
battery". That is exactly the scenario the alarm exists for. Cell voltage now
corroborates it: a charger holds the pack at 4.15 V or above.

Imperfect, deliberately. A disconnected full cell stays above 4.15 V for a long
time at 17 µA, so false positives are possible. The errors are not symmetric: a
false positive tells someone to unplug a sensor that is not plugged in; a false
negative is silence about a cell charging while hot.

**Still true, and not replaced by any of this:** do not charge a unit on a hot
appliance, and put a thermometer on the mounting spot. The alarm is relative, has
no factory trim, and reports no temperature — because it does not know one.

### Build detail — `src/sensing/thermal.h`

Implemented as specified, with one correction that changes what it may claim.

**The LIS3DH temperature channel is not factory-trimmed.** The datasheet gives
roughly one count per degree with an *unspecified offset*: two chips at the same
temperature read different numbers, and one chip gives no absolute value at all.
It measures **change**. So the warning cannot say "48 °C", and the code does not
— everything is in raw counts, named counts, all the way into the CSV column
`temp_delta_counts`.

This is the same argument the section above makes about interlocks, one level
deeper. An alarm reporting a fabricated temperature would invite more trust than
an absent one, because people act on numbers.

| | What it does |
|---|---|
| Reading | **Averaged over four samples** spaced past one conversion period each. One sample of this channel is not a measurement — see the noise note below |
| Reference | A floor in RTC memory that **creeps down one count per wake**, never in a single step |
| Trigger | +25 counts over that reference **and USB connected**. A hot panel on battery is a sensor doing its job; a hot panel while charging is the hazard |
| Clears | Below +18 counts, or on unplugging — which is also the remedy |
| Action | One urgent push: *"Unplug this sensor."* Latched, so it fires once per excursion rather than once per wake, off the battery it is warning about |
| Logged | `temp_delta_counts` per cycle, flagged valid so "not recorded" cannot be mistaken for "dead on baseline" |

**The channel is noisier than the datasheet's "1 count per °C" suggests.**
Measured on DW-01, 27 Sep 2026: four boots 53 seconds apart, sitting still on a
desk, reported **−7, −5, −3, −11** counts. An 8-count spread and an apparent
8 °C swing in under a minute.

Two causes, and the second was a design error worth naming:

1. **Reading before the converter had run.** The ADC converts at the
   accelerometer's ODR — 20 ms at 50 Hz — and the output registers hold stale
   content until the first conversion finishes. The read happened microseconds
   after enabling. Fixed with a settle delay and four averaged samples.

2. **A running minimum over a noisy signal walks downhill.** The reference was
   described here as "wrong in the safe direction" because it only ever ratchets
   down. Against noise that is backwards: only low excursions are ever recorded,
   so the floor sinks to the bottom of the noise band and the alarm gets *easier*
   to trigger the longer a unit runs. The descent is now rate-limited to one
   count per wake, so a single bad sample costs one count rather than all of
   them, while genuine cooling still pulls it down within hours.

The threshold of +25 counts sits well clear of that noise band, so the alarm is
still workable — but it is a guess until real cycle data exists.

**Still true, and still the thing that decides this:** nobody has put a
thermometer on the mounting spot. This code tells you when to go and do that. It
does not replace it, and it does not make charging on a hot appliance safe.

**The path to an absolute number** is a calibrated sensor on the 4-pin
connector's spare signals. That connector was added for maintenance; this is a
second use for it.

### 2. Fastener retention under vibration — RESOLVED 19 Sep 2026

> **Answered and implemented.** `boss_mode = "insert"`, `insert_bore = 3.1`,
> switched in at DW-02. DW-01 keeps pilots. One ladder, one print, no case
> prints wasted.
>
> ```
> 3.1   could NOT be pulled out under force   <- chosen
> 3.2   pulled out under some force
> 3.3   insert just sits in it
> ```
>
> No bulging on any rung, so the 1.45 mm boss wall absorbs displaced melt.
>
> **The cold test gave the wrong answer and then a useful one.** Pushed cold,
> 3.3 was "the first one it fits" — but a heat-set bore is *supposed* to refuse
> the insert cold, so that only meant 3.3 finishes at the insert's 3.00 mm OD.
> It did calibrate the shrinkage though: a ~3 mm blind hole finishes **0.30 mm
> under nominal at 240 °C**, which is what identified 3.1 as the 0.2 mm
> interference rung. Always press hot to read a heat-set ladder.

### 2b. Original note — heat-set inserts, after the batch

M2 × 4 screws into printed PETG bosses, on a device whose entire purpose is to
sit on something that shakes for 45 minutes at a time. **They will back out.**
This is not a maybe, and threadlocker does not work well on plastic threads.

Resolved approach: **brass heat-set inserts**, same technique already proven on
the bed knobs — where stacked nuts stripped and an insert fixed it permanently.
Deferred to after the six-unit batch; the current screws hold well enough to
build and test with.

> Changing to inserts changes `boss_pilot` from a 1.9 mm pilot to an insert bore
> a few tenths under the insert OD, and probably `boss_h`. Do not make that
> change mid-batch — see the tensioner rule in `E10-PARTS.md`.

**Inserts in hand, measured 18 Sep 2026: 3.00 mm OD × 1.98 mm long.** Three
things follow, none of them done yet:

| | |
|---|---|
| Boss wall | `(boss_od 6.0 − 3.0) / 2` = **1.5 mm**. Adequate, so `boss_od` can stay |
| Screw length | **The new stainless screws match the inserts exactly.** Measured 4.98 mm overall, 1.40 mm head → 3.58 mm shank. Less the 1.6 mm board leaves **1.98 mm**, which is the insert length to the hundredth. Full engagement, tip flush with the insert's bottom. These pair with the insert build; DW-01 keeps the older M2 × 4 into 1.9 mm plastic pilots |
| Bore diameter | **Settle it on `gauges.scad`, not by arithmetic** |

That last one is not caution for its own sake. A small blind hole is the exact
shrinkage case that cost three 3½-hour case prints before the pilot ladder
answered it in 90 minutes — and an insert bore is less forgiving than a pilot,
because it is pressed in hot and cannot be re-cut if it is wrong.

> **Still put ~1 mm of narrower hole under the bore.** The screw/insert match is
> exact, which means zero margin: an insert pressed a fraction proud, or a screw
> a tenth long, and the tip bottoms out and jacks the board up instead of
> clamping it down. The relief costs nothing and removes the only failure mode
> this arrangement has.

### 3. Cell swelling headroom — measure it after real dryer cycles

The corral constrains the cell in plan and leaves it free in thickness, which is
correct — a pouch swells in thickness and must never be clamped. But "free"
means free only until it reaches something:

```
cell underside        z 16.50
Feather top           z 15.05
                      --------
headroom               1.45 mm   ~19% thickness growth
```

Probably adequate, and the Feather is screwed to four bosses so it can carry the
load — but this is a number that should be *observed*, not assumed.

**Check it after a few weeks of real dryer cycles**, with the case opened and the
cell measured against its 7.5 mm original. If growth is tracking toward 1.45 mm,
the lever is `lid_h`, and it is cheap to change before five more are built.

---

## Routes, in the order you should actually use them

### Phase 0 — off-the-shelf box, hand-drilled

Two units to run the ThirdReality benchmark. **Do not design anything.** Buy a
Hammond 1551 or any ABS project box that fits, drill for USB-C, the button and the
LED, and glue magnets to the outside of one face with the accelerometer taped hard
against that same face inside.

$3–8 each, done in an evening. Ugly and completely adequate for answering the only
question that matters at this stage.

### Phase 1–2 — 3D printed, designed by you

10–30 units on other people's machines, plus the laundromat pilot. Now the
geometry matters: magnet pockets, an accelerometer boss on the mounting wall, the
antenna keepout, a button plunger.

- CAD: FreeCAD or OnShape, both free. This is a simple box; a weekend gets you there.
- Print at home in PETG, or order SLS nylon from JLC3DP / PCBWay / Craftcloud for
  roughly $5–15 a part at these quantities.
- Iterate cheaply. Expect three or four revisions, mostly about fit and the button.

**Start with the coupons in `enclosure/`, not with the box.** `gauges.scad`
generates two small test plates that settle the five dimensions the box design
depends on — the Feather hole spacing, the pilot diameter a printed boss needs,
the magnet press fit, the sensor pocket, and how far off nominal the printer
actually runs. Twenty minutes of print time against three hours for a box that
turns out to be scrap.

The reason this matters more for a printed box than for the LeMotech: a printed
enclosure has its standoffs printed *in*. The advice above about screwing the
board to nylon standoffs before bonding them exists precisely because bonded
standoffs must land within a fraction of a millimetre. A printed boss gets no such
second chance — it is right when the file is written or the part is landfill.

**Printing also dissolves the USB-versus-antenna conflict.** That clash is an
artefact of designing around an 82 mm off-the-shelf length. At 100 mm the port and
the antenna keepout both fit without trading against each other, and Option B
stops being a compromise that has to be verified by RSSI.

If you would rather not learn CAD, a freelancer will design a box this simple for
roughly $300–800. Worth it only if your time is genuinely more valuable.

### Phase 3+ — injection moulding

$3,000–8,000 tooling, then well under a dollar a part. **Do not do this before the
custom PCB.**

Which is the point worth ending on:

> **Do not spend real design effort on a case for two dev boards and a cable.**

That geometry is temporary. Phase 5 in `ROADMAP.md` collapses the Feather, the
LIS3DH and the charger onto one board, and the enclosure that fits it will share
almost nothing with the one you would design today — except the four principles
above, which carry over unchanged.

Cheap and quick now. Design it properly once, around the custom board, when the
laundromat pilot has told you whether a temperature sensor is going in it too.
