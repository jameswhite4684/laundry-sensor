# Developer Notes

This file preserves revision context that was previously embedded in production source files. It is not runtime documentation and should not be used to change firmware behavior without checking the corresponding source invariants.

## Firmware versioning

`src/core/config.h` is the single source of truth for `FIRMWARE_VERSION`. Bump
it for every firmware image that will be released or installed through OTA; do
not reuse a version for a different image. The value is shown in diagnostics and
the setup UI, and the OTA downgrade floor rejects firmware older than the highest
version the device has run.

Use `MAJOR.MINOR.PATCH`:

- **Patch** (`1.21.0` to `1.21.1`): bug fixes or security hardening that do not
  add a new capability or break supported compatibility.
- **Minor** (`1.21.0` to `1.22.0`): new, backward-compatible capabilities; reset
  the patch number to zero.
- **Major** (`1.21.0` to `2.0.0`): changes that break supported client
  compatibility, require a data/configuration migration, or otherwise require
  users to change an established workflow; reset minor and patch to zero.

Documentation-only changes do not need a firmware version bump. For this
certificate and TLS release, the version is `1.21.0`: certificate installation is
optional and existing device data is preserved.

## Feedback labeling (1.24.0)

Cycle feedback now targets a specific monotonically assigned log sequence via
`markBySeq`, shared by MQTT, ntfy action buttons, and the authenticated LAN UI.
Health-warning notifications offer only `false_alarm` and `confirmed`; they
publish `<seq>:<tag>` to the derived `<ntfyTopic>-fb` topic, and battery wakes
poll that topic with a persisted ntfy message cursor. Mode 0 polls while idle.
The maintenance portal also exposes all four labels (`false_alarm`, `confirmed`,
`fault_found`, `missed`) for the latest stored cycle. The alert remains before
the log write, but both use the same predicted sequence. The record format is
now `DATALOG_MAGIC` v3: feedback bits are stored active-low so delayed labels
can be added using flash-safe 1-to-0 writes; v1/v2 records remain readable but
cannot be relabeled in place without erasing their sector. No ntfy credentials
are included in notification bodies or action headers.

## On-demand raw waveform dump (1.22.0)

The authenticated LAN-only `GET /api/burst.csv` route captures one 1024-sample
LIS3DH magnitude burst on demand. The handler queues the request; the main loop
performs the blocking FIFO capture into a dedicated buffer, serialized with the
live health burst, and the handler streams the result as CSV with device,
firmware, detector state, live RMS, threshold, and sample count metadata. It is
available only in `POWER_MODE == 0`, uses the final configured HTTP handler slot,
and does not persist data or alter the live health/detection path. See
`docs/burst-dump-spec.md` for the response format and failure behavior.

## Recurring fault: a device that answers before it can measure

Four separate "dead part" diagnoses on this project turned out to be the same
thing — an I2C device acknowledging its address, accepting configuration, and
returning data it had not produced yet. Each cost days.

| Symptom | Reality |
|---|---|
| LIS3DH temperature read `-7, -5, -3, -11` across four still boots | ADC had not converted; output registers held stale content |
| Burst read `x=0 y=0 z=-4` with `STATUS` clear | read inside the dead window after a mode change |
| Sampling RMS of 8 m/s^2 on a motionless desk | read during the post-`begin()` window, so the high-pass filter saw a gravity-sized step |
| MAX17048 reported `0.00 V` against 4.06 V measured at the terminals | VCELL read before the first conversion |

**Why it keeps happening.** An I2C handshake proves a device is powered and
addressable. It proves nothing about whether its analog front end has run. Both
the Arduino libraries and our own code have repeatedly treated a successful
`begin()` as a working sensor.

**What actually catches it.** Not a status bit — `readReg()` returns `0xFF` on a
failed read, and `0xFF & ZYXDA` is true, so a dead bus once *passed* a
data-ready check. What works is asserting on the physical quantity:

