// sleepclock.h - Keeping a continuous timeline across deep sleep.
//
// THE PROBLEM
// -----------
// millis() restarts at zero on every wake, so it cannot measure a 40-minute wash
// cycle. The firmware keeps its own clock in RTC memory instead, and everything
// that matters reads it: cycle duration, the quiet window that decides a load has
// finished, the nag timers, the health baselines.
//
// A clock that is wrong here does not fail loudly. It fabricates or erases
// machine activity, and the baselines built on top are wrong in a way no
// assertion catches.
//
// TWO BUGS, IN ORDER
// ------------------
// 1. OVER-COUNTING. The original code advanced the clock just before sleeping,
//    by the interval it was ABOUT to request:
//
//        rtc.virtualMs += seconds * 1000u;
//
//    Correct only when the timer is what wakes us. Once the LIS3DH INT wire was
//    fitted, a motion interrupt could cut a 900 s sleep to two seconds and the
//    clock still booked all 900. A bench capture: four wakes across five real
//    seconds advanced it by an hour.
//
// 2. UNDER-COUNTING. Measuring the sleep itself fixed that and revealed the bug
//    underneath: the clock only ever counted time spent ASLEEP. Time spent awake
//    -- sampling, WiFi, MQTT -- was never counted at all. At one wake per 900 s
//    that was a 0.3% error and invisible. During a motion storm, where the unit
//    is awake more than it is asleep and each sleep is a fraction of a second
//    that truncates to zero, the clock nearly stops: nine wakes across 13.6 real
//    seconds advanced it by 2.
//
// WHAT IT DOES NOW
// ----------------
// Measures WAKE TO WAKE. One wall-clock reading per wake, and the clock advances
// by the whole interval since the previous reading -- awake time and sleep time
// together, with no gap between accounting points for time to leak into.
//
// Sub-second intervals are carried rather than truncated. Flooring each one up to
// a second would over-credit a storm by 2x; dropping them loses the time
// entirely. The remainder rolls into the next wake, so the sum stays exact
// however the intervals fall.
//
// The wall clock survives deep sleep because the RTC timer runs with the CPU off
// and esp_sleep restores the system clock from it before setup(). See
// accountForWake() in power.h for the side that touches hardware, and
// test/test_sleepclock.cpp for the arithmetic.

#pragma once

#include <stdint.h>

namespace laundry {

// Generous ceiling on how long a single wake can legitimately stay awake before
// sleeping again: a cold boot brings up WiFi, MQTT and discovery. Used only to
// bound a clock reading that has clearly gone wrong -- see accountWake().
static const uint32_t MAX_AWAKE_MS = 60000;

struct WakeAccount {
  // Advance the virtual clock by this. Covers awake AND asleep time.
  uint32_t elapsedMs;

  // Whole seconds of credit this window represents, for the detector. Legitimately
  // zero on a rapid wake -- the leftover is in carryMs, not lost.
  uint32_t windowSec;

  // Sub-second remainder to hand back on the next wake.
  uint32_t carryMs;

  // false -> the clock was unusable and these are fallback figures derived from
  // the interval we ASKED to sleep for. Also the normal state on a cold boot,
  // where there is no previous wake to measure against.
  bool measured;
};

// lastWakeUs / nowUs are wall-clock microseconds at consecutive accounting
// points. carryMs is the remainder returned by the previous call. intendedSec is
// the sleep interval that was armed, used only as a fallback and a sanity bound.
inline WakeAccount accountWake(uint64_t lastWakeUs, uint64_t nowUs,
                               uint32_t carryMs, uint32_t intendedSec) {
  // No previous reading (cold boot), or a clock that did not advance across the
  // sleep, which means the RTC time was not carried over and the reading is
  // meaningless. Fall back to the intention: wrong for a motion wake, but
  // BOUNDED, and a bounded error beats a garbage timestamp.
  if (lastWakeUs == 0 || nowUs <= lastWakeUs) {
    return WakeAccount{intendedSec * 1000u, intendedSec, carryMs, false};
  }

  uint64_t elapsedMs = (nowUs - lastWakeUs) / 1000ULL;

  // We cannot legitimately be further from the last wake than the timer we armed
  // plus the time a wake can spend awake. Anything beyond that is a bad reading,
  // so clamp. This deliberately keeps the error on the side of a clock running
  // SLOW, which only delays a decision, rather than fast, which invents machine
  // activity that never happened.
  const uint64_t ceilingMs = (uint64_t)intendedSec * 1000ULL + MAX_AWAKE_MS;
  if (elapsedMs > ceilingMs) elapsedMs = ceilingMs;

  const uint64_t pool = (uint64_t)carryMs + elapsedMs;

  return WakeAccount{(uint32_t)elapsedMs, (uint32_t)(pool / 1000ULL),
                     (uint32_t)(pool % 1000ULL), true};
}

}  // namespace laundry
