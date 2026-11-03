# Condition monitoring: how it knows the machine is failing

Both features live in one device, and they are deliberately built to different
standards. This document covers the physics, what is and isn't detectable, the
architecture that lets both coexist without repeating SmartDry's mistake, and
the problems that remain unsolved.

---

## 1. The asymmetry that makes combining them work

"Load is done" and "machine is failing" look like similar features. They are not.

| | Load is done | Machine is failing |
|---|---|---|
| Latency requirement | Minutes | Weeks are fine |
| Data required | 1 Hz vibration level | High-rate bursts, months of history |
| State needed | None | The machine's entire baseline |
| Wrong answer costs | Mild annoyance | A wasted service call, or a missed fault |
| Who cares | Whoever does the laundry | Whoever owns the machine |
| Can run offline | Yes, entirely | Needs storage, benefits from a cloud |

This asymmetry is the answer to the question "can we do both?" Yes — but not as
one undifferentiated feature. The architecture is:

```
        ┌──────────────────────────────────────────────┐
        │  ON DEVICE, ALWAYS LOCAL, NEVER EXPIRES      │
        │                                              │
        │  50 Hz  →  cycle detection  →  done alert    │
        │            (detector.h)         ntfy / MQTT  │
        └──────────────────────────────────────────────┘
                             │
                             │ once per cycle
                             ▼
        ┌──────────────────────────────────────────────┐
        │  ON DEVICE, LOCAL, DEGRADES GRACEFULLY       │
        │                                              │
        │  1344 Hz burst → FFT → features              │
        │            (burst.h, spectrum.h)             │
        │                   ↓                          │
        │  trend vs frozen baseline → findings         │
        │            (health.h)                        │
        └──────────────────────────────────────────────┘
                             │
                             │ optional
                             ▼
        ┌──────────────────────────────────────────────┐
        │  CLOUD, OPTIONAL, SUBSCRIPTION-FUNDED        │
        │                                              │
        │  fleet history, cross-machine comparison,    │
        │  work-order integration, dashboards          │
        └──────────────────────────────────────────────┘
```

**The load-done path never touches the cloud.** In `main.cpp`,
`healthOnCycleFinished()` is called *after* the done notification has already
been sent, so a slow or failed health computation cannot delay the alert anyone
actually notices.

This is what solves the problem that killed SmartDry. If a future cloud service
disappears, this device loses fleet analytics and keeps working as a laundry
sensor. It cannot be bricked, because the thing it does 99% of the time has no
server in the path.

---

## 2. What each fault actually looks like

### Dryers

| Fault | Physical signature | Detectable? | Feature |
|---|---|---|---|
| **Restricted vent / lint** | Moist air can't leave, so drying takes longer | **Yes, easily** | `cycle_duration` |
| Weak heating element | Same as above — longer cycles | Yes, but not distinguishable from vent | `cycle_duration` |
| Worn drum support rollers | Flat spot strikes once per roller revolution, ~11 Hz, exciting a ~350 Hz structural ring | Yes | `crest_factor`, `kurtosis`, `high_band_energy` |
| Worn/stretched belt | Belt slap at belt-pass frequency | Partly | `high_band_energy` |
| Failing blower or motor bearing | Defect frequencies 3–10× the 28.75 Hz shaft rate, so 90–300 Hz | Yes at 1344 Hz sampling | `high_band_energy`, envelope |
| Loose counterweight, unlevel | Broad rise in low-frequency vibration | Yes | `spin_peak`, `mean_vibration` |

### Washers

| Fault | Physical signature | Detectable? | Feature |
|---|---|---|---|
| Worn suspension (struts/shocks) | Larger spin amplitude, slower ring-down after spin | Yes | `spin_peak` |
| Worn tub bearing | Defect frequencies over the 13–23 Hz basket rate during spin | Partly — needs envelope | `high_band_energy` |
| Failing drain pump | Distinct signature during the drain phase only | Yes, if you segment the cycle | not yet implemented |
| Worn motor coupler (direct drive) | Impulsive slipping under load | Yes | `crest_factor` |
| Slow fill / clogged inlet screen | Longer cycles | Yes | `cycle_duration` |
| Out of level / walking | Large low-frequency vibration | Yes | `spin_peak` |

**The single most valuable one is the first row.** Restricted dryer airflow is
common, cheap to fix, causes rising energy bills, and needs no FFT or spectral
analysis whatsoever — just trending the cycle duration the sensor already
measures. If you only ever ship one health feature, ship that one.

---

## 3. Why sample rate decides what's reachable

Sampling at `Fs` resolves content up to `Fs/2`. Above that, frequencies alias:
they fold back and appear as something else entirely. Aliasing doesn't produce a
gap in your data, it produces confident wrong numbers, which is worse.