- an accelerometer anywhere on earth measures about 1 g
- a connected LiPo sits between 2.5 V and 4.5 V
- a temperature channel moves when you warm the case

**The rule:** after configuring any I2C device, wait, then read a value and
check it is physically plausible before believing the device works. A plausible
reading is the only proof; everything else is the device agreeing to be talked
to.

## Acceleration and I2C

- In the 3-10 Oct 2026 period, DW-01 detected nothing: every wake logged threshold 0.080, the configured floor, and the boot line showed `ctrl4=98` (BDU set). The LIS3DH was on always-on power and retained the BDU bit; ignored I2C write return values hid the problem. It also had stale configuration on the NACK-plagued bus, so every write must be checked and the relevant registers read back.
- DW-01's red QT conductor was moved to always-on 3.3 V so the LIS3DH could hold its interrupt line through deep sleep. The consequence was that the sensor never power-cycled on reset, reflash, or sleep. DW-02, still on switchable rail power, reset to factory defaults every wake. On 10 Oct 2026 both units ran the same binary: DW-02 read 10.07 m/s^2 and DW-01 read zero on every axis. Dropping ODR to zero is the closest available software power-cycle.
- **I2C address float (DW-02, 30 Nov 2026):** DW-02's health records were all zeros -- `mean_rms`, crest, kurtosis, high_band and centroid blank with `spectral_valid` clear across every record -- so the baselines had been learning from nothing. The cause was the accelerometer enumerating at I2C `0x19` while `LIS3DH_ADDR` was hardcoded to `0x18`: `lis.begin(0x18)` failed with `FATAL: no LIS3DH found`, the unit ran "without the sensor", and no cycle ever reached the Running state. The address is set physically by the SDO/SA0 pin (SDO open = `0x18`, pulled high = `0x19`) and had read `0x18` the day before, so the pin was floating -- traced to the always-on 3.3 V sensor-feed joint. Resoldered 30 Nov 2026, after which the scan showed a stable `0x18`, `WHO_AM_I 0x33`, and the thermal channel responding again. The 1.19.1 diagnostics gate the "ready" log on `WHO_AM_I == 0x33`, close the mode-0 fall-through after a FATAL via `accelMissing`, and probe the alternate address after a failed `begin()`. **Resolved in 1.20.0 (minor feature release):** boot probes `0x18` and `0x19` for `WHO_AM_I == 0x33`, uses the responding address across runtime sensor operations and `BurstCapture`, and warns when the selected address differs from the configured default so an intermittent or floating SDO remains visible. This adds a firmware capability, so it takes the next minor version; fixes that add no new capability use a patch increment.

## Health spectral export (CSV logging)

