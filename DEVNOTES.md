# Developer Notes

This file preserves revision context that was previously embedded in production source files. It is not runtime documentation and should not be used to change firmware behavior without checking the corresponding source invariants.

## Acceleration and I2C

- In the 3-10 Oct 2026 period, DW-01 detected nothing: every wake logged threshold 0.080, the configured floor, and the boot line showed `ctrl4=98` (BDU set). The LIS3DH was on always-on power and retained the BDU bit; ignored I2C write return values hid the problem. It also had stale configuration on the NACK-plagued bus, so every write must be checked and the relevant registers read back.
- DW-01's red QT conductor was moved to always-on 3.3 V so the LIS3DH could hold its interrupt line through deep sleep. The consequence was that the sensor never power-cycled on reset, reflash, or sleep. DW-02, still on switchable rail power, reset to factory defaults every wake. On 10 Oct 2026 both units ran the same binary: DW-02 read 10.07 m/s^2 and DW-01 read zero on every axis. Dropping ODR to zero is the closest available software power-cycle.

## Detector and power behavior

- On 29 Nov 2026, a presumed timer wake on DW-01 was observed with a DT-830L meter in its 5 A DC-current range: the display briefly showed about 0.03 A, then about 0.02 A for roughly 8 seconds, and fell through 0.01 A to 0.00 A as the unit slept. At this range 0.00 A means below the meter's resolution, not zero; the meter may also miss short peaks. The wake interval was not timed, so the 15-minute configured backstop was not independently verified. Sustained 0.02 A for 8 seconds is about 0.044 mAh per wake, or 4.2 mAh/day if repeated every 15 minutes; this excludes the initial transient, sleep current, and any missed peaks.
- Until 27 Sep 2026, the noise-floor comment claimed downward-only adjustment but the arithmetic was symmetric.
- The charge-temperature warning was enabled on 28 Sep 2026 after a working-register comparison. It had previously been disabled based on a blow-dryer test that moved only one count; BDU was freezing LIS3DH output registers during that test. A rerun on firmware 1.6.2 showed room 31, blow-dryer 1, cooled-room 31 (roughly 1 count per degree), but the channel was inverted and thermal.h now flips it at the source.
- `PIN_IDENTIFY_MODE` documentation said "high" until 18 Sep 2026, incorrectly suggesting 3.3 V. Unconfigured ESP32 pins float high, while one pin driven low identifies the target.

## Data record compatibility

- On 27 Sep 2026, `DL_FLAG_RF_VALID` and `DL_FLAG_TEMP_VALID` were carved out of reserved record space. Before those flags existed, old records had zero in the fields and could appear to contain valid RSSI or temperature data when the values were absent.
- `DL_FLAG_THERMAL_ALARM` spent the final flag in the record byte on 28 Sep 2026. It was not needed for behavior but is reclaimable for a future flag if the data is no longer considered important.
- The last 9 bytes of `CycleRecord` were spent on 27 Sep 2026. Adding fields without moving to a new `DATALOG_MAGIC` and a compatibility reader would shear the ring buffer against records already written.

## Diagnostics and notification incidents

- On 27 Sep 2026, DW-01 completed two dryer cycles while no diagnostic data was collected. It had no serial connection in deep-sleep battery mode, `loop()` and the LAN server were not running, and the sealed case had no usable button. The resulting boot-banner ring and `/api/diag.txt` endpoint preserve later diagnostics across these conditions.
- On 18 Sep 2026, the MQTT discovery log falsely reported `[mqtt] discovery published` after `[mqtt] connecting... failed rc=-2`; `mqttPublish()` had silently no-op'd while disconnected. The code now only logs successful publishing and avoids payload work on a dead connection.
- A 27 Sep 2026 MQTT/ntfy incident showed `[alert] delivery: ntfy` with no discoverable topic. The topic is an address that users need to type, so it is intentionally exposed through the settings API, while credentials remain hidden.
- Serial banner history: on 3 Oct 2026 retained dumps began with `=== Laundry Sensor 1.7.2 ===` despite banner suppression because `Serial.println` ran before the ring and capture decision were initialized. This could consume a significant fraction of the ring buffer.
- On 27 Sep 2026, `mains/battery` nag timers both arrived at 21:25 after a dryer finished. `millis()` reset on each wake and made the elapsed nag interval look enormous. The virtual RTC clock is required for reminder state across wakes.

## Wi-Fi and NVS exhaustion

- **Symptoms and diagnosis:** Firmware 1.17.1 and 1.17.2 still logged Wi-Fi timeouts/retries. In 1.17.3, the device reported status 254 (`WL_STOPPED`), station-mode startup failure, and `WiFi.begin()` status 4 (`WL_CONNECT_FAILED`). Debug logs then showed `ESP_ERR_NVS_NOT_ENOUGH_SPACE` while setting Wi-Fi mode and a failed NVS write for the anti-downgrade version floor. This was a storage failure, not evidence of a rejected password.
- **Storage pressure:** The NVS partition is only 20 KB (`0x5000`). Legacy hourly history used 128 per-hour keys (`hr0` through `hr127`) despite a comment describing a 32-slot ring. Those keys shared the partition with settings and provisioning data; Arduino also persisted a duplicate Wi-Fi configuration even though the application stores and supplies its own credentials.
- **Fix shipped in 1.17.4 (PR #10):** Disable Arduino Wi-Fi persistence with `WiFi.persistent(false)` and report failed version-floor writes. Migrate the history to one compact 32-summary blob, retaining the newest 32 records and removing obsolete keys. The recent legacy records remain until the blob is committed, allowing an interrupted migration to retry.
- **Device result:** On 30 Nov 2026, DW-01 running 1.17.4 in power mode 0 (mains, continuous) connected, received an IP address, and started its HTTPS server. RSSI was -80 dBm, which is weak. This confirms station startup worked for that boot, not connection reliability; it does not verify battery-mode reconnects or confirm history migration completed on the device.
- **Battery-mode capture:** A later 1.17.4 log showed motion wake active on GPIO1 and a 900-second scheduled sleep. Captured wake lines were motion-triggered (`src65`, `m9/t0`); the COM5 disconnect/reconnect is consistent with USB serial disappearing during deep sleep. Because output was missed during reconnects, exact wake intervals cannot be inferred. The battery was depleted and charging when the gauge reported `0.00V`, so that reading is not yet a confirmed gauge fault; recheck after charging.
- **Runtime estimate:** The boot message's "2-3 years" is a projection, not a measured result. `PARTS.md` estimates 2.8 years at three loads/week, 18 months at seven, and 10 months at fourteen, assuming motion wake, permanent sensor power, removal of the breakout LED, and other modeled currents. Continuous mode 0 is not a battery mode and can drain a 2000 mAh pack in about a day. Verify runtime from post-charge battery data over several weeks.
- **Validation and follow-up:** Feather C6 builds passed in battery and continuous modes; focused migration tests cover record retention and retry after a failed compact write. The full test runner had 19 suites/374 assertions pass, but its two firmware-stub link checks fail because `test/stubs` lacks `driver/gpio.h` and `esp_system.h`. Still verify NVS/history migration and Wi-Fi reconnects on the device in battery mode. The reported Wi-Fi RSSI was weak (-80 dBm). Redact setup credentials from shared serial logs.

## HTTP and settings history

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
