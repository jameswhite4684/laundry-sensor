// config.h - Everything you need to edit lives in this file.
//
// Copy nothing, change nothing else. Set your WiFi and MQTT details, pick
// MACHINE_TYPE, flash, then run the calibration pass described in README.md.

#pragma once

#include <stdint.h>

// Firmware version. Bumped on every release; the OTA layer records the last
// applied version in NVS so a retained update command cannot reflash forever,
// and the setup page shows it so a customer can tell you what they are running.
#define FIRMWARE_VERSION "1.22.0"

// ---------------------------------------------------------------------------
// 1. Identity
// ---------------------------------------------------------------------------

// Which appliance is this board stuck to? Selects the tuning preset.
//   1 = washer  (longer quiet window, higher threshold)
//   2 = dryer   (shorter quiet window, lower threshold)
#define MACHINE_TYPE 2

// Human-readable name shown in Home Assistant.
#define NODE_NAME "Dryer"

// ---------------------------------------------------------------------------
// 2. Network
// ---------------------------------------------------------------------------

#define WIFI_SSID "your-ssid"
#define WIFI_PASSWORD "your-password"

// ---------------------------------------------------------------------------
// 3. MQTT / Home Assistant
// ---------------------------------------------------------------------------

#define MQTT_ENABLED 1  // Compile MQTT support; fresh device settings default off.
#define MQTT_HOST ""
#define MQTT_PORT 1883
#define MQTT_USER ""
#define MQTT_PASSWORD ""

// Publish Home Assistant MQTT Discovery config so entities appear
// automatically. Requires the MQTT integration in HA.
#define HA_DISCOVERY 1

// ---------------------------------------------------------------------------
// 4. Direct push notification (works with or without MQTT)
// ---------------------------------------------------------------------------

// ntfy.sh: free, no account. The device generates a random topic during setup;
// anyone who knows it can read and post to it.
#define NTFY_ENABLED 1
#define NTFY_SERVER "https://ntfy.sh"

// TLS certificate validation for the notification server.
//
// Leave NTFY_ROOT_CA_SET at 0 and the HTTPS connection is encrypted but NOT
// authenticated, because certificate checks are skipped. Anyone positioned to
// intercept traffic can then read your alerts and, worse, learn the ntfy topic
// -- which on the public ntfy.sh server is the ONLY thing protecting it.
//
// Acceptable on your own bench. Not acceptable in anything you sell. To fix it:
//
//   openssl s_client -showcerts -connect ntfy.sh:443 </dev/null
//
// take the LAST certificate in the chain (the root), paste it below in PEM form,
// and set NTFY_ROOT_CA_SET to 1. The certificate is deliberately not shipped
// pre-filled here: a hard-coded root that later gets rotated turns into silently
// broken notifications, and it should be a decision you made and dated rather
// than one you inherited.
//
// Self-hosting ntfy with your own certificate avoids the whole problem and is
// the better answer for a commercial deployment.
#define NTFY_ROOT_CA_SET 0
#define NTFY_ROOT_CA \
  "-----BEGIN CERTIFICATE-----\n" \
  "-----END CERTIFICATE-----\n"

// ---------------------------------------------------------------------------
// 5. Hardware pins
// ---------------------------------------------------------------------------

// I2C pins.
//   Adafruit ESP32-C6 Feather (5933):  SDA=19, SCL=18   <-- default below
//   ESP32-C6 DevKitC-1:                SDA=6,  SCL=7
//   ESP32-C3 SuperMini:                SDA=5,  SCL=6
//   Classic ESP32 DevKit:              SDA=21, SCL=22
#define PIN_SDA 19
#define PIN_SCL 18

// LIS3DH I2C address default. Boot probes both 0x18 and 0x19 by WHO_AM_I and
// uses the responding address, while warning if it differs from this default.
#define LIS3DH_ADDR 0x18
extern uint8_t lis3dhAddr;

// Onboard LED. Set to -1 to disable.
//   Adafruit ESP32-C6 Feather: 15, active HIGH
//   ESP32-C3 SuperMini:         8, active LOW
#define PIN_LED 15
#define LED_ACTIVE_LOW 0