```
 0.5 Hz ── drum rotation ────────────────────┐
   11 Hz ── drum support rollers             │  reachable at 50 Hz
   23 Hz ── washer spin basket               │  (Nyquist = 25 Hz)
   29 Hz ── motor shaft (1725 RPM) ──────────┘
   58 Hz ── blower wheel                     ┐
90-300 Hz ── BEARING DEFECT FREQUENCIES      │  needs the 1344 Hz burst
                                             │  (Nyquist = 672 Hz)
  1-5 kHz ── bearing resonance ──────────────┘  out of reach; needs a piezo
```

So the design uses two rates: 50 Hz continuously for cycle detection, and a
0.76-second burst at 1344 Hz once per cycle for diagnosis. `burst.h` reads that
burst out of the LIS3DH's 32-sample hardware FIFO rather than by polling —
polling at 744 µs intervals would work only barely, and any WiFi interrupt would
introduce timing jitter, which smears real spectral peaks and invents fake ones.

---

## 4. Two findings from building this that changed the design

### An adaptive baseline cannot detect gradual degradation

The intuitive design is a slow moving average as "normal", a fast one as
"recent", and an alert when they diverge. `test/sim_health.cpp` shows this fails
completely. A simulated dryer whose cycle time crept from 28 to 50 minutes over
100 loads produced **zero alerts**, because the slow average simply followed the
fault upward.

Degradation is gradual by definition, so any baseline responsive enough to stay
current is also responsive enough to learn the fault as normal.

The fix is to establish a reference during a warm-up window and then **lock it**.
Every later comparison is against that frozen reference. This is standard
industrial condition-monitoring practice and it is the difference between this
working and not working.

### Features that live near zero break relative statistics

Excess kurtosis on a healthy machine hovers around 0.0. A scale estimate derived
from the data therefore also collapses toward zero, so meaningless wobbles
produced z-scores of 20 and "+59% change". The simulation raised a confident
roller-fault warning **67 cycles before any fault was injected**.

The fix is a per-feature *absolute* noise floor in `HealthConfig::minSigma`,
declaring what magnitude of change is physically interesting regardless of how
statistically unusual it looks. Findings also carry `pctMeaningful`, so the UI
shows absolute change rather than a nonsensical percentage when the baseline
sits near zero.

Both bugs were the kind that ship silently and look like working features.

---

## 5. Measured performance

From `test/sim_health.cpp` — 200 dryer cycles, waveforms synthesised and run
through the real FFT and the real trending logic. Two independent faults injected:
a vent progressively clogging from cycle 80, and a drum roller developing a flat
spot from cycle 110.

```
  feature              cycle    severity    change    note
  cycle_duration       116      advisory    +25%      vent restriction
  high_band_energy     123      advisory    +0.02     roller flat spot
  spectral_centroid    125      advisory    +36%      roller flat spot
  crest_factor         142      advisory    +16%      roller flat spot
  spin_peak            146      advisory    +22%      roller flat spot
  kurtosis             161      advisory    +0.80     roller flat spot

  Vent advisory raised at cycle 116, cycle time then +25%
  Fault reaches full +45% restriction at cycle 180
  Lead time: 64 loads, roughly 21 weeks at 3 loads/week

  False alarms while healthy (cycles 21-79)
  Warnings : 0
  Advisories: 0
```

Note the ordering: `high_band_energy` caught the roller fault at cycle 123 when
wear was only 16% of its end state, while `kurtosis` — theoretically the most
sensitive statistic — was the *last* to fire, at 161. Kurtosis is sensitive but
twitchy, so its noise floor has to be set high enough that it loses its
advantage. That matches the condition-monitoring literature and is a good reason
not to trust a single feature.

**These are simulation numbers, not field results.** They demonstrate the logic
is sound and free of the two bugs above. They are not evidence the product works
on real appliances. See §7.

---

## 6. Reading the output

Findings arrive on MQTT at `laundry/<id>/health` (severity) with details in
`laundry/<id>/health_detail` as JSON attributes.

| Severity | Meaning | Behaviour |
|---|---|---|
| `learning` | Still in warm-up | Silent |
| `advisory` | Worth knowing, not worth a service call | MQTT only, never pushes |
| `warning` | Physical cause well understood, act on it | Pushes to your phone |

That split exists because a false warning costs a customer a service call and
costs you the account. Advisories are free to be wrong; warnings are not.

Home Assistant automation:

