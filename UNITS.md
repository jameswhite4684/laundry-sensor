# Unit register

The moulded ID on each case is the key. This file is the record.

Both halves of a case carry the same ID — lid face reads `DW-01`, bottom's +Y
wall reads `DW-01 PROTOTYPE`. **A lid and bottom showing different IDs are not a
pair.** That is the whole reason it is on both.

The device ID is deliberately *not* moulded into the plastic. See the `unit_id`
note in `enclosure/dw-case.scad` for why. Fill it in here after first boot
instead — the firmware prints it as `[cfg] device id` in the boot banner.

It is the low three bytes of the MAC, and it is the identifier that actually
matters operationally: it names the setup network (`drumwise-setup-f4b83c`). If
you ever need the full six-byte MAC for a DHCP reservation, read it with
`esptool.py read_mac`.

The setup network name is always `drumwise-setup-<device id>`, so it is not
stored separately. The setup password is recorded below and should also go on the
unit's physical label — the firmware prints both in a `PRINT THIS ON THE UNIT
LABEL` block at first boot.

> Keeping setup passwords here is a deliberate call for a six-unit private build,
> not a pattern to carry forward. Revisit it the moment units go to anyone else:
> at that point the label is the only place they belong, and these should be
> rotated by factory-resetting the affected units.

| Unit | Device ID | Setup password | Appliance | Built | Notes |
|---|---|---|---|---|---|
| DW-01 | **f64a80** | `4sfn2zv8qcd28wr7` | **Dryer** | 18 Sep 2026 | see below — lid predates the cable-barb change; epoxied 26 Sep; `quiet` corrected to 180 |
| DW-02 | **f4b83c** | `rtza82sfd3fxazkn` | **Washer** | | board flashed 18 Sep, configured as Washer; **no board mods yet** |
| DW-03 | | | | | |
| DW-04 | | | | | |
| DW-05 | | | | | |
| DW-06 | | | | | |

## Board assignment, settled 19 Sep 2026

Two boards, already configured for the machines they are going on, so neither
needs the portal again:

| Unit | Board | Machine | Board mods |
|---|---|---|---|
| DW-01 | the original working unit | Dryer | **all three** — INT wire, red QT conductor to 3.3 V, `On` LED removed. **ACCELEROMETER FAILED 3 Oct 2026, see below** |
| DW-02 | f4b83c | Washer | **INT wire soldered ~3 Oct 2026** and confirmed by `wire=1` on 10 Oct. The other two mods are UNVERIFIED — check before quoting a battery figure |

DW-02 was unmodified until ~3 Oct 2026, when the INT wire went in. `wire=1` and
a 900 s idle interval on 10 Oct confirm that one. Whether the red QT conductor
and the `On` LED removal were also done is NOT recorded — and the three together
are the difference between ~5 months and ~2.8 years, so do not quote a runtime
for this unit until someone looks at the board.

**Both verified from DW-01's boot banner, 26 Sep 2026.** Device ID `f64a80`,
`[cfg] dryer preset`, and all three board mods confirmed live:

```
[power] motion wake active on GPIO1 (INT wire detected)
[power] expect roughly 2-3 years on a 2000mAh pack
[power] sleeping 900s ... wire=1
```

`wire=1` and the 900 s idle interval are the proof — an unmodified board reports
`wire=0` and sleeps 120 s. That is the quickest way to tell the two apart.

> **DW-01's `quietSeconds = 360` is fixed — and it was never a leftover.**
> The unit ran `dryer preset` with `threshold 0.080` (correct) and a `quiet
> window` of 360 s, which is the *washer's* number; a dryer wants 180. The
> assumption was stale settings from an earlier washer configuration on that
> board. It was not: the portal wrote a hard 360 onto **any** unit whenever the
> quiet field came in out of range, so every dryer ever set up through that page
> had it. See the fallback note in `src/web/settings_api.h`.
>
> Effect while it lasted: six minutes of stillness before calling a cycle
> finished instead of three, so the one alert the device exists to send landed
> three minutes late — and nothing flagged it, because both numbers look
> plausible on their own.
>
> Corrected over the LAN on 26 Sep 2026 (`/api/save?quiet=180`) and verified by
> `/api/status` reading `"preset":"dryer","threshold":0.080,"quiet":180`.

## WHERE THIS WAS LEFT — end of 27 Sep 2026

**DW-01 is running 1.6.2**, flashed 28 Sep 2026. On 1.5.1 it detected four
cycles and delivered both alert types.

What 1.6.2 added, none of it yet exercised against a real load:

| Version | Change |
|---|---|
| 1.6.0 | A motion-interrupt wake clears the pickup reminder — catches a door opening, which the old sample-based test could never see |
| 1.6.1 | Nag timer started on the virtual clock, not `millis()`. Without it the reminder fires in the same minute as the "done" alert (observed: both at 21:25) |
| 1.6.2 | Reminder clears only on an impulse that has already ended, so wrinkle-control tumbling cannot cancel it |

Verified against the real machine on 1.5.1:

- 15-minute touch-up cycle reported correctly, so `minCycleSec 300` does not eat
  short real cycles
- Gas dryer with moisture sensing: 45 min and 26 min on the same 40-minute
  setting. See `HEALTH.md` for what that means for duration baselines
- Wrinkle control **not yet tested** — it tumbles every few minutes after a
  cycle, and that is what 1.6.2 exists for

## FIRST SUCCESSFUL CYCLE — DW-01, 27 Sep 2026, firmware 1.5.1

Dryer cycle detected on battery and the "done" notification arrived. End to end:
motion wake on the INT wire, 12-bit sampling, detection, the 180 s quiet window,
ntfy, phone. Nothing in that chain had ever completed on a battery unit before.

Mounting procedure that produced it, and the one to repeat:

1. Flash, then press RESET
2. Put the lid on and mount it — handling during this is now harmless
3. Leave it still
4. Start the load

Step 3 used to matter enormously: the noise floor trains during a 20-second
settle, and handling the unit taught it the wrong ambient. Since 1.5.1 the floor
drops instantly to any quieter reading, so the first still wake after mounting
corrects it against the real panel.

## Why no battery unit ever recorded a cycle — found 27 Sep 2026

DW-01 ran two complete dryer cycles and logged nothing. The cause was not the
detector, the mounting, or the alerts. **The accelerometer was in the wrong
configuration for measuring.**

`configureMotionInterrupt()` sets the LIS3DH up for *sleep*: 10 Hz, low-power,
and high-pass-filtered data in the output registers. Correct for a chip watching
for movement. Nothing ever put it back before sampling.

| Fault | Effect |
|---|---|
| `FDS` (CTRL_REG2 bit 3) | Output registers carried **filtered** data, and the filter was deliberately reset just before. The burst sampled its settling transient — deterministic, which is why the numbers repeated byte-for-byte across builds |
| Low-power mode | **8-bit: 32 mg per count = 0.3138 m/s²** at ±4 g. The run threshold is 0.080. The sensor could not resolve a quarter of one bit of it |

Fixed by `configureForSampling()` in `power.h`, called before the burst and
undone afterwards so the interrupt is re-armed for sleep. Mode 0 gets it once at
startup — it was affected too; its "idle RMS" of 0.038 was quantisation noise on
a filtered signal, which is why the two modes' numbers never reconciled.

Before and after, same unit, same desk:

```
1.4.3  rms 2.4243  thr 9.6974     8-bit, filtered, settling
1.5.0  rms 0.0408  thr 0.1632     12-bit, raw, live
```

> **Every threshold in this project was calibrated against a signal that no
> longer exists.** Both modes now see raw 12-bit data with gravity removed in
> software. `0.080` is a guess until a real cycle is measured — watch live `rms`
> in `/api/status`, or the cycle log.

**The clue that cracked it** was identical values across different builds. A live
sensor produces noise; byte-identical output means the input is not being
re-read. Three theories about sensor settling were wrong before the raw sample
dump settled it in one boot. Print the samples earlier next time.

## REFINED THE SAME EVENING — the fix is real, the mechanism is not settled

The section below concluded that the unenabled QT rail was the root cause. One
later test complicates the mechanism without weakening the fix.

**DW-01 boots fine with `QT_RAIL_ENABLE 0`** — rail explicitly off, sensor still
present. Its red 3.3 V conductor mod is genuinely fitted and working, so GPIO20
does not power its accelerometer and the rail state is irrelevant to it.

### What the evidence does support

**Two units, both broken, both fixed by the same firmware change.** DW-02 was
never opened, never flexed, never rewired. It worked in mode 0, failed after a
mode 1 flash, stayed failed when flashed back to mode 0, and recovered on
1.14.1. No handling explains that.

A theory that the repair coincided with physical handling was advanced and is
WRONG: it accounts for DW-01 only, and DW-02 is the case it cannot explain.

### The likely mechanism, not yet proven

Probably `gpio_hold_dis()` rather than the rail enable. Deep sleep latches pad
states, and **the latch survives resets, reflashes and power-mode changes** --
which is exactly the signature of DW-02 staying broken in mode 0 after being
broken in mode 1. Release the latch and the pin becomes writable again; the rail
state afterwards is then free to be either, which is why DW-01 works with it off.

### Still unexplained

Why a latched GPIO20 would disable a sensor that does not draw power from it.
If the QT port's I2C pull-ups were on the switched rail that would close the
loop, but DW-01 now scans both devices with the rail off, which argues against
it.

**Do not treat the mechanism as known.** The fix is reproducible on two units;
the explanation is one plausible hypothesis among possibly several.

## ROOT CAUSE, 2 Nov 2026: the STEMMA QT power rail was never enabled

One missing line of firmware explains a month of symptoms, two "failed"
accelerometers, two flat batteries, and several confident wrong diagnoses
including every one below this heading.

```
[i2c] QT rail enabled on NEOPIXEL_I2C_POWER (GPIO20)
[i2c] scan: 0x18 0x36
[accel] LIS3DH ready
```

**GPIO20 gates the second LDO that powers the STEMMA QT port** (and the
NeoPixel). `PARTS.md` describes that LDO as the source of the 17 µA deep sleep
figure. Nothing in the firmware ever drove the pin.

A cold boot leaves the rail enabled, so a freshly flashed unit always worked.
After a deep sleep it is not, and the accelerometer is simply unpowered.

### Everything it accounts for

| Symptom | Actually was |
|---|---|
| `x=0.0000 y=0.0000`, sensor "present but not converting" | unpowered, answering through bus pull-ups |
| `who=FF`, every register 0xFF, "no LIS3DH found" | unpowered |
| Worked right after a flash, broken later | cold boot enables the rail; sleep does not |
| 15 mA average draw, two flat packs | the `while(true)` blink loop that ran whenever the sensor was missing |
| DW-02 failing the same way after one mode-1 flash | same missing line, not a second wiring fault |
| VIN measuring a solid 3.306 V | measured while awake after a reset, when the rail WAS on |

### What should have caught it sooner

**Both units failing identically.** DW-01 and DW-02 have different wiring, were
built weeks apart, and broke the same way. That is a firmware fact, not a
hardware coincidence, and it was visible on 10 Oct.

**The symptom tracked deep sleep, not time or vibration.** Every "it was fine
yesterday" was really "it was fine before it slept".

**An I2C scan takes four lines of code** and was not added until 1 Nov. It
answered in one boot what register dumps could not answer in three weeks:
nothing on the bus means no power, not a broken part.

> Four separate hypotheses were advanced and acted on before this one: a dead
> MEMS element, a stuck FIFO, an intermittent 3.3 V solder joint, and a latched
> GPIO pad. Each was plausible, each fit the evidence available, and each cost a
> flash cycle or a hardware test. The fix was a pin that was never driven.

### Still open

DW-01 is recorded as having the red QT conductor moved to always-on 3.3 V. **If
that mod were working, GPIO20 would be irrelevant to it** — yet enabling the
rail is what fixed it. Either the mod was never completed or it is not doing
what the record claims. Check the board before trusting `UNITS.md` on this.

The rail is driven high at boot but NOT held through deep sleep, so its state
while asleep is undefined. Motion wake currently works (verified 2 Nov, wakes #3
and #7), so something is keeping the sensor alive — establish which before
relying on it across six units.

## The week of silence, 3-10 Oct 2026 — a stuck FIFO, not a dead sensor

Seven days of laundry, no alerts, and the unit looked healthy throughout: banner
printed, WiFi connected, battery reported, motion interrupt firing thousands of
times. Only the thing it exists to do had stopped.

**It was diagnosed as a failed accelerometer. That was wrong.** The part was fine
the whole time. Recording the wrong conclusion alongside the right one, because
the evidence for it was persuasive and will look persuasive again.

### What it actually was

`FIFO_CTRL_REG` (0x2E) stuck at **0x80 — Stream mode**. The default is 0x00,
bypass. Nothing in this project writes that register, but `health.h` captures
1024-sample bursts at 1344 Hz through the FIFO and never restores bypass.

### Why only DW-01, on identical firmware

**DW-01 has the red QT conductor moved to always-on 3.3 V.** That mod exists so
the LIS3DH can hold the interrupt line through deep sleep, and its unrecorded
consequence is that the sensor NEVER power-cycles — not on reset, not on
reflash, not on sleep. Any register left wrong stays wrong forever.

DW-02, still on the switchable QT rail, loses power every sleep and returns to
factory defaults every wake. On 10 Oct the two ran the same binary minutes
apart: DW-02 read a clean `mag 10.07`, DW-01 read zero on every axis.

> **The firmware had been relying on a power cycle it did not know about**, and
> the battery-life mod removes it. All six units are destined for that mod, so
> this was never a DW-01 problem.

### The misdiagnosis, and what should have prevented it

| Evidence | Read as | Actually |
|---|---|---|
| `who=33`, `status=0F`, `x=0.0000 y=0.0000` | dead sensing element | stuck data path |
| VIN 3.306 V, GND 0 V | rules out power, so the part failed | rules out power, nothing more |
| `CTRL_REG5` BOOT did not revive it | confirms death | BOOT reloads trim, NOT user registers |

**What broke the deadlock was the red LED.** Sitting still: no flashes. Moved:
flashes. The interrupt comparator was seeing real acceleration the whole time,
which no dead sensor can do. One observation of the physical device beat an
afternoon of register dumps, and it came from the person holding it, after the
diagnosis had already been declared twice.

> `fifo=80` was sitting in the dump for hours before anyone asked why the ONE
> register not at its default was not at its default.

### The fix — `configureForSampling()`, 1.9.3

1. **Software power-cycle**: ODR to 0, pause, back to 50 Hz. On a sensor that
   cannot be power-cycled, dropping the digital block into power-down is the
   only reset available over I2C
2. **FIFO back to bypass**, and `CTRL_REG5` cleared
3. **Verify by reading a sample**, not a status bit — it must measure about one
   g before the configuration is believed

Recovered on the second wake after flashing: `rms 2.0177`, `0.8727`, `0.1781`.

> An earlier version of check 3 polled STATUS_REG's ZYXDA bit and PASSED on the
> blind unit, because `readReg()` returns 0xFF on a failed read and 0xFF & 0x08
> is true. A health check a broken device passes is worse than none.

### Still outstanding

`health.h` should restore FIFO bypass after its burst capture rather than
leaving `configureForSampling()` to clean up after it. The cleanup makes the
system robust; it does not make the burst path correct.

## Two boot-log messages that look like faults and are not

Both appear on every healthy boot. Written down because they have been
investigated more than once.

**The I2C nack between `[accel] LIS3DH ready` and `[power] fuel gauge ready`:**

```
E (661) i2c.master: I2C transaction unexpected nack detected
[   360][E][esp32-hal-i2c-ng.c:265] i2cWrite(): ... ESP_ERR_INVALID_STATE
```

It is a non-fatal write inside `Adafruit_MAX17048::begin()`. **Established, not
assumed** — on 1.7.1, which retries and then validates:

- `begin()` returns true on the FIRST call, so the failed write is not part of
  its success criterion (no `needed a retry` line is ever printed)
- `fuel gauge ready` now only prints after `cellVoltage()` reads back inside
  2.5–4.5 V, so the part is addressable and answering sanely
- The `[thermal]` line immediately above is a *successful* I2C read on the same
  bus, so the bus itself is healthy at that moment

It is not the accelerometer and not the temperature channel. Ignore it.

> Worth keeping the hardening even though the fault is cosmetic. The
> charge-temperature alarm gates on `cellVoltage()`, so a half-initialised gauge
> stopped being a cosmetic problem on 28 Sep — and "it seems to work anyway" is
> the reasoning that hid the BDU fault for an entire evening.

**`battery 103%`** after a full charge. The MAX17048 is a state-of-charge
estimator, not a coulomb counter, and reads slightly over 100 % on a freshly
topped cell. The alert path uses a clamped value; only this log line shows raw.

## DW-01 is not identical to the rest

Built 18 Sep 2026. It validated the stepped lip and the 1.75 mm snap catch — the
lid snaps down and holds — and those numbers are settled off this unit.

**Its lid has `hook_proj` 0.7 cable barbs.** Every lid from DW-02 on has 1.0,
raised because the lead sat looser than it should. The change is untested.

So if the 1.0 barbs turn out too grabby, **DW-01's lid is the reference for what
0.7 felt like** — do not reprint it to match before deciding which is right.

Its blanking plug also needs reprinting at the split `plug_fit_w` / `plug_fit_h`;
the one printed with it was too tall to enter.

## Reaching a unit — three routes, three conditions

Worked out the hard way on 26 Sep 2026. None of it is guessable.

| | AP portal | LAN server | Serial |
|---|---|---|---|
| **When it runs** | hold BOOT after reset | `POWER_MODE 0` or mains only | USB attached |
| Read status | `/api/status` (page feed) | `/api/status` | boot banner |
| Diagnostics JSON | `/api/diag` | `/api/status` | — |
| Download log | `/api/log.csv` | `/api/log.csv` | — |
| **Edit settings** | the setup form | **Settings form on `/`**, or `/api/save` | — |
| Firmware | `/api/update` | `/api/update` | `pio run -t upload` |

**On a battery unit the LAN server never runs.** `netServer.tick()` lives in
`loop()`, and `POWER_MODE 1` wakes, reports and sleeps without reaching it. The
AP portal is the only network route on battery — which is why `/api/diag` exists
there.

**The button is the AP portal's only trigger**, and on a bonded case it is
sealed inside. That is what the 4-pin connector's maintenance-plug pin is for;
see `FUTURE.md`.

### Reading RSSI, or anything else, without a cable

```
POWER_MODE 0  →  build  →  upload over USB  →  unplug the laptop
curl -k --digest -u admin:<setup password> https://<ip>/api/status
```

Mode 0 keeps WiFi associated and the LAN server up, so the measurement has no
cable in the RF path. Find the IP under the DHCP hostname **`laundry-<device
id>`**; there is no mDNS.

Put `POWER_MODE` back to 1 afterwards, **over USB — not OTA.** A mode 1 build
stops serving the instant it boots, so it cannot confirm itself.

### Firmware over the air

```
curl -k --digest -u admin:<pw> --data-binary "@.pio/build/feather_c6/firmware.bin" \
     https://<ip>/api/update
