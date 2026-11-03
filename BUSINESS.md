# From project to product

Notes on whether this becomes a business, and which kind. Written to be useful
rather than encouraging.

I'm not a lawyer or an accountant, and every cost figure below is an estimate you
should verify with actual quotes before committing money. Certification pricing
in particular varies wildly between labs.

---

## 1. The honest market read

**A purpose-built product already existed and died.** SmartDry was a WiFi sensor
with temperature, humidity, and motion detection that mounted inside any dryer and
pushed to its own app. Connected Life Labs shut down and killed the servers on
30 September 2022, bricking every unit in the field. A class-action investigation
into the shutdown was still active as of July 2026.

Read the failure carefully, because it wasn't a demand failure. People liked the
product enough to be angry when it died. It was a **business model** failure: a
one-time ~$50 hardware sale cannot fund cloud infrastructure and app maintenance
indefinitely. The unit sold once; the server bill arrived monthly, forever.

**What's actually on the market now:**

| Option | Reality |
|---|---|
| Generic Zigbee vibration sensors (ThirdReality ~$16–21, Aqara ~$20) | Work well, but require a hub and DIY automation |
| Energy-monitoring smart plugs | Washers only — no plug handles a 240V/30A dryer |
| Built-in appliance features (Samsung SmartThings, Whirlpool/Maytag + Google Assistant on 2016+ models) | Only your brand, only new machines |
| Whole-home energy monitors (Sense, Emporia) | Appliance disaggregation is unreliable |

**The gap:** nothing currently sold is hub-free, purpose-built, universal, *and*
has its own app. That's a real gap. It's also exactly the space SmartDry occupied.
A gap that a funded company already fell into is not automatically an opportunity.

---

## 2. Who actually has this problem

Ranked by how badly they need it and how reachable they are:

1. **Renters and apartment dwellers with in-unit laundry they don't own.** Cannot
   buy a smart machine. Cannot modify wiring. Often can't install a hub.
   Strongest consumer segment.
2. **Small landlords and property managers with shared laundry rooms.** Different
   problem entirely — they want to know if a machine is *broken*, not if a load
   is done. See §5; this is probably the better business.
3. **Large households.** Nice-to-have, price sensitive, low urgency.
4. **Home Assistant hobbyists.** Already solved this for $20. **Do not build a
   business aimed at them** — but they're your best beta testers and the best
   audience for the open-source version.

Note who's missing: anyone who just bought a smart washer. That segment shrinks
every year as connected appliances become standard. Your addressable market has a
built-in decay rate, and that should affect how much you're willing to invest.

---

## 3. Unit economics

Rough BOM at ~1,000 units. Verify with real quotes.

| Line | Est. cost |
|---|---|
| ESP32-C3-MINI-1 module (pre-certified) | $2.00 |
| LIS3DH accelerometer | $1.20 |
| PCB, 2-layer, small | $0.80 |
| Passives, connector | $0.60 |
| Enclosure, injection-moulded (after tooling) | $1.50 |
| Magnets + adhesive | $0.40 |
| USB adapter + cable (UL-listed, bought in) | $2.00 |
| Packaging + insert | $1.00 |
| PCBA assembly | $2.50 |
| **Landed COGS** | **~$12** |

**This is the Phase 5 steady state, not what you can build today.** Every line
above depends on the custom board and the tooling that comes with it. A unit
built on dev boards costs **~$42–52** (`COSTS.md`: $33.35 of board, sensor,
battery and cable alone, plus an SLS case). The $49 price below therefore
describes the business *after* Phase 5, and selling dev-board units into it
loses money on every sale. See Phase 3 in `ROADMAP.md`.

At a **$49 retail** price:

| | |
|---|---|
| Retail | $49.00 |
| Amazon referral fee (~15%) | −$7.35 |
| FBA fulfilment | −$4.50 |
| COGS | −$12.00 |
| **Contribution margin** | **~$25 (51%)** |

That looks fine until you add the things that aren't per-unit:

| One-time / fixed | Est. |
|---|---|
| FCC Part 15B testing (unintentional radiator; the module carries its own 15C intentional-radiator approval if you follow its integration rules) | $3,000–8,000 |
| ISED Canada | $1,000–2,000 |
| Injection mould tooling — **Phase 5, not Phase 3.** `ENCLOSURE.md` says do not mould before the custom PCB; use SLS nylon at $5–15/part until then | $3,000–8,000 |
| Lithium battery UN38.3 test report — obtain from the cell vendor; FBA and air carriers will ask | vendor-supplied |
| Initial inventory, 500 units | ~$6,000 |
| Product liability insurance | $500–1,500/yr |
| Photography, listing, packaging design | $1,000–3,000 |
| **To first 500 units shipped** | **~$15,000–25,000** |