// Button held at power-on. Two tiers, because these are very different needs and
// conflating them was a real bug: with only factory reset available, a customer
// who wanted to install a firmware update had to WIPE their WiFi settings to get
// at the portal, then set the whole device up again.
//
//   held briefly  -> MAINTENANCE mode. Portal opens, settings kept intact,
//                    firmware upload offered. This is the normal update path.
//   held long     -> FACTORY RESET. Settings wiped. Recovery only.
//
// GPIO9 is the BOOT button on the Adafruit ESP32-C6 Feather and most C3/C6
// boards. Active LOW with an internal pull-up.
#define PIN_FACTORY_RESET 9

// Hold longer than this (milliseconds) to wipe settings rather than just open
// the portal. Long enough that nobody does it by accident, short enough to be
// bearable while crouched behind a machine.
#define FACTORY_RESET_HOLD_MS 8000

// STEMMA QT POWER RAIL (GPIO20 on this Feather).
//
// 1 = enable it at boot. Required if the accelerometer is fed from the switched
//     STEMMA rail, which is the stock wiring. Also powers the NeoPixel.
//
// 0 = leave it off. Only valid on a unit whose red QT conductor has been moved
//     to always-on 3.3 V (PARTS.md board mod 2), because the sensor must stay
//     powered for motion wake.
//
// If the board wiring is uncertain, 1 is the safe setting.
#define QT_RAIL_ENABLE 0

// Diagnostic I2C bus scan before LIS3DH initialization. Set to 0 to bypass it
// when isolating a bus-startup issue.
//
#define I2C_SCAN_AT_BOOT 1

// ---------------------------------------------------------------------------
// 5b. Power mode
// ---------------------------------------------------------------------------

// 0 = mains: sample continuously at 50 Hz, keep WiFi associated.
//     Lowest latency, simplest, needs a USB outlet.
// 1 = battery: deep sleep between short sampling bursts, bring WiFi up only
//     when there is something to report.
//
// Battery mode reaches the SAME cycle-detection result as mains mode -- this is
// verified in test/sim_detector.cpp, not assumed -- with up to 30 seconds more
// latency on the "done" alert.
#define POWER_MODE 0

// Charge-temperature WARNING.
//
// WHAT THIS IS, PRECISELY. A warning, never a guard. The charger-disable on this
// Feather is a solder jumper with no GPIO, so firmware can see the problem and
// cannot stop it. And the reading is RELATIVE: no factory trim, so it measures
// change against the coldest ambient this unit has seen, not degrees. Nothing
// here reports a temperature, because it does not know one.
//
// Charging is inferred from the fuel gauge's charge rate. This avoids treating
// a full, unplugged battery's resting voltage as proof of USB power. The Feather
// has no wired VBUS-sense input, so a full battery on USB at cold boot is
// ambiguous until charge current is observed.
//
// Not a substitute for the operating rule -- do not charge a unit on a hot
// appliance -- nor for the thermometer reading ENCLOSURE.md section 3 still
// asks for at the mounting spot.
#define THERMAL_ALARM_ENABLED 1

// DUTY_PROFILE picks the sampling cadence for how hard the machine works.
//   0 = HOME       a few loads a week. Machine is idle almost always, so idle
//                  current dominates and we can afford tight running intervals.
//   1 = COMMERCIAL laundromat or apartment block, 10-40 loads a day. Now the
//                  RUNNING state dominates, and the home settings would drain a
//                  2000 mAh pack in about a month. Halving the running poll and
//                  shortening the sample burst costs no accuracy -- 30 s
//                  intervals measure zero extra latency in
//                  test/sim_detector.cpp -- and roughly triples runtime.
//
// DUTY_PROFILE IS ONLY THE FACTORY DEFAULT. The profile is also a RUNTIME
// setting (settings.dutyProfile), switchable from the portal, the LAN settings
// form and /api/save?duty=. power.h and main.cpp read the effective*()
// accessors in settings.h, which select from the cadence values below, so a unit
// compiled for home genuinely becomes commercial when switched -- no reflash.
#define DUTY_PROFILE 0