```

Works on mains/mode 0, and on battery during a portal visit. Rollback is armed,
so an image that boots but cannot join WiFi reverts itself.

> **OTA will happily flash a stale binary and answer "ok, rebooting".** Nothing
> compares what you sent against `src/`, and the version string will not catch
> it either if you did not bump it. Check the `.bin` timestamp before pushing,
> and bump `FIRMWARE_VERSION` for anything going to more than one unit.

**Then check it confirmed itself.** `/api/status` reports `slot` and `image`:

| `image` | Meaning |
|---|---|
| `valid` | confirmed. Rollback cancelled, this build is now the known-good one. |
| `pending` | **on probation — it will revert on the next boot.** Serving requests is not confirmation. |
| `undefined` | normal for a USB-flashed build; esptool does not touch otadata. Not a fault. |
| `invalid` / `aborted` | a previous image failed and was rejected. |

`slot` is `app0` or `app1` — Arduino-ESP32's default partition table names them
that, not `ota_0`/`ota_1`. **It alternates on every successful OTA**, observed
`app0` → `app1` across two consecutive pushes to DW-01. That makes
it the check that catches the two failures a version string cannot: if `slot`
does not flip after an OTA, the image did not take; if it flips *back*, the
update was reverted and you are reading the old build. Both look identical
otherwise when `FIRMWARE_VERSION` was not bumped — as on 26 Sep, when two
separate OTAs to DW-01 both reported `1.2.0`.

> **Until 26 Sep 2026 a battery unit never confirmed anything.**
> `otaConfirmHealthy()` was called at the end of `setup()`, which in
> `POWER_MODE 1` is unreachable — `setup()` ends by calling `batteryWake()`,
> which deep-sleeps and never returns. So every image OTA'd to a battery unit
> would have reverted on its next wake no matter how healthy it was, and OTA was
> effectively unusable on the hardware the fleet is built from. The confirm now
> happens inside `batteryWake()`, at the point where the radio is up — which is
> the real health criterion, and reaching it means the accelerometer answered
> too. A pending image also forces a radio attempt (`otaPendingVerify()` feeds
> `mustReport`), so a fresh build on a quiet machine is not reverted merely for
> having nothing to say.
>
> Residual: a WiFi failure on the first post-OTA wake still triggers a rollback.
> That errs in the safe direction, but on a flaky link an update can bounce.
> Watch it on the first fleet update.

### Changing one setting

**Normally: open `https://<ip>/` and use the Settings box.** Name, Type, quiet
window and Usage — what an owner changes after a unit is on the wall. Changing
Type moves the quiet window to that machine's default automatically —
deliberately, since a dryer left on the washer's 360 s is the DW-01 defect.