- **All-zero spectral columns, a second and separate cause -- a reset-order logging bug (1 Dec 2026):** DW-01 (f64a80, dryer) logged the same all-zero `mean_rms`/`crest`/`kurtosis`/`high_band`/`centroid` with `spectral_valid` clear as DW-02 had -- across battery cycles AND a mode-0 (continuous) cycle where the detector was confirmed Running with strong vibration (`peak_rms` 1.94). But DW-01's accelerometer is healthy and detection works, so the DW-02 address-float explanation (above) does not apply here. `/api/diag.txt` proved the pipeline WORKS: real per-burst features (`crest 4.16 kurt 1.39 centroid 71Hz` ...), a real learned baseline, and a real finding -- `spectral_centroid baseline 246.13 -> 106.61, z -6.0` ("the mix of frequencies has shifted ... wear somewhere in the drive train"). That 246->106 Hz is the "-57% vs normal" ntfy alert the owner saw, and it coincides with a dryer squeak first heard ~Sun 30 Nov. The health monitor had real data the whole time; only the CSV/MQTT export was blank. This retires the earlier "confirm the CSV shows spectral_valid=1" acceptance test -- that test was invalid.
- **Root cause (main.cpp):** `healthOnCycleFinished()` builds the real `CycleFeatures`, calls `health->addCycle()` (which fires the finding), stashes `lastHealthSeverity`, then calls `healthResetCycle()` at its end (~L762), zeroing `haveBurstFeatures`, `cycleRmsSum` and `cycleRmsCount`. `logCycle()` runs AFTER it (its own comment at ~L2695 notes the ordering) and reads those now-zeroed globals (~L2735), so `r.meanRms` resolves to 0 (count is 0) and the `if (haveBurstFeatures)` block is skipped, leaving `spectral_valid` clear and the four spectral columns 0. `healthSeverity` survives only because it rides a separate `lastHealthSeverity` the reset does not clear; the features were never given the same carry. The MQTT `T_RECORD` JSON (same globals) is zeroed identically. Detection and the health decisions are unaffected -- export only.
- **Consequence:** the CSV `mean_rms`/spectral columns and the `spectral_valid` flag have never reflected reality, in any power mode. "CSV shows `spectral_valid=1`" is not a valid acceptance test until this is fixed.
- **Fix:** in `healthOnCycleFinished()`, stash `cf.meanRms` + `cf.spectralValid` + the four features into `lastHealth*` holders BEFORE `healthResetCycle()` (mirroring `lastHealthSeverity`), and have `logCycle()` read those holders instead of the live globals; clear them where `lastHealthSeverity` is cleared. (Alternative: relocate `healthResetCycle()` to after `logCycle()` in `onCycleFinished()`, but verify the `POWER_MODE==1` RTC save at ~L1635 still runs before the reset. The stash is safer and matches the severity pattern.) Add a HEALTH test asserting a burst-bearing cycle logs the flag set and non-zero features. Spec: `docs/csv-spectral-logging-spec.md`.
- **Operational:** do NOT reset DW-01's health baseline -- it is real, learned (~31 cycles, centroid ~246 Hz) and currently flagging a genuine drive-train anomaly. The `/api/health/reset` endpoint exists for *poisoned* baselines (the DW-02 dead-sensor case), not this one.

## Detector and power behavior

- On 29 Nov 2026, a presumed timer wake on DW-01 was observed with a DT-830L meter in its 5 A DC-current range: the display briefly showed about 0.03 A, then about 0.02 A for roughly 8 seconds, and fell through 0.01 A to 0.00 A as the unit slept. At this range 0.00 A means below the meter's resolution, not zero; the meter may also miss short peaks. The wake interval was not timed, so the 15-minute configured backstop was not independently verified. Sustained 0.02 A for 8 seconds is about 0.044 mAh per wake, or 4.2 mAh/day if repeated every 15 minutes; this excludes the initial transient, sleep current, and any missed peaks.
- Until 27 Sep 2026, the noise-floor comment claimed downward-only adjustment but the arithmetic was symmetric.
- The charge-temperature warning was enabled on 28 Sep 2026 after a working-register comparison. It had previously been disabled based on a blow-dryer test that moved only one count; BDU was freezing LIS3DH output registers during that test. A rerun on firmware 1.6.2 showed room 31, blow-dryer 1, cooled-room 31 (roughly 1 count per degree), but the channel was inverted and thermal.h now flips it at the source.
- **Charge-temperature false positive (30 Nov 2026):** A fully charged but unplugged sensor stayed above 4.15 V while mounted on a normally warming washer, and the voltage fallback misclassified that as charging, sending "Unplug this sensor." **Fixed in 1.20.1:** the warning now requires the existing charge-rate-derived external-power flag; this keeps the temperature threshold and latch but avoids treating resting battery voltage as USB evidence. The board has no wired VBUS-sense input, so a full battery connected at cold boot can remain ambiguous until charging current is observed. Cycle-done notifications remain independent.
- **Charge-temperature, plugged-in-on-machine (STILL OPEN, planned):** 1.20.1 fixed the battery-mode false positive, but a unit run on USB *while mounted on a machine* -- a real customer deployment -- is unaddressed. The alarm fires on `delta >= THERMAL_RISE_ALARM_COUNTS` counts over the coldest-ever reading, and a normally running dryer heats the bonded sensor by about that much every cycle (~1 count/degree), so a plugged-in unit would alarm every run, or need a threshold so high it misses a real cell. The signal cannot distinguish normal appliance heat from a dangerous cell. **Planned fix:** attribute heat by its source using the machine-running state the product already tracks, plus the temperature trend -- appliance heat rises during a run and *decays after the machine stops*, while a failing cell is hot while the machine is idle or *still rising after it stopped*. Extend the pure `thermalAlarmTransition()` with `machineActive` (detector Running, or within a cooldown window after the last cycle finished) and `deltaRising` inputs: suppress while `machineActive`, alarm when idle and rising, and keep a conservative `EXTREME_CEILING` backstop that alarms regardless of machine state so a runaway during continuous running is still caught. Keep the 1.20.1 charge-current gate (`onExternalPower`) and the hysteresis. Needs `lastCycleFinishedAt` and `previousDelta` carried in RTC/state. **Honest limitation:** this is the most a single *uncalibrated, relative* sensor can do -- a temporal heuristic, not a true cell-temperature safety system; a dedicated calibrated cell thermistor is the real answer for a shipped safety-critical product.
- `PIN_IDENTIFY_MODE` documentation said "high" until 18 Sep 2026, incorrectly suggesting 3.3 V. Unconfigured ESP32 pins float high, while one pin driven low identifies the target.

