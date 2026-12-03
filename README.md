# drumwise Laundry Sensor

**Naming.** "drumwise" is the brand; "Laundry Sensor" is the category. Use the
full name on packaging, listings and documentation titles, and **"drumwise" alone
in the interface** — three words is too long for a page header, and people will
shorten it themselves regardless.

The name is doing real work rather than being a pun. **Drum** is the mechanism —
the drum is the thing being listened to. **-wise** means *informed about*, as in
streetwise. So the name says what the product is: something that knows what your
drum is doing. It also avoids the trap an earlier candidate fell into, because
anything reading as a laundry *service* would have a laundromat owner filing you
as a competitor before they finished the sentence.

It is a **coined compound**, which matters more than it sounds. Fanciful and
coined marks are the strongest category in trademark law precisely because nobody
else has a claim on them — and the search history below is what a crowded
dictionary word looks like by comparison.

Two marks, not one logo: a blue droplet for a washer, a terracotta drum ring for a
dryer, chosen by machine type. Two sensors in one house are then distinguishable at
a glance, including in the browser tab strip, because `/favicon.ico` differs too.
Shape carries the meaning as well as colour, so it still reads without colour
vision. See `src/web/logo.h`.

### Name clearance, as far as it has been taken

| Check | Result |
|---|---|
| USPTO, DRUMWISE, live marks | **Nothing found** |
| Web search, commercial use | Drumming hobbyists and tuition content only. Class 41 territory at most, not 9 or 42 |
| `drumwise.com` | Premium listing, **$2,988 — not buying.** Parked for resale, which is *not* use in commerce and creates no common-law rights. The listing is quiet evidence the name is unencumbered |
| `drumwiselaundry.com` | The one to register, ~$11 |
| Alabama business entity search | **No records found** |
| App store name | **Not yet searched** — only matters if the paid tier in `FUTURE.md` happens |

Every free check is now clean. What remains unknowable without a professional
search is **unregistered common-law use** — a business trading under the name
without registering it anywhere, in a state you have not looked at. That is the gap
a clearance opinion closes, and the point at which paying for one becomes worth it
is when something is about to be printed.

**Where the deadline falls.** Renaming today costs a `sed` across four source
strings and some doc headings. It stops being cheap at an identifiable point:
`drumwise-setup-<id>` is the setup SSID, and that string goes on the **physical
label** and in the packaging insert. After that a rename means reprinting labels;
after enclosure tooling, a tool change.

So finish the state and common-law checks before spending on labels, inserts or
tooling — not before Phase 0, which puts two units on your own machines with
nothing printed at all.


## Tests

```bash
bash tools/run_tests.sh
```

C++ suites, the JavaScript suite, and the page-size guard in one command. Anything
added to `test/` is picked up automatically -- which matters, because a valid
JavaScript test sat unrun for weeks purely because nothing looked for `.js` files,
and the tempting fix during a cleanup was to delete it as dead weight.

---

## What it is

A magnet-mounted vibration sensor that works on any washer or dryer regardless of
brand, age, fuel type, or voltage. No electrical work, no vendor cloud, no
subscription. Detection runs entirely on the device; if the internet goes down the
only thing you lose is the push notification.

Built around the observation that the hard part of this problem is not sensing
vibration — it's knowing the difference between a mid-cycle soak phase and a
finished load.

---

## Why build this when a $20 sensor exists

You should buy the ThirdReality sensor too. Run them side by side. But here's the
gap you're building into:

| | Off-the-shelf vibration sensor | This build |
|---|---|---|
| Sensitivity | 4 fixed levels | Continuous, auto-calibrating to the room's noise floor |
| Cycle-end logic | Whatever your hub automation does, usually a fixed delay | Requires an unbroken quiet window tuned per machine |
| Mid-cycle false alerts | Common on washers | Designed against; measurable via the included simulator |
| Tuning | Trial and error over days | Record one load, replay it offline, get numbers back in seconds |
| Cycle length reporting | No | Yes |
| "Still sitting in there" reminders | No | Yes, escalating, auto-cancels when you open the door |
| **Fault detection** | No | Yes — trends cycle time and vibration spectra to catch a clogging vent or a worn roller. See `HEALTH.md` |
| Hub required | Yes (Zigbee) | No — WiFi direct to your phone, MQTT optional |
| Cloud dependency | None (local Zigbee) | None |

The last row matters. Both approaches survive the vendor going out of business,
which is the mistake SmartDry's customers paid for.

---

## Parts

The build you actually have is in **`PARTS.md`**, with links, prices and the
battery arithmetic. Summary:

| Part | Adafruit PID | Cost |
|---|---|---|
| ESP32-C6 Feather | 5933 | $14.95 |
| LIS3DH accelerometer | 2809 | $4.95 |
| STEMMA QT cable, 100 mm | 4210 | $0.95 |
| LiPo 2000 mAh | 2011 | $12.50 |

**$33.35 per unit** in parts, plus enclosure, magnets and consumables. `COSTS.md`
has the real invoices and the marginal cost of the next unit.

**No wiring diagram, because there is no wiring.** The STEMMA QT cable is the
entire I2C harness -- one click at each end, no jumpers, no polarity to get wrong.
The only optional solder joint is the LIS3DH `INT` pin to the Feather's `A0`, which
takes battery life from about five months to two and a half years; `PARTS.md`
explains why the firmware detects at boot whether you did it.

---

## Build and flash

Requires [PlatformIO](https://platformio.org/install/cli).

```bash
cd laundry-sensor
pio run -e feather_c6 -t upload -t monitor
```

**Do not use the official PlatformIO ESP32 platform.** It is pinned to an Arduino
core with no ESP32-C6 support at all, and the failure looks like a missing board
variant rather than a missing platform. `platformio.ini` already points at the
pioarduino fork; `PARTS.md` has the detail.

There is nothing to edit before flashing. Wi-Fi, notifications and machine type are
all set by the customer through the setup portal -- `config.h` holds defaults, not
configuration. See `SETUP.md`.

Before publishing a firmware image, bump `FIRMWARE_VERSION` in
`src/core/config.h`. Use `MAJOR.MINOR.PATCH`: patch for fixes, minor for new
backward-compatible capabilities, and major for changes that break compatibility
or require a migration. Never reuse a version for a different firmware image;
the OTA downgrade guard compares this value. See `DEVNOTES.md` for the release
versioning rules.

On a factory-fresh unit you should see:

```
=== drumwise 1.2.0 ===
[accel] LIS3DH ready, +/-4g @ 50Hz
[cert] no certificate stored, generating (once)
[cert] fingerprint BD:26:BE:B6:3D:AE:92:16:...
[power] motion wake active on GPIO1 (INT wire detected)
[cfg] settings defaulted, configured=no

  ---- PRINT THIS ON THE UNIT LABEL ----
   Setup network : drumwise-setup-a4b3c2
   Setup password: kq7mn3xvpr8wc4je
  --------------------------------------

=== SETUP MODE ===
  Join WiFi network : drumwise-setup-a4b3c2
  Then open         : http://192.168.4.1
```

Those two label lines are the whole handover: the SSID and password a customer
needs, printed once at first boot. The password survives factory reset, so a label
never stops matching the hardware it is stuck to.

An RSSI worse than about **-75 dBm** will cause dropped notifications. Laundry
rooms are often basements. Check this number before you blame the firmware.

### Notifications without any hub

Install the [ntfy](https://ntfy.sh) app and subscribe to the topic shown on the
setup page. The device generates a random one per unit -- on the public ntfy.sh
server the topic name is the only credential, so a shared or guessable default
would mean every unit ever sold publishing to the same channel.

---

## Mounting

Mounting location affects signal more than any config value.

- **Side panel, upper third** — best for most machines. Large flat sheet metal
  acts as a diaphragm and amplifies drum motion.
- **Top surface** — worst. Usually the stiffest, most damped panel.
- **Rear panel** — good for dryers, awkward to reach.
- **Front-loaders** — go on the side, and use magnets *plus* tape. A front-loader
  on final spin will walk a magnet-only mount off the chassis.

Orientation does not matter. The firmware removes gravity with a slow high-pass
filter, so any angle works, and re-sticking it later at a different angle
self-corrects within about 10 seconds.

Keep the board away from the dryer exhaust duct. Sustained heat plus humidity
will kill it. If the only good spot is warm, put the board in a sealed enclosure
with the accelerometer on a short lead.

---

## Calibration — the part that actually matters

Do not guess thresholds. Record one real load and let the tools tell you.

**1. Enable calibration mode** in `config.h`:

```c
#define CALIBRATION_MODE 1
```

Flash, then capture a full load *plus 10 minutes past the end*:

```bash
pio device monitor --quiet > dryer-load-1.csv
```

**2. Replay it offline** and sweep every setting at once:

```bash
cd test
g++ -std=c++17 -O2 -I../src replay.cpp -o replay
./replay dryer-load-1.csv 1
```

Output on the included sample recording:

```
  Vibration distribution (m/s^2 RMS)
    noise floor (p05)   0.0187
    median      (p50)   0.0780
    busy        (p95)   1.2866
    peak                1.3980

  Cycles detected per (threshold x quiet window). Want exactly 1.

    threshold   value     lull        60   120   180   240   300   360   420   480
    ----------------------------------------------------------------------------
    2x noise    0.0374    180          3     3     2     1     1     1     1     1
    3x noise    0.0561    270          3     3     3     2     1     1     1     1
    4x noise    0.0748    270          3     3     3     2     1     1     1     1
    ...

  Recommended settings for config.h

    #define OVERRIDE_RUN_THRESHOLD 0.075f
    #define OVERRIDE_QUIET_SECONDS 360
```

The `lull` column is the whole ballgame: the longest stretch this machine went
quiet *mid-cycle*. Your quiet window must exceed it. On the sample washer that's
270 seconds, which is why anything under 300s produces false alerts.

**3. Apply the recommended values**, set `CALIBRATION_MODE 0`, reflash.

**4. Record a second load and re-run replay** to confirm the settings generalise.
One recording is an anecdote.

### Validating the algorithm without any hardware

The detector is deliberately free of Arduino dependencies so it can be tested on
a PC:

```bash
cd test
g++ -std=c++17 -O2 -I../src sim_detector.cpp -o sim && ./sim
```

This runs synthetic washer, dryer, bump, high-noise, and back-to-back-loads
traces and asserts exactly one start and finish per load. It also runs a naive
"quiet for 60 seconds means done" detector over the same washer trace for
comparison — that one fires **5 times** for a single load. That number is your
whole reason for building this.

---

## Home Assistant

MQTT support is included but **off by default**. In the setup or maintenance
portal, enable MQTT and enter your broker address to turn it on for that unit.
With `HA_DISCOVERY 1`, entities then appear automatically under one device — no
YAML needed for setup:

| Entity | Type |
|---|---|
| `binary_sensor.dryer_running` | on / off |
| `sensor.dryer_vibration` | live m/s² RMS |
| `sensor.dryer_status` | settling / idle / starting / running |
| `sensor.dryer_last_cycle` | minutes |

Notification automation:

```yaml
automation:
  - alias: "Dryer finished"
    triggers:
      - trigger: state
        entity_id: binary_sensor.dryer_running
        from: "on"
        to: "off"
    actions:
      - action: notify.mobile_app_your_phone
        data:
          title: "Dryer is done"
          message: >
            Ran for {{ states('sensor.dryer_last_cycle') }} minutes.
```

To silence the built-in reminder nags from Home Assistant instead of waiting for
them to expire, publish anything to `laundry/dryer/ack`.

---

## Benchmarking against the ThirdReality sensor

This is the experiment worth running properly, because the result tells you
whether a product is worth building.

### Setup

1. Mount both sensors on the **same panel**, roughly 10cm apart, so location
   isn't a confounding variable.
2. Pair the ThirdReality via Zigbee2MQTT or ZHA. Set its sensitivity to the
   middle setting initially.
3. Build the comparison view — this one card is the entire benchmark:

```yaml
type: history-graph
hours_to_show: 3
entities:
  - entity: sensor.dryer_vibration          # your ground truth
  - entity: binary_sensor.dryer_running     # your detector's verdict
  - entity: binary_sensor.tr_vibration      # ThirdReality's verdict
```

The `sensor.dryer_vibration` trace *is* your ground truth. After each load you
can see exactly when vibration actually stopped, and therefore exactly which
detector was right.

### Metrics

Run **at least 15 loads**, mixed washer and dryer, mixed cycle types. Small
loads and delicate cycles are where detectors fail, so don't only test normal
loads.

| Metric | How to measure | Target |
|---|---|---|
| False "done" alerts per load | Count alerts before vibration truly ended | 0 |
| Missed cycles | Loads that produced no alert | 0 |
| Alert latency | Notification time − true vibration end | < 6 min, consistent |
| Cycle length error | Reported minutes vs machine timer | < 2 min |
| Battery / uptime | ThirdReality battery %; your board's reconnect count | — |

### Scorecard

| # | Machine | Cycle | True end | DIY alert | Latency | DIY false | TR alert | TR false | Notes |
|---|---|---|---|---|---|---|---|---|---|
| 1 | | | | | | | | | |
| 2 | | | | | | | | | |
| 3 | | | | | | | | | |

Fill this in honestly. If the ThirdReality gets 0 false alerts across 15 loads on
your machines, you have learned something valuable and cheap: the product
opportunity is smaller than it looks, and you should stop at two sensors and a
Home Assistant automation. That is a good outcome — see `BUSINESS.md`.

---

## Troubleshooting

| Symptom | Likely cause | Fix |
|---|---|---|
| `no LIS3DH found` | Wrong I²C address or pins | Try `0x18` / `0x19`; verify `PIN_SDA`/`PIN_SCL` |
| `no LIS3DH found` **immediately after a flash or OTA, on a unit that just worked** | Stuck I²C bus. On a battery build the sensor runs on always-on power, so it does not reset with the ESP32 — a reset landing mid-byte leaves it holding SDA low | Firmware now clocks the bus free at boot (see `[i2c] bus was held low`). If it persists, disconnect USB **and** the battery for ten seconds — nothing else power-cycles the sensor |
| Never detects a start | Sensor on a stiff panel | Move to the side panel, upper third |
| False "done" mid-cycle | Quiet window too short | Re-run `replay`; raise `OVERRIDE_QUIET_SECONDS` |
| Alerts while machine is off | Threshold too low, or a shared wall | Raise `OVERRIDE_RUN_THRESHOLD`, or rely on the adaptive floor |
| Reports "running" constantly | Threshold below noise floor | Check `noise_floor` in calibration output |
| Notifications drop | Weak WiFi | Check RSSI; add an AP or switch to MQTT-only |
| Detects the *other* machine | Sensors coupled through the floor | Separate the machines or raise the threshold |
| Wake counter climbing ~1/second, battery draining fast | GPIO wake armed against an already-high INT pin. Level triggered, so it wakes the instant it sleeps | Fixed in firmware — `sleepFor()` clears the latch and checks the pin before arming. Look for `[power] INT still asserted after clear` |

### Boot messages that look like faults and are not

| Message | What it actually is |
|---|---|
| `i2c.master: I2C transaction unexpected nack detected`, immediately before `[power] fuel gauge ready` | **Expected.** The MAX17048's soft reset resets the chip *before* it can ACK, so the transfer is supposed to fail — Adafruit's driver treats a *successful* write there as the error case. Arduino-ESP32 3.x's `i2c-ng` driver logs the NACK at error level because it cannot know the caller wanted it. The `fuel gauge ready` line on the next row is the proof it worked. |
| `nvs_get_blob len fail: settings NOT_FOUND` and friends, on first boot | **Expected.** Nothing has been stored yet, so every read misses. They stop once the portal saves. |
| `esp_core_dump_flash: No core dump partition found!` | **Expected.** No coredump partition is configured in `partitions_ota.csv`. Harmless. |
| `[power] INT still asserted after clear -- timer-only sleep` | **Normal on a running machine.** The accelerometer's latched interrupt re-trips as fast as it is cleared, so GPIO wake is skipped for that sleep and the interval is capped at the idle poll. Nothing is missed — the RMS sample from the same wake already went through the detector. Only worth investigating if it appears on an idle, undisturbed unit, which would suggest INT is shorted high or the threshold is far too low. |
| `[i2c] bus was held low; N clocks, released` | **Recovery worked.** The previous reset landed mid-transaction and the accelerometer was still holding SDA low; the bus was clocked free before `Wire.begin()`. Common after a flash on a battery build, where the sensor never power-cycles. Only a concern if it says `STILL STUCK`, or if it appears on every boot rather than after a reset. |
| `[mqtt] connecting... failed rc=-2` | Expected if you use ntfy rather than MQTT — there is no broker to reach. `rc=-2` is "connection failed". |

---

## Files

```
platformio.ini       Build config for C3 / C6 / classic ESP32
src/main.cpp         Sensor, WiFi, MQTT, notifications, glue
src/core/            Editable defaults and runtime settings
src/power/           Battery operation, sleep, and wake logic
src/sensing/         Cycle detection, accelerometer, and I2C
src/health/          Per-cycle logging and condition monitoring
src/web/             Setup portal, LAN server, APIs, and page assets
src/security/        Authentication, certificates, and attestation
src/update/          OTA firmware updates
test/                Host-side tests and firmware stubs
HEALTH.md            How failure detection works, and its limits
BUSINESS.md          Notes on turning this into a product
```

Run every test:

```bash
cd test
for t in sim_detector sim_health test_spectrum; do
  g++ -std=c++17 -O2 -I../src $t.cpp -o /tmp/$t && /tmp/$t | tail -3
done
```

## Roadmap for a battery version

Only worth doing once detection is proven:

1. LIS3DH `INT1` → ESP32 wake pin, configured for its motion-detect interrupt.
2. Deep sleep between windows; the accelerometer stays awake at 10Hz on ~2µA.
3. Batch MQTT publishes instead of 1Hz — the 1Hz stream exists for tuning.
4. Drop `WiFi.setSleep(false)`.
5. 18650 + TP4056, or 2×AA with a boost converter.

Expect months rather than days, but expect to spend a couple of weekends on it.

## License

MIT. Do what you like, including selling it.
