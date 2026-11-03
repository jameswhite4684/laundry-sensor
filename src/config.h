// config.h - Everything you need to edit lives in this file.
//
// Copy nothing, change nothing else. Set your WiFi and MQTT details, pick
// MACHINE_TYPE, flash, then run the calibration pass described in README.md.

#pragma once

// Firmware version. Bumped on every release; the OTA layer records the last
// applied version in NVS so a retained update command cannot reflash forever,
// and the setup page shows it so a customer can tell you what they are running.
#define FIRMWARE_VERSION "1.15.1"

// ---------------------------------------------------------------------------
// 1. Identity
// ---------------------------------------------------------------------------

// Which appliance is this board stuck to? Selects the tuning preset.
//   1 = washer  (longer quiet window, higher threshold)
//   2 = dryer   (shorter quiet window, lower threshold)
#define MACHINE_TYPE 2

// Short lowercase id, no spaces. Used in MQTT topics and Home Assistant
// entity ids. Give each board a different one.
#define NODE_ID "dryer"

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

#define MQTT_ENABLED 1
#define MQTT_HOST "192.168.1.10"   // your Home Assistant / Mosquitto IP
#define MQTT_PORT 1883
#define MQTT_USER "mqtt-user"
#define MQTT_PASSWORD "mqtt-password"

// Publish Home Assistant MQTT Discovery config so entities appear
// automatically. Requires the MQTT integration in HA.
#define HA_DISCOVERY 1

// ---------------------------------------------------------------------------
// 4. Direct push notification (works with or without MQTT)
// ---------------------------------------------------------------------------

// ntfy.sh: free, no account. Install the ntfy app, subscribe to a topic, put
// the same topic name here. Pick something unguessable -- anyone who knows the
// topic name can read and post to it.
#define NTFY_ENABLED 1
#define NTFY_SERVER "https://ntfy.sh"
#define NTFY_TOPIC "change-me-to-something-random-8sk3nf"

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

// LIS3DH I2C address.
// Adafruit's breakout (2809) leaves SDO open, giving 0x18. There is a solder
// jumper on the underside to pull SDO high for 0x19. SparkFun and many generic
// modules ship as 0x19. If you get "no LIS3DH found", try the other one.
#define LIS3DH_ADDR 0x18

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
//     STEMMA rail, which is the stock wiring. Also powers the NeoPixel, which
//     draws roughly 1 mA continuously just by being energised -- measured as
//     part of DW-01's ~4 mA idle on 2 Nov 2026, against an expected 0.46 mA.
//
// 0 = leave it off. Only valid on a unit whose red QT conductor has been moved
//     to always-on 3.3 V (PARTS.md board mod 2), because the sensor must stay
//     powered for motion wake.
//
// THIS IS ALSO THE TEST FOR WHETHER THAT MOD IS REALLY FITTED. Set it to 0 and
// watch the boot scan:
//
//     0x18 still present  ->  the mod works, the rail is not needed, and ~1 mA
//                             of NeoPixel comes off the budget
//     0x18 gone           ->  the sensor is on the switched rail after all, and
//                             UNITS.md is wrong about DW-01 carrying all three
//                             mods
//
// Defaults to 1 because that is the configuration that cannot fail.
// I2C BUS SCAN AT BOOT. 1 = scan, 0 = skip.
//
// A BISECT SWITCH, not a feature. DW-02 worked on 1.12, lost its sensor on 1.13,
// and recovered on 1.14. The scan is the only thing 1.13 added that touches
// hardware: it runs 112 beginTransmission/endTransmission pairs before
// lis.begin(), on a driver that reports ESP_ERR_INVALID_STATE when it is
// unhappy. Wedging the bus there would present exactly as a missing sensor.
//
// Set to 0 and reflash the SAME build to test that directly. One variable
// changed, everything else identical -- which is cleaner than reverting to an
// old version, and there is no version control on this project to revert to.
#define I2C_SCAN_AT_BOOT 1

#define QT_RAIL_ENABLE 0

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
#define POWER_MODE 1

// Charge-temperature WARNING. ON since 28 Sep 2026, after the channel was
// finally measured against a working register.
//
// It had been off on what looked like evidence: a blow-dryer test that moved the
// reading by one count. That test was run while the BDU bit was freezing the
// LIS3DH's output registers, so it measured a locked value. Re-run on 1.6.2:
//
//     room  hi=31   |   blow dryer  hi=1   |   cooled again  hi=31
//
// Thirty counts and fully reversible, at roughly 1 count per degree. The channel
// works, and it reads INVERTED -- hotter is a lower number, which thermal.h now
// flips at the source.
//
// WHAT THIS IS, PRECISELY. A warning, never a guard. The charger-disable on this
// Feather is a solder jumper with no GPIO, so firmware can see the problem and
// cannot stop it. And the reading is RELATIVE: no factory trim, so it measures
// change against the coldest ambient this unit has seen, not degrees. Nothing
// here reports a temperature, because it does not know one.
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
// accessors in settings.h, not the macros below, so a unit compiled for home
// genuinely becomes a commercial unit when switched -- no reflash.
#define DUTY_PROFILE 0

