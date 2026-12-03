# Getting the data back

You spotted the real gap. Everything else generated metrics and discarded them:
MQTT published live state into the **customer's** broker, which you never see; the
calibration CSV needed a serial cable; health baselines lived in NVS as opaque
EWMA state rather than observations you could re-analyse.

Which meant Phase 1 and Phase 2 of `ROADMAP.md` — the phases that exist purely to
gather data — had no way to deliver it.

---

## What is now recorded

One 64-byte record per cycle, written to flash as the cycle finishes:

| Field | Why it is there |
|---|---|
| `seq` | Monotonic per device. Never resets, so gaps are visible |
| `epoch`, `uptime_s` | Wall clock when NTP has worked, device time always |
| `duration_s` | The single most valuable number — vent creep lives here |
| `peak_rms`, `mean_rms` | Vibration level |
| `crest`, `kurtosis`, `high_band`, `centroid` | The spectral features from the 1344 Hz burst |
| `threshold`, `quiet_s` | What the detector was *using*, so tuning changes show up |
| `machine`, `duty`, `batt_pct` | Context for cross-machine comparison |
| `severity` | What health monitoring said at the time |
| `ambient_temp_c`, `humidity_pct` | SHT40 absolute readings; blank unless `ambient_valid` is set |
| `false_alarm`, `missed`, `confirmed`, `fault_found` | **Ground truth** — see below |

Stored in the 320 KB data partition as a **5120-record ring buffer**:

| Usage | Retention |
|---|---|
| Home, 3 loads/week | 32 years |
| Heavy home, 2/day | 7 years |
| Laundromat, 20/day | 256 days |
| Busy laundromat, 40/day | 128 days |

Oldest records are overwritten first, so a device never stops logging and never
needs servicing for space. A laundromat needs collecting roughly twice a year,
which is the same visit as the battery swap.

The v2 record format adds centi-degree Celsius and centi-percent RH readings
from the SHT40, while preserving the original 64-byte flash slot and ring
geometry. The reader accepts v1 and v2 records; historical v1 rows have
`ambient_valid=0` and blank ambient values. The absolute SHT40 temperature is
also included in `/api/status` and the health monitor when a CRC-valid
measurement is available. The LIS3DH `temp_delta_counts` remains a separate,
relative measurement.

---

## Three ways to get it out

### 1. Portal download — a customer's house, no infrastructure

Maintenance mode, then a link on the setup page gives them
`laundry-a4b3c2.csv`. They email it to you. No app, no account, no upload
endpoint of yours to operate.

This is the Phase 1 route: ten units on friends' machines, ten emails.

The CSV is streamed in chunks because 5120 records is around 500 KB, far more than
fits in RAM.

### 2. MQTT per cycle — a site you own

Every unit publishes the same record to `laundry/<id>/record` as each cycle
finishes. If you own the broker — your laundromat pilot — you get the data
continuously with nobody visiting anything.

```bash
python3 tools/fleet_collect.py --broker 10.0.0.5 --out site-data.csv
```

### 3. Bulk HTTPS fetch — a site, on demand

```bash
python3 tools/fleet_collect.py \
    --http 10.0.0.21 10.0.0.22 10.0.0.23 \
    --device-password <from the label> \
    --pins site-fingerprints.txt \
    --out site-data.csv
```

**This route did not work until recently, and the failure was invisible.** Every
endpoint lived in the setup portal, which only runs in access-point mode — so the
command above addressed LAN IPs where nothing was listening. Collecting from sixty
units meant walking to each machine and holding a button, which is the exact
labour the tool exists to remove.

There is now an HTTPS server on the customer's network, with digest
authentication and a pinnable certificate. `TLS.md` covers the fingerprint
check and why the browser warns you once.

One limit worth stating plainly: **this route needs mains power.** A listening
socket requires an awake radio and a battery unit is asleep almost always, so
battery sites use route 2. That is not a workaround — forcing a unit awake to
serve would trade the entire power budget for it.

Both routes merge on `device + seq`, so **repeated runs accumulate rather than
overwrite**. That file is the asset; the script never clobbers it.

---

## Ground truth is the part that is easy to forget

Numbers alone cannot tell you whether the detector was *right*. Only a human can,
and without those labels you have a pile of measurements and no way to validate
anything — which is exactly the gap `HEALTH.md` §7 admits to.

So publish to `laundry/<id>/feedback`:

| Value | Meaning |
|---|---|
| `false_alarm` | That alert was wrong |
| `missed` | A load ran and was never reported |
| `correct` | The alert was right |
| `fault_found` | A real fault was later confirmed by a technician |

It marks the most recent record. In Home Assistant that is four buttons; for a
laundromat pilot, it is what the owner taps when they call an engineer out.

Two implementation notes worth knowing:

- Flash cannot flip a bit from 0 back to 1 without erasing a whole 4 KB sector, so
  feedback flags are only ever **added**. Marking one record therefore cannot
  endanger the 63 records sharing its sector.
- Feedback is rate-limited the same way the health acknowledgement is, so a
  misbehaving automation cannot spam it.

**`fault_found` is the single most valuable field in the dataset.** It is the only
thing that converts `HEALTH.md`'s simulation numbers into a claim you can put on a
product page.

---

## Alerts off does not mean data off

Worth stating plainly because it is the obvious worry when a commercial site
silences notifications: the alert toggles gate **pushes only**. Every unit keeps
publishing state to MQTT and keeps writing per-cycle records regardless.

A laundromat with all pushes disabled still produces the complete dataset. That is
deliberate — the data is the asset, and it should never be a casualty of a
notification preference. `test/test_alert_gating.cpp` asserts exactly this
invariant across all eight toggle combinations.

## What is still missing, honestly

- **No raw burst capture.** The 1024-sample waveforms are reduced to four features
  and discarded. At 4 KB each you could keep perhaps 80 of them, which would be
  worth doing for cycles flagged `fault_found` — a real failure's waveform is
  precious. Not built.
- **No automatic collection from customers' homes.** By design: that would need a
  server, and `SECURITY.md` argues at length against making the product depend on
  one. The cost is that home data arrives only when someone emails a CSV.
- **Feedback quietly requires a hub, and nothing else does.** The four labels above
  are published over MQTT, so a customer running the product the way it is
  designed to be run — ntfy to a phone, no broker, no Home Assistant — has no way
  to tell you an alert was wrong. That is backwards: the CSV download was built
  specifically so data collection needed no infrastructure, and then the most
  valuable field in that CSV was put behind infrastructure. A notebook covers
  fifteen loads on your own machine. It does not cover a customer. **The fix is
  four buttons on the portal's maintenance page**, writing the same flags to the
  same record. Not built.
- **The epoch is only as good as NTP.** Records written before the first
  successful sync carry `epoch = 0`. They are still ordered by `seq`, and the
  collector leaves the timestamp blank rather than guessing.
- **No privacy notice.** Laundry timing is behavioural data — it reveals when a
  household is home. If you collect it from customers, say so plainly and make it
  opt-in. That matters more for a product positioned on not being SmartDry than
  any technical control in this repo.

---

## Verification

`test/test_datalog.cpp` covers the ring arithmetic — 33 assertions on offsets,
sector boundaries, erase-before-write, wrap-around, the readable window, and that
every record maps to a unique offset across a full pass. Off-by-one errors here
would silently corrupt months of collected data and be discovered far too late to
recover it.

The v1 and v2 on-flash storage structures each carry a `static_assert` on their
64-byte size. The in-memory record can grow independently; only the explicit
storage encoders control the flash layout.
