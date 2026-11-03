# Sequencing

Your instinct — home first, get the kinks out, then a commercial variant — is
right in shape. Two corrections to the order, both about dependencies rather than
effort.

---

## The two corrections

### 1. The commercial pilot is not a later stage. It is your test lab.

Health monitoring needs **20 cycles** before it says anything, and its claims are
currently unvalidated simulation (`HEALTH.md` §7). Real failures are the only thing
that fixes that, and failure rate scales with usage:

| Setting | Loads/week | 20-cycle warm-up | Real failures observed |
|---|---|---|---|
| Your house | ~3 | **7 weeks** | One every few years |
| One laundromat, 20 machines | ~2,000 | **under 2 days** | Several a month |

If the commercial pilot comes *after* you start selling, you sell the home product
on failure detection that has never seen a failure. Run the pilot **in parallel**,
at your own expense, in exchange for the data. That is the same argument
`BUSINESS.md` makes, sharpened by everything since. (Not "at cost" — see Phase 2
for why charging even cost is the wrong structure before certification.)

### 2. Your own dryer is one data point, and the product claims to work on any machine

"Get the kinks out" on your own machines validates that it works on *your*
machines. The entire pitch is universality. A top-loader with a 270-second soak, a
front-loader that walks on spin, a gas dryer, a stacked unit in a closet — these
have genuinely different vibration signatures, and the simulator only proves the
logic is sound, not that the thresholds generalise.

You need **5–10 different appliances** before selling, which means other people's
houses, not just yours.

---

## Revised sequence

### Phase 0 — Two units, your machines (2–4 weeks)

Build the washer and dryer units from `PARTS.md`. Run the head-to-head against the
ThirdReality sensor in `README.md`. 15 loads minimum.

**Kill gate:** if ThirdReality gets zero false alerts across 15 mixed loads, your
consumer differentiation does not exist. Stop, keep your two sensors, and go
straight to Phase 2 or stop entirely. This is a $20 answer to a $20,000 question,
which is why it comes first.

#### Enclosure decision — deadline 12 September 2026

Laundry runs once a week here, at weekends, so **every week the units are not
mounted costs a full week of baseline.** Health monitoring needs ~20 cycles
before it says anything.

`f64a80` is complete and working. It is waiting only on an enclosure, and the
printer is mid-rebuild — new belts, idlers and bearings arriving 6 Sep, plus a
PTFE liner to fix the clog that killed the last print.

**Decision: wait for printed enclosures, with a hard cut-off of Saturday
12 September.** If printed cases that fit are not in hand by then, mount both
units in the pre-modified LeMotech boxes instead and start collecting.

The reasoning for waiting rather than mounting temporarily: the baselines
characterise *this sensor, mounted this way, on this machine*. Changing the
enclosure changes the mechanical coupling, so migrating later means restarting
the twenty cycles regardless. A temporary mount buys nothing.

The reasoning for the deadline: the failure mode is not waiting one week. It is
waiting one week repeatedly, because the next fix is always nearly done.

**Prioritise `f55fa0`** when the Adafruit order lands (4 Sep). With both washer
and dryer collecting, the twenty cycles arrive in half the calendar time.

### Phase 1 — 5–10 units, other people's machines (4–8 weeks)

Friends, family, anyone with a machine unlike yours. Deliberately seek variety:
top and front loaders, gas and electric, stacked, old and new.

What you are looking for is not "does it work" but **how much per-machine tuning is
needed.** If every unit needs a custom quiet window, you have a product that needs
an installer. If the adaptive threshold and the 6-minute default cover 8 out of 10,
you have something shippable.

Capture a calibration CSV from each and run `replay.cpp` on all of them. That
collection is the most valuable thing you own at this stage.

**Careful here:** FCC obligations attach when you *market* a device, and free units
can still count. Talk to someone who knows before you hand units to strangers.

### Phase 2 — One local laundromat, in parallel (starts during Phase 1)

Not 60 machines. **One site, 5–10 machines**, chosen because it is close enough to
visit easily.

- `DUTY_PROFILE 1`, 6600 mAh packs — about 9 months at 20 loads/day
- **Or just use USB.** Ask about power before assuming you need battery; most
  laundromats have outlets for card readers and signage. Removing the battery
  variable from a pilot is worth more than the elegance of not needing one.
- Mount inside the cabinet: solves theft, tampering and the LiPo heat concern at
  once