```yaml
automation:
  - alias: "Dryer health warning"
    triggers:
      - trigger: state
        entity_id: sensor.dryer_health
        to: "warning"
    actions:
      - action: notify.mobile_app_your_phone
        data:
          title: "Dryer needs attention"
          message: >
            {{ state_attr('sensor.dryer_health', 'headline') }}
            ({{ state_attr('sensor.dryer_health', 'change') }} vs normal)
```

**After you fix something**, publish anything to `laundry/<id>/health_ack`. That
re-opens the frozen baseline so it relearns from current behaviour. Without this
step the sensor keeps comparing against a pre-repair reference forever.

---

## 7. What is still unsolved

Being straight about this, because these are the things that decide whether it
becomes a product.

**No validation data.** Every number in §5 comes from a simulation whose fault
model I wrote. To claim "detects bearing failure" you need machines that actually
failed, with dates. Nobody has that dataset for consumer appliances. Realistic
routes: partner with an appliance repair company, or instrument a laundromat with
30 machines where failures happen monthly. This is the single biggest gap between
this code and a product.

**The frozen baseline eventually goes stale for legitimate reasons.** Colder
incoming water in winter lengthens wash cycles. Ambient humidity changes dry
times. A household's laundry habits change. All of these look like faults. Real
systems handle it by correcting for covariates (measure ambient temperature and
humidity) or by slow supervised re-baselining. Currently the only remedy is the
manual `health_ack`, which is a real limitation, not a design choice.

**Cannot distinguish a clogged vent from a weak heating element.** Both make
cycles longer. Distinguishing them needs temperature: a restricted vent runs
*hotter* with less airflow, a failing element runs *cooler*. That is one $2 SHT40
or thermistor away, and it is the highest-value hardware addition available.
SmartDry measured temperature and humidity inside the drum, which is why it could
say "clothes are dry" rather than "cycle ended" — worth studying.

**No cycle-phase segmentation.** Some faults only show up in one phase — a drain
pump is only running during drain. Currently bursts are captured at the loudest
moment, which is nearly always the spin. Segmenting the cycle would roughly
double the detectable fault list.

**Bearing analysis is only partly reachable.** Proper envelope analysis wants a
5+ kHz accelerometer. `computeEnvelope()` in `spectrum.h` implements the
technique and `test_spectrum.cpp` proves it recovers a 21 Hz defect rate from a
350 Hz ring, but the LIS3DH's 1344 Hz ceiling limits how well this works on real
bearing resonances. Treat bearing findings as advisory.

---

## 7b. Multi-machine sites: the layout map

Everything above assumes one machine in isolation. A laundromat is thirty
machines that affect each other, and two health features depend on knowing *how*.

**Two relationships matter, and they are different things:**

| Relationship | Needed by | Discoverable? |
|---|---|---|
| **Mechanically coupled** — stacked, or banked on a shared slab | Rejecting a neighbour's vibration as this machine's own | **Yes**, from the data |
| **Shares an exhaust trunk** | Correlating dry-time drift across machines to find a clogging duct | **No** |

**Build one layout map with two edge types, not two parallel systems.** Both
features are asking the same question — "which machines are related to this one,
and how" — and they will drift apart the moment they are stored separately.

### Vibration coupling genuinely self-discovers

If sensor A shows a repeatable vibration bump every time B's machine spins, they
are physically linked. That is a direct physical signal, so a learning window
plus cross-machine correlation can propose the grouping without anyone being
asked. `PARTS.md` already flags the underlying effect as a laundromat risk — this
turns it from a hazard into a source of free topology.

### Duct topology cannot be discovered, and the reason is worth stating

Two machines venting into one trunk share no direct signal. The coupling is
airflow and backpressure — slow, weak and confounded. In principle you could
infer it statistically: machines on a shared duct show dry-times drifting
together as the trunk clogs.

**But that is circular.** The drift you would learn the topology from *is* the
event the topology exists to detect. You cannot wait for a clog to discover the
map you need in order to catch clogs.

So duct grouping is entered by a human. Not a shortcut — a consequence.

Same for physical position. A sensor knows its ID, not that it is third from the
left. Mapping sensors to bays needs a scan, a tap or a photo.

### Setup: auto-propose, human-confirm

1. **Roster** — sensors on the same network self-register. Automatic.
2. **Coupling groups** — a short correlation pass proposes them. Installer
   confirms or edits.
3. **Duct groups** — the one deliberate manual step. Multi-select which machines
   share a vent.

The installer confirms a proposal rather than filling in a blank grid, and
supplies only the single thing that cannot be inferred.

### The map must be editable, and should notice when it goes stale

Laundromats change: machines are replaced, added, moved, ducts reworked. A layout
captured at install and frozen goes stale, and a stale duct map means the
correlation logic is reasoning about a room that no longer exists.

- **Capture at install**, while someone is physically on site and can see the
  machines