// Factory cadence values for each runtime duty profile.
// Idle interval dominates battery life when MOTION_WAKE_PIN is off, because
// nearly all of the sensor's life is idle. 120 s costs about 0.3 mA average.
// Cycle-start detection is delayed by up to one idle interval, which nobody
// notices because there is no notification at cycle start anyway.
//
// Burst values are milliseconds sampled at 50 Hz on each wake. 750 ms gives
// about 37 samples, enough for a usable RMS.
#define DUTY_IDLE_SEC_HOME 120
#define DUTY_RUNNING_SEC_HOME 15
#define DUTY_BURST_MS_HOME 750

#define DUTY_IDLE_SEC_COMMERCIAL 60
#define DUTY_RUNNING_SEC_COMMERCIAL 30
#define DUTY_BURST_MS_COMMERCIAL 400

// Wake instantly on movement instead of waiting for the timer.
//
// THIS IS THE SINGLE BIGGEST BATTERY DECISION. Timer-only polling averages
// ~0.3 mA and gives roughly 5 months on a 2000 mAh pack. Motion wake drops idle
// current to ~20 uA and gives closer to two years.
//
// The cost is one soldered wire from the LIS3DH INT pin to this GPIO, which
// breaks the otherwise solder-free STEMMA QT build.
//
// LEAVING THIS ENABLED WITHOUT THE WIRE IS SAFE. The firmware detects at boot
// whether the wire is present (see detectMotionWire in power.h), reports which
// mode it is in, and only arms GPIO wake when the wire is actually there. The pin
// is also pulled down, so an unconnected pin reads LOW rather than floating high.
//
// Set to -1 only if you want the pin free for something else.
//
// On the Adafruit ESP32-C6 Feather, A0 is GPIO1 (not GPIO0). Confirm pin
// mappings against the board variant:
//   framework-arduinoespressif32/variants/adafruit_feather_esp32c6/pins_arduino.h
//     static const uint8_t A0 = 1;
//     static const uint8_t A6 = 0;
// GPIO1 is RTC-capable, so it can wake the C6 from deep sleep.
#define MOTION_WAKE_PIN 1

// Report battery percentage. Requires a MAX17048 fuel gauge, which is built
// into the Adafruit ESP32-C6 Feather at I2C address 0x36.
#define BATTERY_MONITOR 1

// Notice when USB is plugged in and poll faster, since power is free.
//
// The Feather has no VBUS sense pin wired to an ADC, so this infers external
// power from the fuel gauge's charge rate: a cell that is gaining charge must
// be plugged in. That inference has a blind spot -- a FULL battery on USB
// charges at roughly zero, which is indistinguishable from sitting idle -- so
// the last confident reading is retained through ambiguous ones.
//
// The consequence of getting it wrong is only a slightly wrong poll interval,
// never a missed load, so this is a safe optimisation rather than something the
// detection depends on.
#define USB_AUTODETECT 1
#define SLEEP_INTERVAL_USB_SEC 5

// Publish a battery/heartbeat message this often, so a flat or disconnected
// sensor is visible instead of silently absent.
#define HEARTBEAT_HOURS 12

// TEMPORARY. Drives MOTION_WAKE_PIN **LOW** at boot and halts, so a multimeter
// can identify which physical header pin that GPIO actually is. Set back to 0
// for normal operation -- with this on, the device never sleeps and never
// detects.
#define PIN_IDENTIFY_MODE 0

// Print register read-back and INT1_SRC sampling during motion-wire detection.
// Answers "did the sensor fire?" separately from "did the pin follow?", which
// is the distinction every failed diagnosis of this has blurred. Debug only --
// it adds an I2C read per poll.
#define MOTION_WAKE_DEBUG 0

// TEMPORARY. Asserts the accelerometer interrupt and halts, so both ends of the
// INT wire can be measured with a meter. 250 ms of detection is far too brief
// to probe; this holds it indefinitely. Set back to 0 for normal operation.
#define MOTION_WAKE_HOLD 0

// TEMPORARY. Applies the REAL motion-wake configuration, then polls INT1_SRC and
// the wake pin four times a second forever, so you can pick the unit up and shake
// it and watch whether the interrupt actually fires.
//
// This answers a question MOTION_WAKE_HOLD cannot. HOLD proves the WIRE works by
// forcing the interrupt with gravity; it says nothing about whether the motion
// configuration detects motion. Between them: HOLD tests the wire, WATCH tests
// the trigger. Set back to 0 for normal operation.
#define MOTION_WAKE_WATCH 0