## Data record compatibility

- On 27 Sep 2026, `DL_FLAG_RF_VALID` and `DL_FLAG_TEMP_VALID` were carved out of reserved record space. Before those flags existed, old records had zero in the fields and could appear to contain valid RSSI or temperature data when the values were absent.
- `DL_FLAG_THERMAL_ALARM` spent the final flag in the record byte on 28 Sep 2026. It was not needed for behavior but is reclaimable for a future flag if the data is no longer considered important.
- The last 9 bytes of `CycleRecord` were spent on 27 Sep 2026. Adding fields without moving to a new `DATALOG_MAGIC` and a compatibility reader would shear the ring buffer against records already written.
- **SHT40 cycle readings (1.23.0):** The SHT40 is measured with CRC-8 validation; mode 0 samples while Running, while mode 1 takes one measurement per wake and carries sums/counts in RTC memory until cycle close. New records use a compact v2 encoding in the same 64-byte flash slot and `DATALOG_MAGIC` v2; the reader still decodes v1 records and leaves their ambient fields invalid. `/api/status` and `log.csv` expose absolute surface temperature and humidity only when `DL_FLAG_AMBIENT_VALID` is set. The LIS3DH relative `tempDelta` remains unchanged. This health feature does not change the separate charge-temperature alarm.

## Diagnostics and notification incidents

