# Parked ideas

Deliberately not built. Recorded so the reasoning survives, and so the deferred
items scattered through the other documents live in one place.

---

## The one rule that keeps all of this safe

**The free, local tier must never depend on anything you operate.**

Every idea below is additive. If a paid service, an app or a server disappears —
because you sold up, got bored, or ran out of money — a deployed unit must fall
back to what it does today: detect the cycle, push to ntfy or the customer's own
MQTT, keep logging. Degraded, not dead.

`BUSINESS.md` opens with SmartDry bricking its entire installed base when the
servers went dark, and every decision since has been aimed at not repeating it.
A paid tier is fine. A paid tier the device *needs* is the same mistake wearing a
subscription.

Concretely, anything added later has to pass: **unplug your infrastructure — does
a customer's sensor still tell them their laundry is done?** If no, redesign it.

---

## Hybrid paid tier with a separate app

The idea: keep the current local product as the free tier, add a paid layer with
an app on top. Worth doing eventually; the shape matters more than the timing.

### What each audience actually wants

These are different enough that one app for both is probably wrong:

| | Wants | Willing to install an app? |
|---|---|---|
| Home owner | "my laundry is done" | Already has ntfy or Home Assistant. Marginal gain |
| Laundromat **owner** | Which machines are broken, utilisation, maintenance history | **Yes** — it is their business |
| Laundromat **resident** | Is a machine free right now | **No.** Nobody installs an app for a laundromat they visit weekly |

That third row is the useful insight. The instinct is "residents get the app", but
app-install friction for an incidental weekly errand is brutal. A **QR code on the
wall pointing at a mobile web page** would get far better adoption than anything
in an app store, costs nothing to distribute, and needs no account.

So the likely shape is not one app but two surfaces:

- **Owner**: real dashboard, paid, subscription. Faults, utilisation, work orders.
  This is where money is, because a saved service call pays for a year.
- **Resident**: QR to a status page. Free to them, and part of what the owner is
  buying — it reduces "is this one broken?" complaints.

### Two ways to build the paid layer

**Cloud relay.** Devices publish to your broker, app reads from it. Conventional,
works over cellular, gives you fleet visibility. Costs a server forever — but
crucially, only the *paid* tier depends on it. Containment is what makes this
acceptable where a licence check was not.

**Local gateway.** A small box on site (or their existing Home Assistant)
aggregates, and the app reaches it over the LAN or a tunnel. No recurring
infrastructure, and it fits the Thread/802.15.4 path the ESP32-C6 was chosen for.
Harder for a resident on cellular to check remotely, which matters less once you
accept the QR-page idea, since they are standing in the room.

Leaning gateway-first: it preserves the "nothing to shut down" property, and the
gateway is a physical thing you can charge for.

### What would need building

Not now, but so the size is known:

- Owner dashboard (web first — an app can wrap it later)
- Resident status page, served locally, reachable by QR
- Aggregation: broker or gateway
- Accounts and billing, which is the part that turns this from a project into a
  company with obligations
- The Thread/Matter transport, currently unimplemented

### When to revisit

After Phase 2 in `ROADMAP.md`. The laundromat pilot tells you whether an owner
will pay at all, and for what. Building a dashboard before someone has asked for
one is the classic way to spend six months on the wrong feature.

---

## Everything else deferred, with why