**Usage is the home/commercial switch, and it is a real one.** `DUTY_PROFILE` in
`config.h` is only the factory default; `settings.dutyProfile` is read at runtime
through `effective*()` in `settings.h`, so a unit built for home becomes a
commercial unit without a reflash. Commercial halves the running-poll rate and
shortens the sample burst (60/30/400 against 120/15/750), which is what makes a
battery survive 10–40 loads a day. It **also** silences per-load alerts and keeps
health ones — sixty "load is done" pushes a day is noise, not a feature.

It lives on this page rather than only in the portal because a commercial unit is
bonded and mounted on someone else's machine: there is no BOOT button to hold.

**Alerts are editable too** — the three "tell me when" toggles. Switching Usage
moves them to that profile's defaults in view, before you save, so the side
effect is visible rather than discovered later.

All three off silences a unit while it keeps detecting and logging. Over the API
that is `?alerts=none`, **not** an empty `?alerts=` — empty reads as "not
supplied, leave alone" like every other field, so `none` is the explicit empty
set. Otherwise pass the ones you want: `?alerts=done,health`.

Wi-Fi, MQTT and ntfy are *not* on that page. They belong to setup, and the portal
is where an edit that can disconnect a unit should be made on purpose.

By hand, for scripting six of them:

```
curl -k --digest -u admin:<pw> -X POST "https://<ip>/api/save?quiet=180"
```

Parameters go in the **query string even for POST** — `esp_http_server` has no
form-body parser. Absent keys are left alone, so a one-field edit is genuinely
one field. Clearing a field needs the portal.

## Rules

**The ID belongs to the case, not the board.** If a Feather is swapped out during
a repair, the unit keeps its ID and the MAC column changes. This is the failure
a moulded MAC could not survive, and the reason for splitting the two.

**Fill the MAC in at first boot, before the lid goes on.** Once the case is
closed and mounted you need USB access to read it, which means pulling the unit
off the appliance.

**If a case is scrapped, retire its ID.** Do not reuse a number — old log data
will still be carrying it, and a reused ID silently merges two units' history.

## Printing a specific unit

`unit_id` is a string parameter in `enclosure/dw-case.scad`. Either edit it
and re-export, or use `enclosure/export-batch.ps1` to produce all six without
touching the file.
