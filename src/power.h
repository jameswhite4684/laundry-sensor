// power.h - Battery operation: deep sleep, duty-cycled sampling, RTC state.
//
// THE SHAPE OF THE PROBLEM
// ------------------------
// On mains power the sensor samples continuously at 50 Hz and never sleeps.
// That draws roughly 60-80 mA with WiFi associated, which flattens a 2000 mAh
// pack in about a day. Useless.
//
// The fix is not to sample less accurately, it is to sample less OFTEN. A
// washer takes 40 minutes; we do not need to observe it every 20 milliseconds
// to know it is running. So:
//
//   IDLE     wake every 120 s, sample 750 ms, sleep.  ~295 uA average
//   RUNNING  wake every  15 s, sample 750 ms, sleep.
//   REPORT   bring up WiFi only when there is something to say, then drop it.
//
// Intervals come from the customer's duty profile (see settings.h): a laundromat
// machine running 20 loads a day gets the wider 30 s running interval, because
// there the RUNNING state dominates the energy budget rather than idle.
//
// test/sim_detector.cpp proves this produces IDENTICAL cycle counts to
// continuous sampling, at the cost of up to 30 s extra latency at the longest
// interval. That test is the entire justification for this file.
//
// MOTION-INTERRUPT WAKE IS THE BIG LEVER
// --------------------------------------
// Timer polling still costs ~295 uA average, because the sensor is idle almost
// all of its life and every idle wake pays a fixed boot cost. Letting the LIS3DH
// interrupt wake the chip instead drops idle to ~20 uA -- about 5 months on a
// 2000 mAh pack versus nearly 3 years.
//
// It costs one soldered wire from the sensor's INT pin to MOTION_WAKE_PIN, which
// is the only reason it is optional at all. It is ON by default; set
// MOTION_WAKE_PIN to -1 for a completely solder-free build.
//
// EVERYTHING HAPPENS IN setup()
// -----------------------------
// Deep sleep restarts the chip, so there is no persistent loop(). Each wake
// runs setup() top to bottom and ends in esp_deep_sleep_start(). All state that
// must survive lives in RTC_DATA_ATTR memory (this file) or NVS (health.h).

#pragma once

#include <Arduino.h>
#include <Wire.h>
#include <driver/rtc_io.h>
#include <esp_idf_version.h>
#include <esp_sleep.h>
#include <sys/time.h>
#include <string.h>

// readReg() and configureForSampling() moved here 1 Nov 2026 so the
// POWER_MODE 0 build can reach them -- power.h is mode-1 only.
#include "i2cbus.h"
#include "battery.h"
#include "config.h"
#include "detector.h"
#include "settings.h"
#include "sleepclock.h"
#include "wakearm.h"

namespace laundry {

// ---------------------------------------------------------------------------
// State carried across deep sleep in RTC memory.
//
// RTC memory survives deep sleep but NOT a power cycle or a reflash. The magic
// number detects both, so a fresh battery gives a clean start rather than
// resuming from whatever bit pattern happened to be in RAM.
// ---------------------------------------------------------------------------
// BUMPED 27 Sep 2026 (was ...52) when RtcState gained the RF and temperature
// fields. RTC memory survives esp_restart(), so an OTA into a build with a
// different layout would otherwise reinterpret the old blob as the new struct
// -- reading a virtual clock or a wake count out of whatever now sits at that
// offset. Changing the magic forces one clean cold-start instead, which costs a
// single wake and is the whole reason this word exists.
//
// ANY future change to RtcState's layout must bump this too.
// BUMPED AGAIN 27 Sep 2026 (was ...53), and this time not for a layout change.
//
// The persisted detector state is DATA that the old sampling behaviour
// corrupted: every wake fed dead pre-conversion samples into the high-pass
// filter, so noiseFloor settled at about 8 m/s^2 and the adaptive threshold at
// four times that. Those numbers are in rtc.detector, they survive a software
// reset, and a unit flashed with the fix would carry on unable to clear its own
// threshold -- the fix would look like it had failed.
//
// Changing the magic discards them and forces one clean re-learn. Worth
// remembering as a category: a version bump invalidates code, and sometimes the
// data the old code wrote has to go with it.
// ...54 -> ...55 on 27 Sep 2026, same reason as the bump before it: the
// persisted noiseFloor was learned from bad samples (2.42 that time, 8.02 the
// time before) and would otherwise outlive the fix for them.
// ...57 -> ...58 on 3 Oct 2026: RtcState gained the wake counters, so the layout
// changed and a stale blob would be misread.
// ...58 -> ...59 on 12 Oct 2026: RtcState gained the hourly summary fields.
static const uint32_t RTC_MAGIC = 0x4C4E4459;  // "LNDY"

struct RtcState {
  uint32_t magic;