| Idea | Where it came from | Trigger to revisit |
|---|---|---|
| **Temperature sensor** — tells a clogged vent from a failing element, the highest-value hardware addition available | `HEALTH.md` §7 | Before the custom PCB, or it costs a respin. 9 spare bytes already reserved in the log record. Firmware spec: `docs/sht40-temp-humidity-spec.md` |
| **Raw waveform capture** for `fault_found` cycles — a real failure's 1024-sample burst is precious training data | `DATA.md` | First confirmed real fault at the pilot. On-demand dump endpoint spec: `docs/burst-dump-spec.md` |
| **Cycle-phase segmentation** — some faults only appear during drain or spin, roughly doubling the detectable list | `HEALTH.md` §7 | Once the basic features are validated |
| **Thread / Matter transport** — the reason the C6 was chosen; ecosystems handle notifications and outlive you | `PARTS.md`, `BUSINESS.md` | **Moved up.** See below |
| **Portal feedback buttons** — ground-truth labelling currently requires MQTT, which the target customer does not have | `DATA.md` | Before Phase 1. It is the only part of data collection that assumes a hub |
| **Customer-changeable password** | This question | The commercial pilot, not home. See below |
| **eFuse HMAC attestation** — the version that actually resists cloning | `SECURITY.md` | When clones are demonstrably costing money |
| **Flash encryption / Secure Boot** | `SECURITY.md`, `OTA.md` | The commercial batch, not the first one |
| **MQTT over TLS** | `SECURITY.md` finding 6 | Before any deployment on a network you do not control |
| **Staged OTA rollout** — currently one unit or all of them | `OTA.md` | Above roughly 20 units in the field |
| **Privacy notice** — laundry timing reveals when a household is home | `DATA.md` | Before collecting data from anyone who is not a friend |
| **Automatic collection from homes** | `DATA.md` | Probably never, deliberately. Needs a server |

---

## Why Thread moved up

It was parked behind two distant triggers: a CSA certification quote, or a
laundromat with unusable WiFi. A third and nearer one has appeared.

**The competition is entirely hub-gated, and that is the market position.** Every
current off-the-shelf laundry vibration sensor needs a hub — ThirdReality, Aqara
and SmartThings are Zigbee, the usual alternatives are Z-Wave. The only WiFi
product that ever did this, Wink's Spotter, is dead, as is SmartDry. "Buy a $20
sensor instead" actually means "buy a sensor, buy a hub, and set up Home
Assistant." That gap is the product.

It also means **the off-the-shelf benchmark is not casually reachable.** Running
the ThirdReality comparison in `README.md` costs a Zigbee coordinator and a
weekend if you are not already on Zigbee. That does not block Phase 0 — a notebook
and a stopwatch give better ground truth than a competitor does — but the
head-to-head is a Phase 1 exercise, not a day-one one.

**And Thread is already reachable in a Google Home house.** Nest Hub 2nd gen, Nest
Hub Max, Nest WiFi Pro and the Google TV Streamer all have Thread border routers
built in. So the 802.15.4 radio that justified the C6 has infrastructure waiting
for it, in the ecosystem the developer actually lives in. Dogfooding in the target
ecosystem is worth more than either original trigger.

Certification is still the gate on *selling* a Matter device. It is not a gate on
building one and running it at home, which is where the learning is.

---

## Letting the customer change the password

Worth building, worth not building yet, and the design matters more than the timing.

### Why home barely benefits

The threat is someone who has seen the label. But anyone who can read the label is
standing at the machine, and anyone standing at the machine can hold the BOOT
button and factory-reset it. **Physical access already defeats the credential**, so
rotation protects one narrow case: a person who photographed the label once and
later wants LAN access without going back.

### Why a laundromat does

Labels sit on devices in a public room. Staff turn over, contractors pass through,
customers photograph things. That is a genuine rotation case — and it lands in the
same phase where `PARTS.md` already recommends mounting inside the cabinet against
theft, which hides the label as a side effect.

### Rotate the web credential, not the access-point one

The password currently protects two surfaces with very different exposure:

| Surface | Reachable from | Already gated by |
|---|---|---|
| WPA2 setup AP | Radio range, and only in setup or maintenance mode | A physical button press |
| Digest auth on the LAN | Anywhere on the network | Nothing but the password |

Only the second needs rotating. Leaving the AP password fixed at the label value
means a changed password can never invalidate the printed label for setup, which
removes the worst failure mode before it exists.

### NIST guidance applies here, and only here

The generated password is not a "memorized secret" in NIST SP 800-63B terms — it is
randomly generated, which the guidance holds to a much lower bar precisely because
entropy is guaranteed rather than hoped for. At 16 characters from 31 symbols it is
79 bits and clears everything comfortably.

**The moment a customer types their own, that changes.** The 15-character minimum
exists because humans pick predictable things, so length has to compensate. So if
this feature is built:

| Rule | Why |
|---|---|
| **Minimum 15 characters** for a customer-chosen password | The 2026 guidance figure, and it applies to exactly this case |
| **No composition mandates** | Do not require an uppercase and a symbol. It pushes people to `Password1!` and the guidance now explicitly advises against it |
| **Accept up to 63 characters** | WPA2's ceiling, since this password also protects the access point. Long passphrases must fit |
| **Accept spaces and any printable character** | Rejecting them blocks passphrases, which are the thing worth encouraging |
| **Show the generated password as the alternative** | The best outcome is a customer who reads the label rather than inventing something weaker |

**Breach screening is not possible here** and should be documented rather than
faked. It needs either a wordlist too large for the flash or an API call to a
service the device must not depend on. The mitigation is the 15-character floor plus
the fact that this credential is LAN-scoped, not an internet-facing account — a
password reused from a breached site is far less exposed on a device that only
answers on the local network.

### Three rules if it gets built

1. **Factory reset restores the label password.** The router model, and the only
   sane recovery path — otherwise a forgotten custom password permanently bricks
   the admin surface. The current NVS layout already supports this: the factory
   password lives under a key factory reset does NOT clear, so a custom one simply
   goes under a key that it does.
2. **Enforce a minimum length and warn honestly.** The generated password is ten
   random characters. Nearly anything a human chooses is weaker. Say so on the page
   rather than silently accepting `dryer123`.
3. **Rolling the password must roll the nonce.** Digest is stateless, so nothing
   else invalidates an in-flight session. Easy to omit, and omitting it means the
   old credential keeps working until something else happens to roll the nonce.

---

## Commercial power: swap-and-dock, and a second case

Parked 18 Sep 2026. Not needed until a commercial site is real, but the shape is
settled enough to write down.

**Mains power is not available.** The first instinct — run commercial units on
USB and leave the battery out — is residential thinking. Laundromat machines are
hardwired or on dedicated circuits, and any receptacle is behind a machine and
already in use. Power strips down a public floor are a trip hazard before they
are a code problem. **Commercial is the case that most needs the battery, not
least.**

**Which collides with heat.** Commercial machines run back-to-back all day, so
panels stay warm in a way a home dryer used twice a week never does. That is the
environment where charging a cell is worst — and firmware cannot gate it (see
`ENCLOSURE.md`, the charger-disable is a solder jumper, not a GPIO).

**Swap-and-dock resolves both.** Units come off the magnets, charge at a dock in
a back room at room temperature, and go back on. No case is opened — the USB port
is already reachable from outside — and the thermal hazard never occurs, because
charging never happens on the machine. **Solved by location, not by control**,
the same move as the battery lead's RF fix.

Charging in place on the machine is the tempting shortcut and gives the property
straight back. Charge time is hours, so a technician cannot wait anyway.

### What this needs that does not exist yet

- **A second case.** `PARTS.md`'s runtime table puts an annual swap at the
  6600 mAh pack with `DUTY_PROFILE 1` — about 8.8 months at 20 loads/day. That
  cell is three times the capacity of the 2000 mAh one and **will not fit the
  corral in `dw-case.scad`**, which is cut for 60 × 37.5 × 7.5. A commercial lid
  at minimum, probably a commercial case.
- **Somewhere else to keep machine identity.** `UNITS.md` maps unit → appliance,
  which assumes a unit stays put. In a swap fleet DW-03 is on washer 7 this month
  and washer 2 next. Either the machine carries the tag, or location is assigned
  at the dock. Decide before it is baked into the data model — retrofitting
  identity is miserable.
- **Spares in rotation**, not one unit per machine.

### The blocker that outranks all of it

`PARTS.md` already says power is probably not the hard part — **WiFi is**.
Laundromats often have no usable network, a captive portal, or one consumer
router at the far end of a concrete building, and thirty sensors on that will not
work. That is what the C6's 802.15.4 radio is in the parts list for, and the
current firmware does not implement it. See "Why Thread moved up" above.

## Two that should not be built

Recorded so the reasoning is not relitigated later when they seem tempting:

**A phone-home licence check.** Buys revocation and unit counting, costs the
property that makes the product defensible. Also easier to defeat than the offline
scheme — one hosts-file entry. Revocation is already solved via the signed
firmware deny-list. `SECURITY.md` has the full argument.

**Requiring an app for basic function.** The current setup flow needs no app, no
account and no cloud, and works on any phone ever made. An app that becomes
*mandatory* re-adds two app-store review processes and a permanent maintenance
obligation to a device that gets configured once. The app should be something an
owner opts into for extra value, never the only door in.

---

## Door-state alerts — CONSIDERED AND REJECTED, 27 Sep 2026

Raised after DW-01's first working night, in two forms: warn if the door was not
closed properly, and warn if a load never started. Both were dropped. The reason
is not that they are hard.

### Why it was dropped

**An open door does no harm.** That is the whole argument. Nothing is damaged, no
laundry is lost, no cycle is missed. And on a front-loading washer the door is
*supposed* to be left open, so the gasket dries and does not go mouldy — an alert
firing there would be nagging the customer for doing the recommended thing.

There is no bad outcome to warn about, so there is no alert worth sending. That
disposes of it regardless of whether it is detectable.

### Why it is also hard, for the record

An ajar door is a **static condition**. It produces no vibration, so there is
nothing for an accelerometer to see and nothing to wake the device on. Opening
and closing are both impulses with no reliable signature separating them, and
unloading produces a dozen impulses rather than a clean pair.

### The clever solution that exists anyway — do not be tempted

The LIS3DH reports the gravity vector, so a sensor mounted on the DOOR rather
than the cabinet reads door angle directly and statically: shut is one
orientation, open is another, no inference required, no extra hardware. It is
neat, it works, and it should still be refused — because the objection above is
about whether the alert is wanted, not whether it can be built.

Recording it so the neatness does not re-seduce anyone in six months.

### What this does NOT rule out

A door impulse remains useful as *evidence somebody is at the machine*, which is
already what clears the pickup reminder (see the nag-clearing logic in
main.cpp). That is the right use of the signal: not an alert of its own, but a
reason to stop sending one.

---


---

## The maintenance loop plug — why the connector is 4-pin

`UNITS.md` points here for this and, until 28 Sep 2026, there was nothing to
point at.

### The problem it solves

A bonded unit in `POWER_MODE 1` has no way in. No serial (deep sleep takes the
USB-Serial/JTAG peripheral with it), no LAN server (`netServer.tick()` lives in
`loop()`, which never runs), and no BOOT button — it is sealed inside the case.
The AP portal is the only network route on battery, and the button is its only
trigger.

That was proven on DW-01, 27 Sep 2026: two dryer cycles produced nothing, and
there was no way to find out why without opening the case. The diag ring
(`src/core/diag.h`) now preserves the boot log across wakes so a portal visit can read
it — but getting to the portal still means a button behind epoxy.

### The idea

One conductor of the maintenance connector, shorted to another by a plug, held
while the device wakes. Firmware reads it exactly where it reads the BOOT button
today, and treats it the same way: brief means "open the portal", and the
factory-reset hold stays button-only so a plug can never wipe a unit.

A shake triggers the motion interrupt, the unit wakes with the plug in, and the
portal comes up. No case opened, no epoxy disturbed.

### Status: BLOCKED on pin assignment

Nothing can be pre-wired until the four conductors are allocated, and pre-wiring
is the whole reason a 4-pin was chosen over a 2-pin. Claims on the four so far:

| Claim | Source |
|---|---|
| Leak sensor | cable A in `CABLES.md` |
| Maintenance wake | this section |
| Calibrated temperature | `HEALTH.md` — "the highest-value hardware addition available", and `ENCLOSURE.md`'s only route to an absolute charge temperature |
| — | unallocated |

Ground presumably eats one of those, which means the four are already
oversubscribed. **Settle this before bonding another case.** See `CABLES.md § E`
for the other blockers, including the fact that the connector itself has no
recorded part number.

### Do not gold-plate it

The plug is a service affordance for a handful of units, not a product feature.
It needs no protocol, no addressing and no authentication beyond what the portal
already has — physical access to a sealed unit on someone's dryer is the
authentication.