At $25 contribution you need roughly **600–1,000 units sold just to break even on
setup**, before paying yourself anything. That's the real number to sit with.

**Important:** FCC obligations attach when you *market* a device, not when you
manufacture one. Selling assembled units, kits, or bare boards all trigger
requirements — there's no hobbyist exemption for products offered for sale. Get
this checked properly before listing anything.

---

## 4. Three viable models

### A. Local-first hardware, no cloud, no servers

Sell the device. Notifications go out via ntfy, a user-supplied webhook, MQTT, or
Home Assistant. You run **nothing**. Zero recurring cost means it can never be
cloud-bricked, and you can say so in your marketing — which is a genuine
differentiator given SmartDry.

- Market: small, technical, price-tolerant
- Support burden: low
- Failure mode: never dies, just stays small
- Realistic outcome: a few hundred units a year, meaningful side income, no
  employees

This is the model most likely to still exist in five years.

### B. Sell into an existing ecosystem

Build a **Matter** device (ESP32-C6 does Matter over WiFi and Thread) or a Zigbee
device. Then Apple Home, Google Home, Alexa, and SmartThings handle the app,
notifications, and account management. You ship hardware and never operate a
server.

Strategically this is the best answer to SmartDry's problem: the ecosystem is the
cloud, and it outlives you.

The blocker is certification cost. Connectivity Standards Alliance membership plus
Matter product certification runs into the thousands per year — get a current quote
before you plan around this. Zigbee is cheaper to reach but reintroduces the hub
requirement you were trying to eliminate.

### C. Cloud, app, subscription

Highest ceiling, and the model that killed SmartDry. Only defensible if you charge
recurring revenue, and consumers will not pay a monthly fee to be told their
laundry is done. Skip this for consumer. It's the right model for §5.

---

## 5. The B2B angle, which is probably the actual business

Shift the customer from *the person doing laundry* to *the person who owns the
machines*.

Apartment laundry rooms, student housing, and laundromats have problems worth
paying for monthly:

- Which machines are in use right now (residents want this; reduces trips)
- Which machine is **broken or not being used** — currently discovered by
  complaint
- Utilisation data to decide whether to add a machine
- **Early failure detection from the vibration signature.** This is now built and
  validated in simulation — see `HEALTH.md`. A clogging dryer vent shows up as
  cycle-time creep roughly 64 loads before the restriction matures; a developing
  roller flat spot shows up in the vibration spectrum at 16% of its end state.
  No vibration sensor on Amazon offers anything like this.

  The commercially relevant framing: NFPA attributes about one-third of dryer
  fires to failure to clean, and a further 28% to mechanical failure. Those are
  the two things this detects. For a property manager carrying fire risk across
  40 units, that is a different conversation from "your laundry is done".

Why this works where consumer doesn't:

- Recurring revenue funds the cloud, so the SmartDry failure mode is solved
- Per-site deployments of 4–40 units instead of 1
- A property manager saving one service call pays for a year of subscription
- Buyers are reachable — you can literally walk into buildings

Do the competitive research before getting excited. Machine-status and
payment-system vendors already serve this market, some with monitoring built in.
Find out what they charge, what they don't do, and whether predictive maintenance
is genuinely unserved or just unmarketed.

**The gating problem is validation, not code.** Every performance number in
`HEALTH.md` comes from a simulation whose fault model I wrote. To sell predictive
maintenance you need machines that actually failed, with dates — and no such
dataset exists for consumer appliances. This is the real reason to go B2B first:
a laundromat with 30 machines generates real failures monthly, which is both your
first customer and your only realistic path to a validated claim. Deploy at your
own expense in exchange for the data — **not** "at cost". Until the device is
certified, charging even your own cost is consideration, and consideration is
what turns a pilot into a sale. Retain ownership; units are on loan for
evaluation. See Phase 2 in `ROADMAP.md`.

---

## 6. Next 90 days

Sequenced so that each step is cheap and produces a real answer.

**Weeks 1–4 — Build and measure.** Two units. Run the 15-load benchmark in
`README.md` against the ThirdReality sensor. Fill in the scorecard honestly.