  // Our own monotonic clock. millis() restarts at zero on every wake, so it is
  // useless for measuring a 40-minute cycle. Advanced once per wake by the
  // measured wake-to-wake interval. See sleepclock.h for the two ways this was
  // wrong before, and why it counts awake time as well as sleep.
  uint32_t virtualMs;

  // Wall clock, in microseconds, at the last accounting point. The RTC timer
  // runs with the CPU off and the system clock is restored from it on wake, so
  // the difference across a sleep is real elapsed time.
  uint64_t lastWakeUs;

  // Sub-second remainder carried between wakes so rapid wakes neither truncate
  // their time away nor get rounded up to a full second each.
  uint32_t windowCarryMs;

  Detector::Persisted detector;

  uint32_t wakeCount;
  uint32_t cyclesCompleted;

  // How much real time the incoming sample window represents, in whole seconds.
  // The detector spends it as credit toward confirming a start.
  //
  // These were one field until the clock rework, which was a quiet source of
  // confusion: the same variable meant "what we asked for" before sleeping and
  // "what we got" afterwards. Splitting them makes the fallback in
  // accountForWake() -- use the intention when the clock is unusable -- explicit
  // rather than an accident of write ordering.
  uint32_t windowSec;

  // The sleep interval the caller armed, recorded before sleeping. Fallback and
  // sanity bound for the measurement on the other side.
  uint32_t intendedSleepSec;

  // Per-cycle accumulators for condition monitoring.
  float cycleRmsSum;
  uint32_t cycleRmsCount;
  float cycleSpinPeak;
  float bestBurstRms;
  uint8_t burstsThisCycle;
  bool haveBurstFeatures;
  float burstCrest, burstKurtosis, burstHighBand, burstCentroid;

  // "Laundry is still sitting in there" reminders.
  bool awaitingPickup;
  uint32_t lastNagMs;
  uint8_t nagCount;

  // Throttles the battery/heartbeat publish.
  uint32_t lastHeartbeatMs;

  // Low-battery warning latches. These MUST live here rather than in ordinary
  // memory: a battery unit reboots on every wake, so a non-persisted latch would
  // reset constantly and every single wake would look like the first crossing of
  // the threshold -- turning one warning into a notification every few minutes,
  // powered by the battery it is warning about.
  BatteryAlertState battAlert;

  // Last confident reading of whether USB is connected. Retained across
  // ambiguous samples, which is why it lives here rather than being recomputed.
  bool onExternalPower;

  // Whether the LIS3DH INT wire was actually detected. Checked once at cold boot
  // and remembered, because the test costs an I2C round trip and the answer
  // cannot change without someone opening the enclosure.
  bool motionWireChecked;
  bool motionWirePresent;

  // Signal at the LAST SUCCESSFUL ASSOCIATION, stashed here because the cycle
  // record is written while the radio is usually still off. See CycleRecord in
  // datalog.h for why BSSID is kept and not just RSSI.
  bool haveRf;
  int8_t lastRssi;
  uint8_t lastChan;
  uint8_t lastBssid[6];

  // Coldest LIS3DH temperature count this unit has ever observed, and the
  // reference every reported delta is measured against.
  //
  // A SELF-CALIBRATING FLOOR, because the sensor has no factory trim and no
  // absolute meaning. The coldest reading is the best available stand-in for
  // "ambient, appliance off" -- the panel only ever heats, never refrigerates.
  // It ratchets down and never up, so a hot first boot cannot poison it
  // permanently; the first genuinely cold night corrects it.
  //
  // In RTC memory rather than NVS on purpose: it is cheap to rebuild, and
  // writing it to flash on every wake would be a flash-wear problem in exchange
  // for nothing. Losing it on a power cycle costs one cold reading.
  bool haveTempRef;
  int16_t tempRefCounts;

  // Wake accounting. DW-01 reached wake #12021 in five days -- one every 38
  // seconds against an expected 900 -- and drained 20% of the pack doing it.
  // The two candidate causes need opposite fixes:
  //
  //   motion-heavy  the 0.16 g interrupt is firing on ambient vibration, and
  //                 INT1_THS needs raising
  //   timer-heavy   awaitingPickup is holding the interval at the 15 s running
  //                 rate, which is what a reminder that never clears does
  //
  // One counter each settles it without another five-day wait.
  uint32_t wakesMotion;
  uint32_t wakesTimer;