// Idle sleep interval when the LIS3DH INT wire IS fitted, in seconds.
//
// This is where the battery-saving interval comes from.
//
// With the wire, the accelerometer is the thing watching for a cycle start, so
// the timer no longer has to. It only needs to fire often enough that a unit
// which has died is noticed, and HEARTBEAT_HOURS already governs that
// separately. 15 minutes keeps a slow drip of liveness without touching the
// idle average meaningfully -- 4 wakes/hour against 30.
//
// Do NOT set this so long that a missed interrupt means a missed load. It is a
// backstop for the motion wake, not a replacement for it.
#define IDLE_INTERVAL_MOTION_WAKE_SEC 900

// ---------------------------------------------------------------------------
// 6. Calibration
// ---------------------------------------------------------------------------

// Set to 1 to stream one CSV line per second over serial at 115200 baud:
//   millis,rms,threshold,noise_floor,state
// Run a full load with this on, capture the output, and use it to pick your
// thresholds. See "Calibration" in README.md. Set back to 0 for normal use.
#define CALIBRATION_MODE 0

// Leave these at 0 to use the MACHINE_TYPE preset. Set non-zero to override
// after calibration.
#define OVERRIDE_RUN_THRESHOLD 0.0f    // m/s^2 RMS
#define OVERRIDE_QUIET_SECONDS 0       // seconds of stillness before "done"

// ---------------------------------------------------------------------------
// 7. Behaviour
// ---------------------------------------------------------------------------

// How often to publish the live vibration reading, in seconds. 1 gives a nice
// chart for benchmarking; raise to 10 or 30 to cut MQTT traffic once tuned.
#define PUBLISH_INTERVAL_SEC 1

// Repeat the "done" notification every N minutes until the machine is opened
// (detected as a fresh vibration burst) or a cycle starts again. 0 disables.
// This is the feature people actually want and no off-the-shelf sensor has.
#define NAG_INTERVAL_MIN 15
#define NAG_MAX_REPEATS 4

// ---------------------------------------------------------------------------
// 8. Condition monitoring (is the machine starting to fail?)
// ---------------------------------------------------------------------------

// Trend features cycle-over-cycle to spot developing faults: a clogging dryer
// vent, worn drum rollers, failing bearings, a machine going out of level.
//
// This is completely independent of the "done" alerting. If you disable it, or
// if the cloud you eventually build for it disappears, cycle detection carries
// on working exactly as before. That separation is deliberate -- see HEALTH.md.
#define HEALTH_ENABLED 1

// Loads used to learn what "normal" looks like before any health alert can be
// raised. The reference is then LOCKED (see health.h for why an adaptive
// baseline cannot detect gradual degradation). At ~3 loads/week, 20 cycles is
// about seven weeks of learning. Do not lower this to get results faster; you
// will get confident wrong answers instead.
#define HEALTH_WARMUP_CYCLES 20

// Capture a high-rate vibration burst during the most energetic part of each
// cycle, for spectral analysis. 1024 samples at 1344 Hz = 0.76 seconds.
// Set to 0 to trend only cycle duration and overall vibration level, which
// still catches vent restriction -- the highest-value fault -- with no FFT.
#define BURST_SAMPLES 1024

// Push health WARNINGS to your phone. Advisories always stay quiet and are
// published to MQTT only, because an advisory that pushes is just a false alarm
// with extra steps.
#define HEALTH_PUSH_WARNINGS 1

// Remember learned baselines in flash so a power cut doesn't erase weeks of
// learning. Publish anything to laundry/<id>/health_ack to reset a baseline
// after you've actually fixed something.
#define HEALTH_PERSIST 1

// ---------------------------------------------------------------------------
// 8b. Device attestation (anti-clone)
// ---------------------------------------------------------------------------

// Refuse firmware UPDATES on hardware that was not provisioned by you.
//
// Read src/security/provision.h before relying on this. Summary: the check is
// HMAC(FACTORY_SECRET, MAC), and FACTORY_SECRET has to be inside the firmware to
// be checked -- so one flash dump from one genuine unit defeats it. It is a
// speed bump that makes casual cloning unrewarding, not a wall.
//
// It fails SOFT on purpose: an unattested unit still detects laundry, but is
// refused updates and flags itself over MQTT. A hard refuse-to-boot would mean
// any bug in this check bricks a paying customer's hardware.
//
// The real anti-clone primitive is a read-protected eFuse HMAC key; see the
// bottom of provision.h.
#define ATTESTATION_ENABLED 0