- On 27 Sep 2026, DW-01 completed two dryer cycles while no diagnostic data was collected. It had no serial connection in deep-sleep battery mode, `loop()` and the LAN server were not running, and the sealed case had no usable button. The resulting boot-banner ring and `/api/diag.txt` endpoint preserve later diagnostics across these conditions.
- On 18 Sep 2026, the MQTT discovery log falsely reported `[mqtt] discovery published` after `[mqtt] connecting... failed rc=-2`; `mqttPublish()` had silently no-op'd while disconnected. The code now only logs successful publishing and avoids payload work on a dead connection.
- A 27 Sep 2026 MQTT/ntfy incident showed `[alert] delivery: ntfy` with no discoverable topic. The topic is an address that users need to type, so it is intentionally exposed through the settings API, while credentials remain hidden.
- Serial banner history: on 3 Oct 2026 retained dumps began with `=== Laundry Sensor 1.7.2 ===` despite banner suppression because `Serial.println` ran before the ring and capture decision were initialized. This could consume a significant fraction of the ring buffer.
- On 27 Sep 2026, `mains/battery` nag timers both arrived at 21:25 after a dryer finished. `millis()` reset on each wake and made the elapsed nag interval look enormous. The virtual RTC clock is required for reminder state across wakes.
- **Security page and CA certificates (1.21.0):** The Security tab continues to show the active certificate's SHA-256 fingerprint and first-visit trust guidance. The default remains a device-generated self-signed certificate. For company deployments, an operator can enter the DNS FQDN used in the browser and download a CSR; the device generates and retains the private key, and only the CSR leaves the device. The uploaded PEM must contain the leaf first, followed by any intermediate certificates, match the pending private key, and include the requested FQDN as a DNS Subject Alternative Name. The device stores the active certificate chain and key together, and keeps the existing certificate active if validation or storage fails. Installation reboots the device. The browser remains responsible for validating the CA trust chain; public CAs require a publicly verifiable domain, while a private CA can issue internal names. The uploaded chain is limited to 4096 bytes. Factory reset removes custom and pending certificate material. Automatic renewal is not supported.
- **TLS policy (1.21.0):** The HTTPS server requires TLS 1.3 and permits only the TLS 1.3 AES-128-GCM-SHA256 and AES-256-GCM-SHA384 suites. TLS 1.2 remains available to outbound HTTPS clients; the server-only policy does not change those connections.

## Wi-Fi and NVS exhaustion