  // Hourly accumulators, so a QUIET day leaves a record.
  //
  // Between cycles the device writes nothing durable: cycle records only exist
  // for cycles, and the 3 KB diag ring wraps in about three minutes at 4000
  // wakes a day. A 24-hour idle test would therefore end with two cumulative
  // counters and no idea whether the motion wakes arrived steadily or in bursts
  // -- and "constant low-level vibration" and "the garage door twice a day"
  // want opposite fixes.
  //
  // One line an hour is 24 lines a day, which the ring holds comfortably once
  // the per-wake lines stop flooding it.
  uint32_t lastSummaryMs;
  uint32_t sumMotion;
  uint32_t sumTimer;
  float sumPeakRms;

  // Latched so the warning fires once per hot excursion, not once per wake.
  // Same reasoning as battAlert above: a unit that notifies every few minutes
  // is powered by the battery it is complaining about.
  bool thermalAlarmed;
};

extern RtcState rtc;


// ---------------------------------------------------------------------------
// LIS3DH motion-detect interrupt (optional, see header comment)
// ---------------------------------------------------------------------------
#if MOTION_WAKE_PIN >= 0
// Register values chosen for wake-on-movement at +/-4g:
//   CTRL_REG2 0x09  high-pass filter feeding the interrupt, so gravity does not
//                   permanently hold it active
//   CTRL_REG3 0x40  route interrupt activity 1 to the INT1 pin
//   CTRL_REG5 0x08  latch INT1 until INT1_SRC is read
//   INT1_THS        threshold in 32 mg steps at +/-4g
//   INT1_CFG  0x2A  fire on high events on any of X, Y, Z

inline void configureMotionInterrupt(uint8_t addr, uint8_t thresholdCounts) {
  auto w = [&](uint8_t reg, uint8_t val) {
    Wire.beginTransmission(addr);
    Wire.write(reg);
    Wire.write(val);
    Wire.endTransmission();
  };
  // REGISTER ADDRESSES: CTRL_REG2 is 0x21 and CTRL_REG3 is 0x22.
  //
  // These two were swapped here for the entire life of this file, and the cost
  // was days. CTRL_REG3 holds I1_IA1 -- the bit that connects the interrupt to
  // the physical INT1 pin. Writing 0x40 to 0x21 set a high-pass filter mode
  // instead, and writing 0x09 to 0x22 left the pin routing disabled.
  //
  // The failure was invisible from software: the interrupt generator worked
  // perfectly, INT1_SRC reported IA=1 over I2C exactly as expected, and every
  // register read back "correct" because the read-back checked the same wrong
  // addresses. Only a meter on the INT pad showed it -- 0.015 V while the chip
  // insisted the interrupt was active.
  w(0x20, 0x2F);  // CTRL_REG1: 10 Hz, low-power, XYZ enabled
  w(0x23, 0x10);  // CTRL_REG4: +/-4g
  w(0x21, 0x09);  // CTRL_REG2: high-pass filter feeds the interrupt
  w(0x24, 0x08);  // CTRL_REG5: latch INT1 until INT1_SRC is read
  w(0x32, thresholdCounts);
  w(0x33, 0x00);  // INT1_DURATION
  w(0x30, 0x2A);  // INT1_CFG: high event on any axis
  w(0x22, 0x40);  // CTRL_REG3: I1_IA1 -- route the interrupt to the INT1 PIN

  // RESET THE HIGH-PASS FILTER by reading REFERENCE (0x26).
  //
  // The HPF is what stops gravity holding the interrupt permanently active --
  // 1000 mg against a 160 mg threshold would otherwise assert INT1 forever. But
  // the filter keeps an internal reference that is NOT cleared when you
  // reconfigure it, and until REFERENCE is read that stale offset passes
  // straight through.
  //
  // The symptom is brutal and looks like anything but a filter: INT1 asserts,
  // gets cleared, re-asserts immediately, and with GPIO wake armed on HIGH the
  // chip wakes about once a second forever. Observed as wake #252 five minutes
  // after boot, an indicator LED blinking once a second, and a virtual clock
  // that had advanced 62 hours.
  //
  // This never mattered before because the interrupt was never routed to the
  // pin -- see the CTRL_REG2/CTRL_REG3 note above. Fixing that exposed this.
  (void)readReg(addr, 0x26);  // REFERENCE -- resets the high-pass filter

  // Clear any latched interrupt so we do not wake immediately.
  //
  // Use readReg(), which puts a full STOP between the address write and the
  // read. This used to do endTransmission(false) -- a repeated start -- and the
  // Arduino-ESP32 3.x i2c-ng driver is unreliable with that form. A failed read
  // here leaves INT1_SRC latched, so INT1 stays HIGH, and since GPIO wake is
  // armed on HIGH the chip sleeps, instantly sees a high pin, and wakes again.
  // Forever.
  //
  // That failure was invisible until motion wake actually started working: with
  // GPIO wake never armed, an uncleared latch cost nothing. The symptom is an
  // indicator LED blinking about once a second and a battery that lasts days
  // instead of years.
  (void)readReg(addr, 0x31);  // INT1_SRC -- reading it releases the latch

  // ---------------------------------------------------------------------------
  // VERIFY. Never trust a write on this bus.
  //
  // Every write above returns void and Wire reports nothing useful when the
  // i2c-ng driver is wedged, so a completely unconfigured accelerometer looked
  // exactly like a working one. That is not hypothetical: burst.h used to
  // initialise with endTransmission(false) immediately before this function ran,
  // leaving the driver in ESP_ERR_INVALID_STATE. All eight writes silently did
  // nothing, INT1 was never routed to the pin, and the unit could be shaken for
  // a solid minute without waking -- while the banner cheerfully reported
  // "motion wake active" and promised 2-3 years of battery.
  //
  // burst.h is fixed, but the lesson generalises: this is a shared bus with a
  // driver that fails quietly. Read the routing back and say so if it is wrong.
  //
  // CTRL_REG3 is the one that matters -- it holds I1_IA1, the bit that physically
  // connects the interrupt to the pin. INT1_CFG confirms the event condition.
  const uint8_t reg3 = readReg(addr, 0x22);
  const uint8_t cfg = readReg(addr, 0x30);
  if (reg3 != 0x40 || cfg != 0x2A) {
    Serial.printf(
        "[power] MOTION INTERRUPT NOT CONFIGURED: CTRL_REG3=0x%02X (want 0x40), "
        "INT1_CFG=0x%02X (want 0x2A)\n",
        reg3, cfg);
    Serial.println(
        "[power] I2C writes are not landing -- motion wake is dead this boot");
  }
}
// Configure the interrupt exactly as detectMotionWire does, but LEAVE IT SET.
//
// detectMotionWire holds the interrupt asserted for only 250 ms, which is far
// too brief to get a multimeter onto anything. This holds it indefinitely so
// both ends of the wire can be measured at leisure:
//
//   LIS3DH INT pad to GND   3.3 V means the chip is driving the pad
//   Feather A0 to GND       3.3 V means the wire carries it to the GPIO
//
// Those two readings localise the fault precisely. Pad high and A0 low is a
// wiring break. Pad low is the breakout not connecting that pad to either
// interrupt output, or a dead output stage. Both high while the firmware still
// reads low would mean the GPIO itself.
inline void holdMotionInterrupt(uint8_t addr) {
  auto w = [&](uint8_t reg, uint8_t val) {
    Wire.beginTransmission(addr);
    Wire.write(reg);
    Wire.write(val);
    Wire.endTransmission();
  };
  w(0x20, 0x57);  // 100 Hz, XYZ on
  w(0x23, 0x10);  // +/-4g
  w(0x21, 0x00);  // CTRL_REG2: HPF off, so gravity holds it asserted
  w(0x24, 0x00);  // CTRL_REG5: no latch, follow the live level
  w(0x32, 0x01);  // threshold 1 count = 32 mg
  w(0x33, 0x00);  // fire immediately
  w(0x30, 0x2A);  // high event on any axis
  w(0x22, 0x40);  // CTRL_REG3: route IA1 to INT1 pin
  w(0x25, 0x40);  // route IA1 to INT2 pin as well
}

// Is the INT wire actually there?
//
// This exists because the failure mode without it is silent and expensive. The
// wake pin is configured to wake on HIGH; an unconnected pin floats, drifts high
// on coupled noise, and wakes the chip continuously -- turning a 2.8 year battery
// into a few days while the device carries on working perfectly. Nobody would
// diagnose that from the symptoms.
//
// The test is deterministic rather than hopeful: disable the interrupt's
// high-pass filter so that GRAVITY alone (1000 mg on some axis) exceeds a
// threshold of 1 count (32 mg), which forces INT1 to assert whatever the sensor
// is doing. If the pin then reads HIGH, the wire is connected. Restore afterwards.
inline bool detectMotionWire(uint8_t addr, int pin) {
  if (pin < 0) return false;

  auto w = [&](uint8_t reg, uint8_t val) {
    Wire.beginTransmission(addr);
    Wire.write(reg);
    Wire.write(val);
    Wire.endTransmission();
  };

  // 100 Hz, NOT the 10 Hz normal operation uses.
  //
  // The interrupt generator only re-evaluates when a new sample arrives, so the
  // output data rate sets how long this test must wait. At 10 Hz that is one
  // sample every 100 ms, and this routine used to configure 10 Hz and then look
  // for only 60 ms -- it could return "no wire" before the sensor had produced a
  // single sample to judge. A correctly soldered unit failed detection, fell
  // back to timer polling, and lost 6.7x its battery life with no symptom
  // beyond one line of boot text.
  //
  // Nobody caught it because MOTION_WAKE_PIN pointed at the wrong GPIO, so this
  // path had never once succeeded on this board. Two bugs in series look like
  // one stubborn hardware fault.
  //
  // 100 Hz gives a sample every 10 ms, and the window below is 250 ms. That is
  // 25 samples of margin rather than a fraction of one.
  w(0x20, 0x57);  // CTRL_REG1: 100 Hz, low power, XYZ on
  w(0x23, 0x10);  // +/-4g
  w(0x21, 0x00);  // CTRL_REG2: high-pass filter OFF, so gravity reaches the comparator
  w(0x24, 0x00);  // CTRL_REG5: do not latch, we want the live level
  w(0x32, 0x01);  // INT1_THS: 1 count = 32 mg. Gravity is ~1000 mg.
  w(0x33, 0x00);  // INT1_DURATION: fire immediately
  w(0x30, 0x2A);  // INT1_CFG: high event on any axis
  w(0x22, 0x40);  // CTRL_REG3: route IA1 to the INT1 pin
  // ALSO route the same interrupt to the INT2 pin.
  //
  // The instrumentation showed the sensor asserting IA continuously while the
  // GPIO stayed low, on BOTH units, with wiring verified six ways. That rules
  // out a bad joint and a damaged chip, and leaves one assumption never
  // checked: that the pad silkscreened INT on the Adafruit breakout is the
  // chip's INT1. If it is actually INT2, the chip has been driving a pin that
  // goes nowhere this whole time.
  //
  // CTRL_REG6 bit 6 (I2_INT1) puts interrupt 1 on the INT2 pin. Setting both
  // costs nothing and makes the routine work whichever pad is wired. Bit 1
  // (H_LACTIVE) stays 0, so the output remains active HIGH as the poll expects.
  w(0x25, 0x40);  // CTRL_REG6: route IA1 to the INT2 pin as well
  delay(50);      // let the ODR change settle and a few samples land

#if MOTION_WAKE_DEBUG
  // Instrumentation, not logic. Two separate questions have been conflated
  // every time this failed: did the SENSOR raise its interrupt, and did the PIN
  // follow? INT1_SRC answers the first, digitalRead the second, and knowing
  // which half is broken is the difference between a wiring fault and a
  // register mistake.
  //
  // Register read-back matters too. Every write here is fire-and-forget --
  // Wire.endTransmission()'s return value is discarded -- so a NACKed write
  // would leave the sensor in its previous state and look identical to a
  // correctly configured sensor that simply never fired.
  Serial.println("[wire?] register read-back after configuration:");
  const struct { uint8_t reg; const char* name; uint8_t want; } expect[] = {
      {0x20, "CTRL_REG1", 0x57}, {0x21, "CTRL_REG2", 0x00},
      {0x22, "CTRL_REG3", 0x40}, {0x23, "CTRL_REG4", 0x10},
      {0x24, "CTRL_REG5", 0x00}, {0x25, "CTRL_REG6", 0x40},
      {0x30, "INT1_CFG ", 0x2A}, {0x32, "INT1_THS ", 0x01},
      {0x33, "INT1_DUR ", 0x00},
  };
  for (auto& e : expect) {
    const uint8_t got = readReg(addr, e.reg);
    Serial.printf("[wire?]   %s (0x%02X) = 0x%02X  want 0x%02X  %s\n", e.name,
                  e.reg, got, e.want, got == e.want ? "ok" : "MISMATCH");
  }
  Serial.printf("[wire?] WHO_AM_I (0x0F) = 0x%02X (expect 0x33)\n",
                readReg(addr, 0x0F));
#endif

  bool sawHigh = false;
#if MOTION_WAKE_DEBUG
  uint8_t srcSeen = 0;
#endif
  for (int i = 0; i < 50 && !sawHigh; ++i) {
    if (digitalRead(pin) == HIGH) sawHigh = true;
#if MOTION_WAKE_DEBUG
    // INT1_SRC bit 6 (IA) is set while the interrupt condition holds. Sampling
    // it costs an I2C transaction per loop, which is why it is debug-only.
    const uint8_t src = readReg(addr, 0x31);
    srcSeen |= src;
    if (i % 10 == 0) {
      Serial.printf("[wire?]   t=%3dms  pin=%s  INT1_SRC=0x%02X (IA=%d)\n",
                    i * 5, digitalRead(pin) ? "HIGH" : "low ", src,
                    (src & 0x40) ? 1 : 0);
    }
#endif
    delay(5);
  }
#if MOTION_WAKE_DEBUG
  Serial.printf("[wire?] verdict: pin went high = %s | sensor ever asserted "
                "IA = %s\n",
                sawHigh ? "YES" : "no", (srcSeen & 0x40) ? "YES" : "no");
  if (!sawHigh && (srcSeen & 0x40)) {
    Serial.println("[wire?]   -> sensor fired but pin did not follow: WIRING");
  } else if (!sawHigh && !(srcSeen & 0x40)) {
    Serial.println("[wire?]   -> sensor never fired: SENSOR CONFIG");
  }
#endif

  // Put the interrupt back the way normal operation wants it.
  configureMotionInterrupt(addr, 5);
  return sawHigh;
}
#endif

// ---------------------------------------------------------------------------
inline bool rtcValid() { return rtc.magic == RTC_MAGIC; }

inline void rtcInit() {
  memset(&rtc, 0, sizeof(rtc));
  rtc.magic = RTC_MAGIC;
}

// Microseconds that keep counting across deep sleep. VERIFIED ON HARDWARE.
//
// gettimeofday(), and specifically NOT esp_timer_get_time().
//
// The ESP32-C6 System Time documentation is explicit about why. Two hardware
// timers keep system time, and only one of them survives:
//
//   RTC timer              "allows time keeping in various sleep modes, and can
//                          also persist time keeping across any resets"
//   High-resolution timer  "is not available in sleep modes and will not
//                          persist over a reset"
//
// gettimeofday() is backed by both (CONFIG_LIBC_TIME_SYSCALL defaults to "RTC
// and high-resolution timer"), so it carries across sleep on the RTC half.
// esp_timer_get_time() is the high-resolution timer alone, and it CANNOT work
// here -- it was tried, and read 1 s on every wake no matter how long the unit
// had been running.
//
// Measured side by side on device f64a80 over 26 real seconds:
//
//   gtod  1787162797 -> 1787162822   (+25 s, correct)
//   hires          1 ->          1   (reset every wake)
//
// If this ever needs revisiting, log both again rather than reasoning about it.
// An earlier cold-start fallback was misread here as gettimeofday failing, and
// the "fix" for that misreading was the timer that genuinely cannot work.
inline uint64_t wallClockUs() {
  struct timeval tv;
  gettimeofday(&tv, nullptr);
  return (uint64_t)tv.tv_sec * 1000000ULL + (uint64_t)tv.tv_usec;
}

// Close the books on the interval since the previous wake. Call exactly once per
// wake, before anything reads virtualMs or windowSec.
//
// Reading the clock HERE rather than side of the sleep is the whole point: two
// consecutive readings at the same place in the wake cycle leave no gap for time
// to leak into, so awake time is counted as well as sleep. See sleepclock.h.
inline void accountForWake() {
  const uint64_t now = wallClockUs();
  const WakeAccount a =
      accountWake(rtc.lastWakeUs, now, rtc.windowCarryMs, rtc.intendedSleepSec);
  rtc.lastWakeUs = now;

  rtc.virtualMs += a.elapsedMs;
  rtc.windowCarryMs = a.carryMs;
  rtc.windowSec = a.windowSec;
}

// How long to sleep before the next sample, based on what the machine is doing.
inline uint32_t nextSleepSeconds(State state) {
#if USB_AUTODETECT
  // Plugged in: battery life is irrelevant, so buy back the latency.
  if (rtc.onExternalPower) return SLEEP_INTERVAL_USB_SEC;
#endif
  switch (state) {
    case State::Running:
    case State::Starting:
      return effectiveRunningInterval();
    default:
      // Poll faster while nagging so the reminder timing stays roughly honest.
      if (rtc.awaitingPickup) return effectiveRunningInterval();
#if MOTION_WAKE_PIN >= 0
      // With the INT wire fitted the accelerometer watches for a cycle start,
      // so the timer does not have to. Leaving it at the solder-free interval
      // is what made the advertised battery saving unachievable: the unit woke
      // every 120 s regardless, and motion wake only added wakes on top.
      //
      // Only when the wire was actually DETECTED. A unit without it must keep
      // polling or it would never notice a load at all.
      if (rtc.motionWirePresent) return IDLE_INTERVAL_MOTION_WAKE_SEC;
#endif
      return effectiveIdleInterval();
  }
}

// Enter deep sleep. Does not return.
inline void sleepFor(uint32_t seconds) {
#if MOTION_WAKE_PIN >= 0
  // Decide about GPIO wake BEFORE announcing the sleep, because the decision can
  // shorten it. See wakearm.h for why arming against a high pin is unrecoverable.
  bool armGpio = false;
  if (rtc.motionWirePresent) {
    // Release the latch HERE, not at configure time. configureMotionInterrupt()
    // clears it early in setup(); the second we then spend awake sampling is
    // wide open for motion to re-latch INT1, and until now nothing looked at the
    // pin again before arming wake-on-HIGH against it.
    // Clear the latch, then CHECK, and retry if the pin has not followed.
    //
    // A single read was not enough. INT1 is latched, so releasing it only sticks
    // if the interrupt condition has gone false by the time we look -- and at
    // 10 Hz the generator re-evaluates only every 100 ms, so a condition that
    // was true when we cleared re-latches before the pin can fall. One read then
    // gave up and refused to arm, which cost the whole motion-wake feature.
    //
    // Retrying across at least one full sample period distinguishes a transient
    // from a genuinely stuck interrupt. It also survives a failed I2C read,
    // which readReg() reports as 0xFF and which this used to discard.
    uint8_t src = 0xFF;
    uint8_t tries = 0;
    for (; tries < 6; ++tries) {
      src = readReg(LIS3DH_ADDR, 0x31);  // reading releases the latch
      delay(30);                         // > one sample at 10 Hz across 6 tries
      if (digitalRead(MOTION_WAKE_PIN) == LOW) break;
    }

#if MOTION_WAKE_DEBUG
    Serial.printf(
        "[wake] CTRL_REG1=0x%02X REG2=0x%02X REG3=0x%02X REG5=0x%02X "
        "INT1_CFG=0x%02X THS=0x%02X SRC=0x%02X pin=%s\n",
        readReg(LIS3DH_ADDR, 0x20), readReg(LIS3DH_ADDR, 0x21),
        readReg(LIS3DH_ADDR, 0x22), readReg(LIS3DH_ADDR, 0x24),
        readReg(LIS3DH_ADDR, 0x30), readReg(LIS3DH_ADDR, 0x32),
        readReg(LIS3DH_ADDR, 0x31),
        digitalRead(MOTION_WAKE_PIN) ? "HIGH" : "low");
#endif

    const WakeArming w =
        decideGpioWake(rtc.motionWirePresent,
                       digitalRead(MOTION_WAKE_PIN) == HIGH);
    armGpio = w.armGpio;

    if (w.intStuckHigh) {
      // Cap the sleep at the solder-free idle interval. Without motion wake this
      // cycle the timer is the only thing that will look at the machine again,
      // and the motion-wake interval assumes an interrupt that is not coming --
      // it would turn a missed trigger into a 15-minute blind spot.
      const uint32_t fallback = effectiveIdleInterval();
      if (seconds > fallback) seconds = fallback;
      // Print INT1_SRC. Without it "still asserted" is a dead end: it cannot
      // distinguish a real interrupt condition (IA bit set) from a failed I2C
      // read (0xFF) from a pin that is high for some reason of its own (0x00).
      Serial.printf(
          "[power] INT still asserted after %u clears -- SRC=0x%02X IA=%d -- "
          "timer-only sleep, %lus\n",
          (unsigned)tries, src, (src != 0xFF && (src & 0x40)) ? 1 : 0,
          (unsigned long)seconds);
    }
  }
#endif

  // wire= is here because its absence was indistinguishable from a stale binary.
  // A log that says nothing about a flag cannot tell you whether the flag was
  // false or whether the code that would have mentioned it was never flashed.
  Serial.printf(
      "[power] sleeping %lus (wake #%lu, virtual t=%lus, wire=%d, build " __TIME__
      ")\n",
      (unsigned long)seconds, (unsigned long)rtc.wakeCount,
      (unsigned long)(rtc.virtualMs / 1000),
#if MOTION_WAKE_PIN >= 0
      rtc.motionWirePresent ? 1 : 0
#else
      -1
#endif
  );
  Serial.flush();

#if PIN_LED >= 0
  // Never leave an indicator lit going into deep sleep. An LED draws a few mA
  // against a ~20 uA sleep budget -- two orders of magnitude -- so one left on
  // turns years of runtime into weeks. It happens to end up off in the normal
  // path today, but only because nothing writes it after pinMode(); the portal
  // exits mid-blink and would leave it lit. Do not rely on a pin defaulting.
  digitalWrite(PIN_LED, LED_ACTIVE_LOW ? HIGH : LOW);
#endif

  esp_sleep_enable_timer_wakeup((uint64_t)seconds * 1000000ULL);

#if MOTION_WAKE_PIN >= 0
  if (armGpio) {
    // EXT1, not esp_deep_sleep_enable_gpio_wakeup().
    //
    // esp_deep_sleep_enable_gpio_wakeup() does not appear anywhere in
    // Espressif's ESP32-C6 sleep documentation, and on this chip it behaves as a
    // level check at sleep ENTRY rather than a wakeup source that stays live for
    // the duration of the sleep. So it woke the chip reliably whenever the pin
    // was already high going in -- which is precisely the stuck-latch condition
    // that made motion wake look like it worked -- and never once woke it on a
    // genuine low-to-high transition during sleep.
    //
    // The documented deep-sleep GPIO source on C6 is ext1, driven by the RTC
    // controller, which is explicitly specified to work with the RTC peripheral
    // domain powered down. wakeReasonName() below already maps
    // ESP_SLEEP_WAKEUP_EXT1 to "motion"; it was simply never being reached.
    //
    // The pull MUST be set through rtc_gpio_*, not Arduino's pinMode(). The
    // digital IO domain powers down in deep sleep and takes an INPUT_PULLDOWN
    // configured there with it, leaving the wake pin floating against a wakeup
    // condition of ANY_HIGH -- the exact arrangement that wakes continuously on
    // coupled noise. ESP-IDF locks the pad state before entering sleep, so
    // configuring it here is enough.
    // CHECK THE RETURN VALUES. All of them.
    //
    // Twice in one evening the fault turned out to be a call that silently did
    // nothing: eight register writes into a wedged I2C driver, then a wakeup
    // source that is not the documented one for this chip. Both looked identical
    // to success from the log. An esp_err_t that nobody reads is the same bug
    // waiting to happen a third time -- ESP_ERR_INVALID_ARG here, for a pin that
    // is not a valid wake source, would leave the unit sleeping through
    // everything with a perfectly clean boot banner.
    const esp_err_t ePull = rtc_gpio_pulldown_en((gpio_num_t)MOTION_WAKE_PIN);
    const esp_err_t eUp = rtc_gpio_pullup_dis((gpio_num_t)MOTION_WAKE_PIN);
#if ESP_IDF_VERSION >= ESP_IDF_VERSION_VAL(5, 3, 0)
    const esp_err_t eArm = esp_sleep_enable_ext1_wakeup_io(
        1ULL << MOTION_WAKE_PIN, ESP_EXT1_WAKEUP_ANY_HIGH);
#else
    const esp_err_t eArm = esp_sleep_enable_ext1_wakeup(
        1ULL << MOTION_WAKE_PIN, ESP_EXT1_WAKEUP_ANY_HIGH);
#endif

    if (eArm != ESP_OK || ePull != ESP_OK || eUp != ESP_OK) {
      Serial.printf(
          "[power] EXT1 ARM FAILED on GPIO%d: arm=%s pulldown=%s pullup=%s\n",
          MOTION_WAKE_PIN, esp_err_to_name(eArm), esp_err_to_name(ePull),
          esp_err_to_name(eUp));
      Serial.println("[power] motion wake is NOT active despite the banner");
    } else {
      // Say so positively. All evening the only evidence that arming had
      // happened was the ABSENCE of a warning, which is not evidence.
      Serial.printf("[power] ext1 armed on GPIO%d, wake on HIGH (pin reads %s)\n",
                    MOTION_WAKE_PIN,
                    digitalRead(MOTION_WAKE_PIN) ? "HIGH" : "low");
    }
  }
#endif

  // Nothing to do to the clock here. It is read once per wake by
  // accountForWake(), on the other side. Advancing it by `seconds` at this point
  // is the bug that let a shaken unit clock up an hour of machine time in five
  // real seconds -- we do not yet know whether this sleep will run its course.
  esp_deep_sleep_start();
}

inline const char* wakeReasonName() {
  switch (esp_sleep_get_wakeup_cause()) {
    case ESP_SLEEP_WAKEUP_TIMER: return "timer";
    case ESP_SLEEP_WAKEUP_GPIO:  return "motion";
    case ESP_SLEEP_WAKEUP_EXT1:  return "motion";
    default:                     return "power-on";
  }
}

}  // namespace laundry