- **You fund the units and you keep owning them. The laundromat pays nothing.**
  An earlier version of this line said "deploy at cost", which is worse than it
  sounds: charging even your own cost is still consideration, and consideration
  is what makes a deployment look like a sale. FCC obligations attach when a
  device is *marketed*, not when it is built or operated, and there is no
  hobbyist exemption for anything offered for sale. Units on loan for evaluation,
  with you retaining title, is the posture that keeps this pilot on the near side
  of that line — and it is the reason Phase 2 can run before certification while
  Phase 4 cannot.

  If the owner wants to contribute, take it as a discount against a later
  purchase, not as a payment now.

  You are buying failure data, not margin. Price it accordingly: at 5–10 units
  this is roughly **$150–450 of your own money** — about $21/unit on USB power
  (Feather, LIS3DH, cable, no battery) or ~$50 with the 6600 mAh pack, plus
  cases. That is the entire cost of finding out whether the health claim is real,
  against $14–26k to certify a product that assumes it is.

  **This is not legal advice.** An hour with a compliance consultant before the
  first unit goes in will confirm the structure, and costs a fraction of the test
  campaign. `BUSINESS.md` already says to get this checked properly.

**Ask about WiFi before anything else.** It is the likelier blocker than power, and
if the answer is bad you learn that for the price of a phone call rather than a
site visit with 10 sensors.

*This phase produces the only thing that makes the health features sellable.*

### Phase 3 — Sell home units (after Phase 1 completes and cert clears)

Gated on the money and the evidence, not the code. Nothing in this phase is a
development task — the firmware is done. What unlocks it is Phase 1 reporting
that the thresholds generalise to machines you have never touched.

**Still on the C6 Feather.** The custom board is Phase 5 and needs volume that
only this phase creates. Do not reorder these two questions.

| Item | Cost |
|---|---|
| FCC Part 15B testing, finished assembly | $3,000–8,000 |
| ISED Canada | $1,000–2,000 |
| Initial inventory, 500 units | ~$6,000 |
| Enclosure, SLS nylon at $5–15/part — **not tooling, see below** | $2,500–7,500 |
| Product liability insurance | $500–1,500/yr |
| Photography, listing, packaging design | $1,000–3,000 |
| **Total before unit one ships** | **~$14,000–26,000** |

#### The $49 retail price does not survive this phase — check this first

`BUSINESS.md` builds a ~$12 landed COGS and a ~$25 contribution at $49 retail.
**Those are Phase 5 economics.** Read the line items: a $2.00 pre-certified
module, a $0.80 PCB, $2.50 of PCBA, a $1.50 injection-moulded case. Every one of
those requires the custom board and the tooling this phase does not have.

What a Phase 3 unit actually costs, from `COSTS.md`:

| | Today | Phase 5 assumption |
|---|---|---|
| Board + sensor + battery + cable | **$33.35** | $4.60 |
| Enclosure | $5–15 SLS | $1.50 moulded |
| Adapter, magnets, packaging | ~$3.40 | ~$3.40 |
| **Per unit** | **~$42–52** | **~$12** |

Volume pricing improves the battery and trims the boards, but not by a factor of
four. Against $49 retail less Amazon's ~15% referral and ~$4.50 FBA — about
$37 net — **a dev-board unit sold that way loses money on every sale.**

Three ways out, and they are not mutually exclusive:

1. **Sell direct rather than through FBA.** Recovers ~$11.85 a unit immediately
   and fits Model A in `BUSINESS.md`, which already describes the target as a
   small, technical, price-tolerant market.
2. **Price Phase 3 at what it costs.** $89–99 direct to a few hundred technical
   buyers is a coherent product; $49 on Amazon is a different business that
   needs the Phase 5 board to exist first.
3. **Treat Phase 3 as a paid pilot, not a product launch.** Accept near-cost
   units in exchange for the volume and the field data that justify the board.

What does *not* work is spending $14–26k on certification and inventory against
a price that assumes hardware you have not built yet. **Resolve the price before
booking a test lab.**

Do not spend any of this until Phase 1 says the thresholds generalise.

#### Certification is two obligations, not one

This distinction is the largest single saving available and it is easy to get
backwards.

- **Intentional radiator (Part 15C) — inherited.** A pre-certified radio module
  carries its own approval and your product can rely on it under modular
  approval, *provided* you follow the module's integration rules exactly. This
  is the expensive half and you skip it. See Phase 5 for the antenna keepout
  that this depends on.
