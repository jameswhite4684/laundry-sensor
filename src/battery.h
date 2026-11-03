// battery.h - Low-battery warnings.
//
// THE FAILURE THIS PREVENTS, AND WHY IT IS THE WORST ONE AVAILABLE
// ---------------------------------------------------------------
// When the cell dies, the sensor stops sending notifications. That is also what
// it does when no laundry is running. **A dead sensor and an idle machine produce
// exactly the same output: nothing.**
//
// So the customer does not experience a failure. They experience their laundry
// alerts quietly ceasing to exist, and the natural reading of silence is "the load
// must not be finished yet". They find out weeks later, by noticing an absence --
// which is the hardest kind of bug for a person to notice at all.
//
// Every other failure in this firmware announces itself. A WiFi drop retries and
// logs. A failed update rolls back. A bad signature is refused. This one is silent
// by construction, which is precisely why it needs an explicit alert.
//
// The battery percentage was already published to MQTT, and Home Assistant even
// builds a battery entity from it. That helps the minority of customers who run a
// broker. The target customer -- ntfy on a phone, no hub, which is the whole
// premise of the product -- got nothing at all.
//
// WHY TWO STAGES
// --------------
// One warning is either too early to act on or too late to act on.
//
//   20%  "order a cable / plan a swap"   -- weeks of runtime left
//   10%  "do it now"                     -- days
//
// At the home duty cycle in PARTS.md, 20% of a 2000 mAh pack with motion wake is
// still several weeks. A single alert at 10% would be honest but would arrive as an
// emergency; a single alert at 20% would be ignored and forgotten.
//
// WHY HYSTERESIS AND LATCHING MATTER MORE HERE THAN ELSEWHERE
// -----------------------------------------------------------
// A fuel gauge reading wobbles, especially under the current spike of a WiFi
// transmit. Without latching, a cell sitting at 20% crosses the threshold on every
// wake and sends a notification every wake. On battery that is a feedback loop --
// the warning about the flat battery is itself flattening the battery.
//
// So each stage fires ONCE and latches. The latch clears only when the cell is
// charged well above the threshold (RECOVER_PCT), so a genuine recharge re-arms the
// warning for next time and a wobbling reading does not.

#pragma once

#include <stdint.h>
#include <stdio.h>   // snprintf
#include <stddef.h>  // size_t

namespace laundry {

// Stage thresholds, in percent.
static const int BATT_WARN_PCT = 20;
static const int BATT_URGENT_PCT = 10;

// Clear the latches only above this. Deliberately well clear of BATT_WARN_PCT:
// re-arming at, say, 21% would let a gauge that oscillates between 19 and 21
// re-fire indefinitely, which is the exact loop the latch exists to stop.
static const int BATT_RECOVER_PCT = 50;

enum class BattStage : uint8_t {
  None = 0,
  Warn = 1,
  Urgent = 2,
};

// Latched state, small enough to live in RTC memory across deep sleep. It MUST
// survive sleep -- a battery unit reboots on every wake, so anything held in
// ordinary memory would reset constantly and every wake would look like the first
// time the threshold was crossed.
struct BatteryAlertState {
  bool warnSent;
  bool urgentSent;
};

// Decide what to send, if anything, and update the latches.
//
// `pct` is -1 when there is no fuel gauge or the reading is unavailable, in which
// case nothing is ever sent -- inventing a low-battery warning from a missing
// reading would train customers to ignore the alert that matters.
//
// `onExternalPower` suppresses everything: a unit on USB is charging, and warning
// about a low reading while it climbs is noise.
//
// Kept free of any Arduino dependency so the latch behaviour is testable on a PC.
// It is exactly the kind of logic that looks obviously correct and then sends
// forty notifications overnight.
inline BattStage batteryCheck(int pct, bool onExternalPower,
                              BatteryAlertState& st) {
  if (pct < 0) return BattStage::None;

  if (onExternalPower) {
    // Charging. Re-arm once genuinely recovered so the next discharge warns again.
    if (pct >= BATT_RECOVER_PCT) {
      st.warnSent = false;
      st.urgentSent = false;
    }
    return BattStage::None;
  }

  if (pct >= BATT_RECOVER_PCT) {
    st.warnSent = false;
    st.urgentSent = false;
    return BattStage::None;
  }

  // Urgent takes precedence, and sends even if the warn stage never fired --
  // a unit that slept through the 20% window on a long gap between wakes must
  // still get the 10% alert rather than silently skipping both.
  if (pct <= BATT_URGENT_PCT && !st.urgentSent) {
    st.urgentSent = true;
    st.warnSent = true;  // suppress a later, weaker warning on the way down
    return BattStage::Urgent;
  }

  if (pct <= BATT_WARN_PCT && !st.warnSent) {
    st.warnSent = true;
    return BattStage::Warn;
  }

  return BattStage::None;
}

// Notification text. Short, because phones truncate push bodies at roughly 100
// characters -- the same constraint HEALTH.md hit with its findings.
//
// The body says what will happen if it is ignored, because "battery low" alone
// does not convey that the machine will stop being monitored. That consequence is
// the entire reason for the alert.
inline const char* batteryTitle(BattStage s, const char* machineName) {
  (void)machineName;
  return s == BattStage::Urgent ? "Sensor battery critical"
                                : "Sensor battery low";
}

inline int batteryBody(BattStage s, const char* machineName, int pct, char* out,
                       size_t len) {
  if (s == BattStage::Urgent) {
    return snprintf(out, len,
                    "%s sensor at %d%%. Charge it now or you will stop getting "
                    "alerts.",
                    machineName, pct);
  }
  return snprintf(out, len,
                  "%s sensor at %d%%. Charge it soon to keep getting alerts.",
                  machineName, pct);
}

}  // namespace laundry