- **Fully editable in settings** afterwards
- **Detect drift and prompt.** A pair that used to show vibration coupling and
  suddenly does not has probably been moved. A new sensor means a machine was
  added. Either should raise "layout may have changed, review?" — which keeps the
  map honest without relying on anyone remembering to update it

This is the same failure mode as the frozen baseline in §7, one level up: a model
of the world that was true once and quietly stops being true.

### Open question

**When a new sensor appears at an existing site, does it auto-join as "ungrouped,
needs assignment", or stay invisible until someone adds it?**

Auto-join with a flag is probably the friendlier default — the machine starts
collecting immediately, and grouping only refines which cross-machine alerts it
can take part in. Worth deciding before the first multi-machine install rather
than during it.

---

## 8. A necessary caution about dryer fires

Restricted dryer venting is a genuine fire hazard. Per NFPA research, dryers and
washing machines account for roughly 16,000 home fires per year with dryers
causing about 92% of them, and **failure to clean is the single leading
contributing factor at about one-third of dryer fires** — associated with half of
the resulting deaths. Dust, fibre and lint are the leading items first ignited.

Two things follow from that. First, cycle-time trending is a real and useful
early indicator of exactly the condition behind the largest slice of these fires.
Second, the *next* largest contributing factor is mechanical failure or
malfunction at roughly 28%, which is precisely what the vibration features target
— so the two halves of this feature address the two largest categories.

That does **not** make this a fire-safety device, and it must not be marketed as
one:

- It is not listed, certified, or tested to any safety standard.
- It infers restriction indirectly from cycle duration. A blockage can develop
  faster than the trend detects it.
- It requires ~20 cycles of learning before it says anything at all.
- No alert is a substitute for cleaning the lint trap every load and having the
  vent duct inspected.

Marketing this as fire prevention would be both misleading and a serious product
liability exposure. Frame it as what it is: it tells you your dryer is working
harder than it used to, which is a reason to check the vent.

Sources for the figures above:

- [NFPA — Home Fires Involving Clothes Dryers and Washing Machines](https://content.nfpa.org/-/media/Project/Storefront/Catalog/Files/Research/NFPA-Research/US-Fire-Problem/Fire-causes/oswashersdryers.pdf)
- [UL Solutions — Mitigating Clothes Dryer Fires](https://www.ul.com/news/mitigating-clothes-dryer-fires)

---

## Field observation: moisture-sensing dryers, DW-01, 27 Sep 2026

First real cycles logged. A **gas dryer with moisture sensing**, run twice per
load as a matter of habit because one pass does not finish the job.

| Run | Setting | Actual |
|---|---|---|
| 1 | 40 min | **45 min** |
| 2 | 40 min | **26 min** |

Same setting, same machine, same evening: a 19-minute spread. The machine
terminates on dryness, not on the dial.

**This matters for the duration baseline.** A restricted vent shows up as longer
cycles — but a moisture-sensing dryer already varies its own duration by load
size and wetness, so that signal arrives buried in far more natural variance than
a timed dryer would produce. The 20-cycle warm-up is likely to be too short here,
and a tolerance tuned on a timed machine will produce false "vent restricted"
findings on this one.

Do not treat the warm-up count as settled until it has been checked against a
machine like this one.

**Related detector edge.** Running a second cycle within the quiet window (180 s
for a dryer) means the detector never sees enough stillness to call the first one
finished, and logs the two as a single long cycle. A two-runs-per-load household
is therefore one pause away from a duration baseline built on merged records.
Worth watching in the CSV before trusting any duration statistics from it.

### Two runs per load is TWO cycles, and both alerts are wanted

Clarified 3 Oct 2026, after a proposal to merge them was floated and rejected by
the person who actually uses it.

The habit is to run the dryer twice for one load without unloading in between.
The obvious-looking tidy-up — raise the quiet window so the pair merges into a
single cycle and sends one alert — is WRONG:

> **The first "done" is not a false finish. It is the prompt to go and start the
> second run.**

Suppressing it would remove the alert that does the most work. Each run is a
separate event the owner acts on, and the detector counting two cycles is the
detector being correct.

Consequences to keep in mind:

- Cycle counts are roughly double the load count for this household. The health
  warm-up counts CYCLES, so 20 cycles is about 10 loads here
- The pickup reminder can fire in the gap between runs. In practice it rarely
  does: the interval is 15 minutes and the restart is faster, and
  `onCycleStarted()` clears `awaitingPickup` anyway
- Do not infer "the load is finished" from a cycle finishing. Only the owner
  knows which run was the last one, which is exactly why the door-opening rule
  for clearing the reminder is the right signal and a cycle count is not