// BOTH PROFILES' NUMBERS, NAMED ONCE.
//
// These used to exist twice: an #if DUTY_PROFILE block here, and the same six
// literals hardcoded again in effectiveIdleInterval() / effectiveRunningInterval()
// / effectiveBurstMs() in settings.h. Nothing connected them. Editing a cadence
// here would have changed the compile-time constants while every running unit
// carried on using the copies in settings.h -- a tuning change that appears to
// apply and does not.
//
// Idle interval dominates battery life when MOTION_WAKE_PIN is off, because
// nearly all of the sensor's life is idle. 120 s costs about 0.3 mA average.
// Cycle-start detection is delayed by up to one idle interval, which nobody
// notices because there is no notification at cycle start anyway.
//
// SAMPLE_BURST_MS is milliseconds spent sampling at 50 Hz on each wake. 750 ms
// gives ~37 samples, enough for a usable RMS. It is multiplied by every single
// wake for the life of the battery, so it is the cheapest knob to turn.
#define DUTY_IDLE_SEC_HOME 120
#define DUTY_RUNNING_SEC_HOME 15
#define DUTY_BURST_MS_HOME 750

#define DUTY_IDLE_SEC_COMMERCIAL 60
#define DUTY_RUNNING_SEC_COMMERCIAL 30
#define DUTY_BURST_MS_COMMERCIAL 400

#if DUTY_PROFILE == 1
#define SLEEP_INTERVAL_IDLE_SEC DUTY_IDLE_SEC_COMMERCIAL
#define SLEEP_INTERVAL_RUNNING_SEC DUTY_RUNNING_SEC_COMMERCIAL
#define SAMPLE_BURST_MS DUTY_BURST_MS_COMMERCIAL
#else
#define SLEEP_INTERVAL_IDLE_SEC DUTY_IDLE_SEC_HOME
#define SLEEP_INTERVAL_RUNNING_SEC DUTY_RUNNING_SEC_HOME
#define SAMPLE_BURST_MS DUTY_BURST_MS_HOME
#endif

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
// is also pulled down, so an unconnected pin reads LOW rather than floating high
// and waking the chip continuously -- which it used to do, silently costing
// almost all of the battery life.
//
// Set to -1 only if you want the pin free for something else.
//
// On the Adafruit ESP32-C6 Feather the pin silkscreened A0 is **GPIO1**, not
// GPIO0. This said "A0 (GPIO0)" and was wrong, and PARTS.md and README.md both
// inherited the claim -- three documents repeating one mistake, which reads like
// corroboration and is not.
//
// The consequence was not subtle. The docs tell you to solder the LIS3DH INT
// wire to A0; the firmware then watched GPIO0 and correctly reported "no INT
// wire", so a correctly built unit looked like a failed one and lost 6.7x its
// battery life. GPIO0 is broken out separately on the other header, labelled
// IO0, and is A6/SS in the variant.
//
// Authority is the board variant, not the silkscreen or the datasheet:
//   framework-arduinoespressif32/variants/adafruit_feather_esp32c6/pins_arduino.h
//     static const uint8_t A0 = 1;
//     static const uint8_t A6 = 0;
//
// GPIO1 is inside the C6's LP GPIO range (0-7), so it is RTC-capable and wakes
// from deep sleep exactly as GPIO0 would. Nothing is lost by following the
// documented pin instead of moving every customer's wire.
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
//
// This comment said "high" until 18 Sep 2026, which was wrong and actively
// misleading: unconfigured ESP32 pins float high, so probing for 3.3 V finds
// several candidates and identifies none of them. Nothing floats to 0 V, so the
// single pin reading zero is the one being driven. See the block in main.cpp.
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
// THIS IS WHERE THE BATTERY SAVING ACTUALLY COMES FROM, AND IT USED TO BE
// MISSING. The wire was detected, GPIO wake was armed, and the timer was still
// set to the same 120 s as a solder-free build -- so a wired unit woke every two
// minutes AND on motion. Strictly more wakes than without the wire. PARTS.md
// meanwhile advertised 295 uA -> 20 uA and 5 months -> 2.8 years, and 20 uA is
// close to the C6's bare deep-sleep floor: a figure you can only reach by not
// waking every two minutes. The saving was documented but never implemented.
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
// Read src/provision.h before relying on this. Summary: the check is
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