- **Symptoms and diagnosis:** Firmware 1.17.1 and 1.17.2 still logged Wi-Fi timeouts/retries. In 1.17.3, the device reported status 254 (`WL_STOPPED`), station-mode startup failure, and `WiFi.begin()` status 4 (`WL_CONNECT_FAILED`). Debug logs then showed `ESP_ERR_NVS_NOT_ENOUGH_SPACE` while setting Wi-Fi mode and a failed NVS write for the anti-downgrade version floor. This was a storage failure, not evidence of a rejected password.
- **Storage pressure:** The NVS partition is only 20 KB (`0x5000`). Legacy hourly history used 128 per-hour keys (`hr0` through `hr127`) despite a comment describing a 32-slot ring. Those keys shared the partition with settings and provisioning data; Arduino also persisted a duplicate Wi-Fi configuration even though the application stores and supplies its own credentials.
- **Fix shipped in 1.17.4 (PR #10):** Disable Arduino Wi-Fi persistence with `WiFi.persistent(false)` and report failed version-floor writes. Migrate the history to one compact 32-summary blob, retaining the newest 32 records and removing obsolete keys. The recent legacy records remain until the blob is committed, allowing an interrupted migration to retry.
- **Device result:** On 30 Nov 2026, DW-01 running 1.17.4 in power mode 0 (mains, continuous) connected, received an IP address, and started its HTTPS server. RSSI was -80 dBm, which is weak. This confirms station startup worked for that boot, not connection reliability; it does not verify battery-mode reconnects or confirm history migration completed on the device.
- **Battery-mode capture:** A later 1.17.4 log showed motion wake active on GPIO1 and a 900-second scheduled sleep. Captured wake lines were motion-triggered (`src65`, `m9/t0`); the COM5 disconnect/reconnect is consistent with USB serial disappearing during deep sleep. Because output was missed during reconnects, exact wake intervals cannot be inferred. Initially the battery was believed depleted and charging when the gauge reported `0.00V`; after charging, the user measured 4.06 V while firmware still reported `0.00V`. The I2C scan saw address `0x36`, which confirms a device responds but not that its VCELL register returns valid data.
- **Battery-gauge diagnostic change (30 Nov 2026):** On an invalid MAX17048 VCELL reading, firmware now waits 250 ms and retries once. If it remains outside the accepted 2.5–4.5 V range, it logs the IC version and treats the gauge as unavailable; battery reporting continues to use unknown values rather than inventing a percentage. Feather C6 builds and focused tests passed. As of 30 Nov 2026 both DW-01 and DW-02 run 1.18.0 with this retry. The invalid reading was traced to a race reading VCELL before the gauge's first conversion -- the same "answers before it can measure" fault described at the top of this file -- which the retry addresses.
- **MQTT opt-in change (30 Nov 2026):** Firmware version bumped to 1.18.0 for this feature and battery-diagnostic update. MQTT remains compiled in but fresh settings now default to disabled with blank broker credentials. Both setup and maintenance portals expose an enable toggle and require a broker address before enabling; disabling retains saved broker details. Connection, discovery, publish, and client-loop work are gated by the saved setting. Existing NVS settings are preserved, so previously configured devices may need MQTT switched off in the portal. The Feather C6 build, 10 focused settings checks, and page-size guard passed. The two firmware stub-link checks that had been failing for missing `driver/gpio.h` and `esp_system.h` had those stubs restored in commit ae6e654; re-run the full runner to confirm they now link.
- **Health-baseline visibility and reset (1.19.0, 30 Nov 2026):** Learned baselines live in the NVS `health` blob and survive a reflash by design (a power blip should not erase weeks of learning), so the poisoned zero-baselines from the dead-sensor period above persisted across every reflash and kept being restored as "22 cycles learned". The only resets were the MQTT `health_ack` topic and a full factory reset; with MQTT opt-out by default since 1.18.0, a unit with MQTT off had no non-destructive way to clear baselines. 1.19.0 adds a digest-authed LAN endpoint `POST /api/health/reset` that removes the `health` blob, stamps the clear time to NVS key `hlth_clr` (only when the clock is NTP-synced, > 2020), and reboots so the in-memory monitor cannot re-persist the old state; a maintenance-portal "Reset health baselines" button with a two-step confirm (no modal dialog, since the action reboots); and a "Health baseline" status card showing state (Learning/Established), warm-up progress (`cyclesObserved` / `warmupCycles` = 20) and the last-cleared timestamp. Added `warmedUp()`/`warmupTarget()` accessors; `main.cpp` pushes the three scalars to the web layer each service tick so `netserver.h` never needs the `HealthMonitor` type. Built, flashed to DW-02 and verified on 30 Nov 2026: the card renders, the button clears and reboots, and `Last cleared` populated (shown in UTC). Last-cleared stamps only on the LAN reset path, not the MQTT ack, and not factory reset, which runs before NTP.
- **Runtime estimate:** The boot message's "2-3 years" is a projection, not a measured result. `PARTS.md` estimates 2.8 years at three loads/week, 18 months at seven, and 10 months at fourteen, assuming motion wake, permanent sensor power, removal of the breakout LED, and other modeled currents. Continuous mode 0 is not a battery mode and can drain a 2000 mAh pack in about a day. Verify runtime from post-charge battery data over several weeks.
- **Validation and follow-up:** Feather C6 builds passed in battery and continuous modes; focused migration tests cover record retention and retry after a failed compact write. The full test runner had 19 suites/374 assertions pass; its two firmware-stub link checks had been failing because `test/stubs` lacked `driver/gpio.h` and `esp_system.h`, both restored in ae6e654 (re-run to confirm the link). Still verify NVS/history migration and Wi-Fi reconnects on the device in battery mode. The reported Wi-Fi RSSI was weak (-80 dBm). Redact setup credentials from shared serial logs.

- **Power-source & Mode display (planned; spec in `docs/power-source-and-mode-spec.md`):** The LAN page prints "USB" whenever `batteryPct < 0`, but `-1` is the gauge-read-failed sentinel (`fuelGaugeOk == false`), not a USB signal -- seen on f64a80 whose MAX17048 returns `-1`. Planned fix splits the field into **Mode** (compile-time `POWER_MODE`, certain) and **Power source** (`Battery %`/`External`/`Gauge not reading`, from `rtc.onExternalPower` + `fuelGaugeOk`; never "USB" for a failed read). `status.h` gains `mode`/`external`/`gauge_ok`. Optional + bench-gated: an ESP32-C6 USB-Serial/JTAG bus-connected probe as a gauge-independent external-power source that would also harden the thermal "charging + hot" alarm. Display half lands with the tabbed-UI rework (Claude); firmware half + probe are open -- do not double-edit `hIndex`'s power line.

## HTTP and settings history

- The LAN Security tab stores a 1-60 minute Digest challenge renewal interval
  separately from the failed-login lockout duration. Digest renewal is not a
  browser sign-out because browsers may silently reuse saved credentials; the
  lockout state is runtime-only and clears on restart. The two status pages use
  a browser-local C/F display preference; sensor records and APIs remain Celsius.
- Firmware 1.25.0 adds configurable login lockout settings. Settings v2 records
  migrate without losing existing values; lockout defaults to enabled for five
  minutes, while disabling it retains the progressive authentication delay.
- On 27 Sep 2026, live vibration status was added after DW-01 ran through two complete dryer cycles while the status endpoint reported thresholds but not the actual machine signal. The portal's live view is calibration-oriented; the LAN endpoint makes live data reachable while an appliance-mounted unit is sealed.
- `queryArg()` and `hSave()` were historically located inside `#if DATALOG_ENABLED`; `reg("/api/save")` was unconditional, so disabling the datalog could produce a compile failure for a missing `hSave()` even though settings writes are independent of logging.
- The power-mode banner was added because development toggled `POWER_MODE` for RSSI, LAN access, and log collection. On 26 Sep 2026, three indistinguishable 1.2.0 binaries resulted from changing power mode without changing `FIRMWARE_VERSION`; the banner now reports the mode and preset.
- Every endpoint previously lived in `portal.h`, so it only ran in access-point mode. A documented LAN collection route could not reach any server, making fleet collection require local button interaction. Settings writes remained AP-only until 26 Sep 2026; LAN write support now uses the same writer as the AP portal.
- WiFi network scanning previously called the blocking `WiFi.scanNetworks()` inside the request handler and froze the web server, including live status polling.

## Configuration history

- `QT_RAIL_ENABLE` was tested against DW-01's red QT conductor on 2 Nov 2026; the setting can distinguish always-on sensor wiring from the switched STEMMA rail. The rail also powers the NeoPixel, accounting for about 1 mA of idle draw.
- `I2C_SCAN_AT_BOOT` is a diagnostic bypass added after DW-02 lost its sensor on firmware 1.13 and recovered on 1.14. The scan performs many I2C transactions before sensor initialization, so setting it to 0 allows an otherwise identical build to test whether it contributes to a bus-startup failure.
- The Adafruit ESP32-C6 Feather's A0 pin is GPIO1, not GPIO0. Earlier config and setup documentation incorrectly identified it as GPIO0; the board variant confirms GPIO1 and it supports deep-sleep wake.
- The duty-profile values were previously duplicated in `config.h` and `settings.h`. Editing a cadence in `config.h` changed compile-time constants while the effective interval functions continued using hardcoded copies.
- The motion-wake pin could float high when unconnected, causing repeated wakeups and substantial battery drain. It is now pulled low and GPIO wake is only armed when the INT wire is detected.
- The wired-motion sleep interval originally remained 120 seconds even after wake-on-motion was detected, so a wired unit woke every two minutes and on motion. It now uses the longer idle interval that is appropriate for an accelerometer-controlled cycle start.
- The LIS3DH I2C recovery was added after switched-STEMMA power cycles silently masked a bus/master-state bug. Moving the sensor to always-on power exposed it; a firmware update could then leave a unit without a detected LIS3DH until battery disconnect. SCL is pulsed to recover the slave and STOP is issued manually.
- The health check originally polled `STATUS_REG` ZYXDA and passed despite failed reads returning `0xFF`; it let a broken bus appear healthy for a week. The present check reads output magnitude instead.
- Settings editing originally lived only in `portal.h` and access-point mode, so sealed or LAN-only units could not change settings remotely.
- A LAN partial-settings save on 26 Sep 2026 reset unrelated MQTT, WiFi, and duty-profile fields and could replace the WiFi password with an example placeholder. Absent settings fields now mean "leave unchanged."
- An out-of-range quiet-window value used to force every unit to 360 seconds (the washer value), including dryers that require 180 seconds.
- The web settings page previously used a growing single `snprintf` buffer and exhausted mbedTLS memory on 27 Sep 2026. It is now streamed in fixed chunks.
- `RtcState` magic `52` was bumped on 27 Sep 2026 when RF and temperature fields changed, so old RTC memory could not be misread after OTA. Future layout changes must bump the magic.
- I2C/LIS3DH register helpers were moved from `power.h` to `i2cbus.h` on 1 Nov 2026 because mode-0 builds could not reach them. This belonged to I2C plumbing rather than power mode.
- The LIS3DH had previously run in low-power 8-bit, high-pass-filtered motion mode for burst sampling. The raw sample dump on 27 Sep 2026 showed filtered, quantized values, and that configuration could not resolve the detector threshold. Burst sampling now uses a 100 Hz, +/-4g, unfiltered configuration.
- The thermal `CTRL_REG4`/BDU incident was found on 27 Sep 2026: BDU held acceleration output registers frozen after configuration. The thermal implementation now reads complete pairs and no longer changes `CTRL_REG4`.
- Device IDs previously came through `WiFi.macAddress()` during config load, before the WiFi driver started, producing `000000` and caching it because a zero character is not a null. They now come from EFUSE.
- Status reporting originally omitted delivery-channel state, and DW-01 ran dryer cycles without notification on 27 Sep 2026. It now exposes ntfy/MQTT/alert state and OTA image state.
- The OTA image slot name was once written as `ota_0`/`ota_1`; ESP-IDF uses `app0`/`app1`, confirmed against DW-01 on 26 Sep 2026.
- RTC detector state from bad LIS3DH samples survived software resets and could make later fixes appear ineffective. RTC magic bumps discarded corrupted state on 27 Sep 2026 and subsequent layout/data changes.

## Known issues

### Cycle feedback buttons active before a markable cycle exists (low severity, open)

On a unit whose datalog still holds a cycle record from an earlier firmware (the
`logcount` count in NVS and the record itself both survive a reflash),
`latestSequence()` decodes it -- it accepts v1/v2/v3 -- so Status reports its
`latest_seq` (e.g. 0). The LAN
UI enables the feedback buttons whenever `latest_seq` is non-null
(`netserver.h`, the `b.disabled=d.latest_seq===null` line, ~L1069), so the
buttons are clickable. Clicking POSTs `/api/feedback?seq=0`, which calls
`markBySeq` (`datalog.h` ~L463); that correctly refuses because the record is not
v3 (`bytes[0] != DATALOG_MAGIC`) -- old active-high feedback bits can't be
relabeled in place on NOR flash -- and the client shows the generic
"Could not save feedback; refresh and retry."

The firmware is behaving correctly in refusing the write -- the bug is the UI
advertising a labelable sequence for a cycle that cannot be labeled. Fix, in one
pass: report `latest_seq` only when the latest record is actually markable
(decodes AND is v3), so the buttons disable on their own for old-format records;
replace the generic error with a "nothing to label yet" state. Only reproduces
when the latest record is non-v3 (a pre-1.24 record left in the ring); clears once
a v3 cycle runs. See docs/feedback-markable-gating-spec.md. Fix is a patch bump.

Planned in the same pass: move the Cycle feedback fieldset from the Status panel
to the Notifications panel (`netserver.h` ~L826). Labeling a cycle is the
response to a detection alert, so it belongs with the ntfy topic and MQTT
settings (the rest of the feedback loop), not on Status. Portal
(`portal_page.h`) has its own feedback block and is unaffected.