- **Unintentional radiator (Part 15B) — owed.** The finished assembly radiates
  as a system and has to be tested as one. **The Feather having an FCC ID does
  not cover your product.** A dev board inside a case you sell is your product,
  and it is what gets tested.

**Obligations attach when you market, not when you manufacture.** Assembled
units, kits and bare boards all trigger them; there is no hobbyist exemption for
anything offered for sale. Get this checked properly before a listing goes live,
and re-quote the figures above — they are estimates, not quotes.

#### Two compliance items that are not about radio

- **Mains safety — already handled, keep it that way.** The BOM buys in a
  UL-listed USB adapter rather than including a power supply. That deliberately
  keeps mains-side electrical safety certification off this project entirely.
  Do not "save" $2 by bundling an uncertified adapter.
- **Lithium battery shipping — UN38.3, and it is not in the budget above.**
  Cells need UN38.3 test documentation to travel by air, and carriers and
  fulfilment centres will ask for it, usually at the worst possible moment.
  Amazon FBA will want it before accepting inventory. Get the report from the
  cell vendor; this is not something to test yourself.

#### Do not tool the enclosure in this phase

An earlier version of this table carried $3,000–8,000 for injection mould
tooling, which directly contradicts `ENCLOSURE.md`: *do not injection mould
before the custom PCB*. Phase 5 collapses the Feather, the LIS3DH and the
charger onto one board, and the case that fits it shares almost nothing with
today's geometry. Tooling here buys a mould that Phase 5 throws away.

SLS nylon from JLC3DP or PCBWay at $5–15 a part costs comparable money across
500 units, but it is variable rather than sunk, carries no write-off, and lets
the geometry keep moving while you are still learning what it needs to be.

**Tool once, at Phase 5** — when the board is final and the laundromat pilot has
said whether a temperature sensor is going in it.

#### Claim only what you have validated

Sell the done-alert, the cycle-length reporting and the reminders — all proven
by then. Ship health monitoring as clearly-labelled advisory until Phase 2 has
caught a real failure. `HEALTH.md` already separates advisory from warning for
exactly this reason.

**Never market this as fire safety.** It is not listed, certified or tested to
any safety standard; it infers restriction indirectly from cycle duration; and
it needs roughly 20 cycles before it says anything at all. "Your dryer is
working harder than it used to, check the vent" is true, useful and defensible.
Anything stronger is a product liability exposure that outlives the sale.

### Phase 4 — Commercial product, if Phase 2 earned it

Only if the laundromat pilot produced real detected failures and the owner wants
to pay. Then: `DUTY_PROFILE 1` as standard, Thread instead of WiFi, flash
encryption and possibly Secure Boot on that batch, and the subscription that funds
whatever cloud you add.

### Phase 5 — Custom board

Right instinct, and the right place in the order. Two things decide *when*:
volume, and knowing your requirements. Do not start before Phase 1 finishes, and
ideally not before Phase 2 has reported.

**Why it is worth doing**

| | Dev boards | Custom board at 1k |
|---|---|---|
| BOM | ~$41 | ~$12–15 |
| Size | Two boards plus a cable | One, enclosure-shaped |
| Assembly | Manual per unit | Panelised, machine-placed |
| Anti-clone | Software only | Hardware you can check for |

Cost is the driver. At a few hundred units the assembly labour alone justifies it.

**Use a pre-certified module. This is the money decision.**

Design around the **ESP32-C6-MINI-1** module rather than a bare ESP32-C6 chip.
The module carries its own FCC/ISED intentional-radiator approval, which your
product can inherit under modular approval. You still need Part 15B unintentional
radiator testing on the finished board, but you skip the expensive Part 15C radio
testing entirely — thousands of dollars and weeks.

The catch: modular approval only holds if you follow the module's integration
rules **exactly**, especially the antenna keepout. Violate it and you are back to
full radio certification.

**Antenna placement is the number one custom-board mistake.** Copper, ground pour
or battery under the module's antenna area destroys range. A laundry room is
already RF-hostile — often a basement, often behind a steel appliance. Give the
antenna a board edge and respect the keepout to the millimetre.

**What goes on it**

- ESP32-C6-MINI-1
- LIS3DH, with **INT routed to a GPIO** — no longer optional; that wire is the
  difference between 5 months and 2.8 years of battery
- Charger (MCP73831 or BQ24074) and MAX17048 fuel gauge
- JST-PH battery connector, USB-C
- Mounting features for magnets, designed in rather than glued on
- **Possibly a temperature sensor** — see the dependency note below
- Optionally a crypto element or provision for an eFuse-backed check
- **A 3-pin JST-PH broken out to two LP GPIOs** — see below