// Change this before you ship anything, and never commit the real value.
// tools/check_no_secrets.sh fails if it is left at the placeholder in a build
// you are about to publish.
#define FACTORY_SECRET "CHANGE-ME-factory-secret"

// Device IDs to deny updates to, as printed at boot. The list is compiled into
// the firmware and therefore covered by its signature, so revocation needs no
// server and cannot be tampered with or expire. Add an entry and ship a release.
//
//   #define REVOKED_DEVICE_IDS { "2b7f90", "a11ce3" }
//
// Must contain at least one element to be valid C++; an empty string matches
// nothing.
#define REVOKED_DEVICE_IDS { "" }

// Refuse to keep running a firmware version older than the highest this device
// has ever run, and roll back to the previous slot instead. Closes the downgrade
// path that opened up when the portal started accepting customer uploads.
#define ANTI_DOWNGRADE 1

// ---------------------------------------------------------------------------
// 8c. Data logging
// ---------------------------------------------------------------------------

// Keep a per-cycle record on the device so the data can be retrieved later.
//
// Without this the project generates metrics and discards them: MQTT publishes
// into the CUSTOMER's broker, and the calibration CSV needs a serial cable. Phase
// 1 and 2 of ROADMAP.md exist to gather data from other people's machines, and
// they need a way to get it back.
//
// Uses the 320 KB data partition as a 5120-record ring buffer -- 32 years at home
// rates, 8 months at 20 loads a day. Retrieval: laundry-<id>.csv from the setup
// portal, per-cycle MQTT publish, or tools/fleet_collect.py for a whole site.
#define DATALOG_ENABLED 1

// ---------------------------------------------------------------------------
// 9. Firmware updates
// ---------------------------------------------------------------------------

// Wireless updates over MQTT. Requires partitions_ota.csv (two app slots) --
// and note that the partition TABLE itself cannot be changed wirelessly, so a
// unit shipped without it can never be updated except over USB. Ship it from
// unit one.
//
// How a 60-machine site is updated: publish one JSON command to laundry/all/ota
// and every unit installs it on its next wake. See OTA.md and tools/fleet_ota.py.
#define OTA_ENABLED 1

// ---------------------------------------------------------------------------
// 9b. On-network maintenance server (HTTPS)
// ---------------------------------------------------------------------------
// Serves the cycle log and firmware upload on the CUSTOMER'S network, not just
// on the setup access point. Two reasons it exists:
//
//   1. tools/fleet_collect.py --http addresses LAN IPs. Before this, nothing was
//      listening on them and DATA.md route 3 did not actually work.
//   2. An iPhone's captive-portal browser cannot reliably upload files or
//      download anything, so the AP-only design broke on half of all phones.
//
// TLS uses a self-signed certificate generated once by the device -- see
// webcert.h for why it is never auto-renewed. Every endpoint requires HTTP
// Digest authentication (digest.h), so the password never crosses the wire even
// during the first connection, before the customer has pinned the fingerprint.
//
// Username for that login. The password is the per-device AP password, which is
// already random, already on the label, and already survives factory reset.
#define NETSERVER_ENABLED 1
#define NETSERVER_USER "admin"

// Length of the per-device password, which protects BOTH the WPA2 setup access
// point and the digest login on the LAN. Generated on first boot from a 31-symbol
// alphabet with ambiguous glyphs removed, so a customer can read it off a label.
//
// DO NOT SHORTEN THIS. Online guessing was never the threat -- a TLS handshake on
// a C6 caps an attacker near two attempts a second, so even 10 characters was
// millions of years. The threat is OFFLINE: HTTP Digest's documented weakness is
// that a captured challenge/response pair can be attacked away from the device,
// and MD5 runs at roughly 100 billion hashes a second on one modern GPU.
//
//    10 chars  ->  49.5 bits  ->  about ONE HOUR
//    16 chars  ->  79.3 bits  ->  infeasible
//
// test/test_auththrottle.cpp asserts a floor of 72 bits, so shortening this fails
// the build rather than quietly halving the security margin.
#define AP_PASSWORD_LEN 16