*Decision gate:* if the ThirdReality gets zero false alerts across 15 mixed
loads, the consumer differentiation you were counting on doesn't exist. Stop, keep
your two sensors, and go straight to §5 or stop entirely. This is the cheapest
possible kill signal and it's why the benchmark comes first.

**Weeks 5–8 — Publish and measure demand.** Open-source the repo. Post the
benchmark results to r/homeassistant, r/smarthome, and Hacker News. Lead with the
data — "here's why vibration sensors false-alarm on washers, with measurements" is
a post people actually read and share.

Watch for: GitHub stars, "where can I buy one" comments, people asking for a
battery version. Add an email signup. **Do not** pre-sell.

*Decision gate:* fewer than ~200 people expressing buying intent means the
consumer market is a hobby, not a business.

**Weeks 9–12 — Test the B2B thesis in parallel.** Talk to five property managers
or laundromat owners. Don't pitch; ask what breaks and what it costs them. Ask
what they currently pay for machine monitoring.

This costs nothing but nerve and is the highest-information activity on the list.

---

## 7. Kill criteria

Write these down now, while you're objective:

- ThirdReality performs as well as your build across 15 loads → no consumer product
- Fewer than 200 expressions of interest after publishing → no consumer product
- No property manager will take a second meeting → no B2B product
- Certification quotes exceed $15k → reconsider scope, ecosystem route, or B2B
  only (where you can amortise across a site)
- You've spent 6 months and not shipped a unit to a stranger → the project has
  become the point, which is fine, but stop calling it a business

## 7b. If it never reaches a laundromat

Worth answering directly, because the honest answer is not "you lose a segment".

### Home-only can be a good small business

- **The no-hub position is genuinely ownable.** Every competing sensor is
  hub-gated — established the hard way when a ThirdReality could not be bought for
  the benchmark without also buying a Zigbee coordinator. "$20 sensor" actually
  means "$20 sensor, plus a hub, plus an evening". Nobody is competing on removing
  that.
- **SmartDry's customers are a real, motivated audience** with a specific
  grievance, and this product is the direct answer to it.
- **Detection quality is measurably better**, though whether a buyer can perceive
  that before purchase is a different question.

### But fault detection is worth almost nothing at home

This is the part that decides it. A home machine fails perhaps once a decade.
`HEALTH.md` needs 20 cycles of warm-up — around seven weeks at three loads a week —
before it will say anything at all. A customer would own the sensor for *years*
before it fired once.

You cannot sell that at the point of purchase. The buyer cannot feel a benefit they
might receive in 2033.

So home-only quietly reduces the product to done-alerts, where the comparison is
a $60–70 device against a $20 one. The no-hub argument carries that, but only for
customers who already understand why hubs are annoying — and most do not learn that
until after they have bought one.

### The dependency that is easy to miss

**A laundromat is not a second market. It is the only place the health claims can be
validated.**

| | Home | Laundromat |
|---|---|---|
| 20-cycle warm-up | ~7 weeks | under 2 days |
| Real failures observable | one per decade | monthly across 30 machines |
| `fault_found` labels collected | perhaps one in five years | dozens per year |

`DATA.md` calls `fault_found` the single most valuable field in the dataset, and it
is the only thing that converts `HEALTH.md`'s simulated numbers into a claim that
can go on a product page. Without commercial deployment that field stays empty
essentially forever.

So losing laundromats does not cost a segment. **It costs the ability to prove the
differentiator — including to home customers.** Everything else about the product
is achievable with a $20 sensor and a hub.

### The gate that actually decides the home market

Not the laundromat. **Phase 1.**

Phase 0 answers whether detection works. Phase 1 — ten units on other people's
machines — answers whether *setup* works for someone who is not you. That is the
real consumer gate, because support time is what destroys hardware margins at this
price. If non-technical people cannot get through the captive portal unaided, home
retail is dead regardless of how good the algorithm is.

It is also cheap and close: ten units, ten friends, and you will know.

### Honest summary

Home-only: a plausible side business, unlikely to be a company. Commercial: where
both the money and the evidence are. And the evidence is the part that is hard to
replace, because you cannot buy it later.

## 7c. The hub-free ecosystem idea — parked, but worth writing down

The laundry sensor is one application of something more general that already
exists: **a battery-powered WiFi sensor node that needs no hub.** The firmware
already does provisioning, a setup portal, MQTT with Home Assistant discovery,
ntfy push, deep sleep, battery management and OTA. Swapping the LIS3DH for a
different sensor is a firmware variation, not a new product.