**Add a 3-pin JST-PH for simple digital accessories.**

STEMMA QT makes *I2C* sensors genuinely plug-and-play, which is what makes the
"one node plus accessories" model in `BUSINESS.md` work. But simple digital
sensors are not I2C and cannot use it: a leak detector, reed switch or float
switch is a transistor with three pins whose output must land on a **GPIO**, and
there is no GPIO on a STEMMA QT connector — only SDA, SCL, 3V and GND.

So today, adding the water sensor to a unit means soldering three wires. On a
custom board it costs one connector and a few traces, and every simple digital
accessory becomes plug-in instead.

Requirements, both of which come from hard-won firmware experience:

- Wire it to **LP GPIOs (0-7)**, because only those can serve as `ext1` deep-sleep
  wake sources. A digital accessory that cannot wake the board is nearly useless
  on a battery unit — it would only be noticed on the next timer poll.
- Feed its 3V from the **always-on rail**, not the switched one. A sensor with no
  power cannot raise an interrupt; that is precisely the mistake that made motion
  wake silently do nothing for two days.

Two pins on the connector means a unit can carry a leak sensor *and* something
else without a second connector.

This matters more than it sounds, because leak detection may be the more
compelling half of the product — see `BUSINESS.md` §7c.

**Realistic cost and time**

| | |
|---|---|
| Design, if you do it in KiCad | Your time |
| Design, contracted out | $2,000–5,000 for a board this simple |
| Assembled prototypes, 5–30 (JLCPCB/PCBWay) | $300–800 |
| Assembled at 500–1,000 | $3–5/unit |
| Enclosure tooling | $3,000–8,000 |
| Per spin, including shipping | 6–10 weeks |

**Budget for three spins.** First boards essentially never ship. Two is lucky.

**The dependency that should hold you back**

`HEALTH.md` §7 names the highest-value hardware addition available: a temperature
sensor, to tell a clogged vent from a failing heating element. Both currently look
identical — cycle times get longer — and separating them turns "check your vent"
into a specific diagnosis.

That is a $2 part **if it is on the board**, and a respin if it is not. Phase 2 is
what tells you whether it earns its place. Designing the PCB before the laundromat
pilot reports is how you buy yourself a fourth spin.

**One thing that will not be a problem**

Pin assignments are already abstracted in `config.h`, so a custom board is a
config change rather than a firmware rewrite:

```c
#define PIN_SDA 19        // whatever you route
#define PIN_SCL 18
#define PIN_LED 15
#define MOTION_WAKE_PIN 0
#define PIN_FACTORY_RESET 9
```

That was the point of keeping the pins in one file.

---

## What changes between the two variants

Everything below is already implemented and switchable. There is no second
codebase, which is the point of having done it this way.

| | Home | Commercial |
|---|---|---|
| `DUTY_PROFILE` | 0 | 1 |
| Battery | 2000 mAh, ~2.8 yr | 6600 mAh, ~9 mo at 20 loads/day |
| Power | Battery or USB | USB if reachable, battery if not |
| Mounting | Side panel, magnets | Inside cabinet |
| Network | Customer WiFi | Thread to your gateway (not yet built) |
| Updates | Portal upload | `fleet_ota.py` |
| Attestation | Optional | On |
| Flash encryption | No | Consider |
| Health warm-up | ~7 weeks | ~2 days |

---

## The dependency that decides everything

```
  Phase 0 benchmark ──▶ is there a product at all?
        │
        ▼
  Phase 1 (many machines) ──▶ do the thresholds generalise?
        │                            │
        │                            ▼
        │                     Phase 3: sell home units
        ▼                            │
  Phase 2 (laundromat) ──▶ real failure data
        │                            │
        │                            ▼
        │              Phase 4: commercial product
        │                            │
        └────────────┬───────────────┘
                     ▼
        Phase 5: custom board
        (needs volume from 3, and the sensor
         decision from 2, or you respin)
```

Phase 2 sits on the critical path twice: for the most valuable claim you have, and
for knowing what to put on the board. It should not wait.

---

## Honest summary

Your plan works. The change is that the laundromat is not the last step — it is
the step that turns unvalidated simulation into evidence, and it runs alongside
the home work rather than after it.

And the phase that will actually kill this if it is going to be killed is Phase 0,
which costs $20 and three weeks. Do that before reading any of the rest again.