**Why hub-free is a real differentiator.** Cheap sensors use Zigbee or Z-Wave
precisely because WiFi destroys batteries. Nobody sells a hub-free WiFi sensor
ecosystem because making one last more than a few months is hard. Motion wake,
20 uA deep sleep and removing an indicator LED nobody else would have thought
about are exactly that problem, solved. That is the moat, and it is not obvious
from the outside.

**No app is needed, and building one is a trap.** ntfy is already the app — free,
existing, and the firmware generates a per-unit topic. Home Assistant covers the
enthusiast tier via MQTT discovery. An own-brand app costs $99/yr (Apple) plus
$25 one-off (Google), plus store review cycles, plus breakage on every OS
release, plus a backend for push tokens, plus support mail from people whose
notifications did not arrive. That is a permanent operating cost bolted onto a
problem already solved for nothing.

**The number that decides viability is certification, not engineering.** FCC is
**per product**, so a five-sensor "whole home kit" is five certification
exercises rather than one. That single fact argues for the fewest SKUs possible.

### Design note: one SKU plus accessories beats a product family

Rather than separate soil, temperature and leak products, ship **one node** and
let the STEMMA connector carry accessories. A soil probe with no radio in it
needs no certification and becomes a $10 add-on. One inventory item, one firmware
build, one manual, one FCC file. Modularity is free — it is what the connector
standard exists for.

### Design note: name readings honestly rather than hiding them

A combined soil + air sensor reports air temperature at the *plant*, which is
only room temperature if the plant happens to sit in open room air. On a
windowsill it measures sun and cold glass.

**Resolution: leave the reading enabled, label it "plant temperature", and keep a
toggle for anyone who wants less noise.** Honest naming removes the footgun
outright, so the toggle is a preference rather than a correctness measure and
there is nothing a user can get wrong by ignoring it. Preferred over defaulting
it on with a manual warning to disable it near windows — most people never read
the manual, so the default is what ships.

### The strongest version of this: leak detection on the same unit

**Nobody urgently needs telling their laundry is done.** It is a convenience, and
convenience is a weak reason to buy — which is most of what §1 concludes about
the home market.

**People do buy flood alarms.** A burst supply hose is mains pressure, runs for
hours while nobody is home, and costs thousands. That is a fear purchase, and
fear purchases convert.

The same unit can do both, on hardware that already exists:

- The **4965 water sensor** is a digital output that goes high when wet
- `esp_sleep_enable_ext1_wakeup_io()` takes a **bitmask**, so the LIS3DH INT line
  and the water sensor can share one wake source
- Water bridges the traces, the pin goes high, the unit wakes **immediately** and
  alerts. No polling, no latency, no extra power while dry

So the pitch stops being "it tells you when the washing is done" and becomes
**"it watches your washing machine"** — cycle notifications, failure trending,
and a flood alarm. Same board, same enclosure, same certification, one $4 sensor.

That reframing may matter more than anything else in this section. It turns a
nice-to-have into a thing with a reason to exist, and it does it without a second
product or a second FCC file.

**Two engineering questions before believing it:**

1. The sensor must sit on the always-on 3.3 V rail to be able to wake anything,
   so it adds continuous quiescent draw against a ~20 uA budget. Measure it. This
   is the same trap as the breakout's indicator LED, which drew 500x the sensor
   it indicated.
2. The wake pin must be an LP GPIO (0-7 on the C6), same constraint as
   `MOTION_WAKE_PIN`.

### Sequencing

**This is parked, not cancelled.** Six laundry units across three households, and
zero cycles of baseline data so far. Whether the health baselines generalise
across different appliances is the assumption everything else rests on, and
expanding scope before answering it is the standard way good projects die.

The leak-detection variant is the exception worth prototyping early, because it
is one $4 part and a bitmask change, and because it may change what the product
*is* — which is worth knowing before Phase 0 concludes rather than after.

Revisit the rest after Phase 0 reports.

## 8. The likeliest good outcome

Realistically: the open-source project earns you reputation and a few hundred
happy users, and either that's satisfying on its own, or one of the property
managers you talk to in week 10 says "could you tell me when machine 4 is about to
break?" — and *that's* the business, and it looks nothing like the $49 Amazon
listing you started out imagining.

Build the two sensors first. The benchmark data decides everything else.
