// test_sleepclock.cpp - Crediting the virtual clock with real elapsed time.
//
// Neither bug this guards against crashes or logs an error. Both make the unit
// believe the machine ran for a different length of time than it did, and every
// downstream timestamp -- cycle duration, the quiet window that ends a load, the
// health baselines -- inherits the lie.
//
// Both are taken from real bench captures on device f64a80:
//
//   OVER-COUNTING (the original bug). The clock advanced by the interval it was
//   about to sleep for. Motion wake made that wrong: wake #26 at virtual
//   t=22500 s, wake #30 at t=26100 s -- an hour of machine time invented across
//   five real seconds of somebody shaking the sensor.
//
//   UNDER-COUNTING (what measuring the sleep revealed). Counting only sleep time
//   ignored time spent awake, and sub-second sleeps truncated to zero: wakes #23
//   to #32, 13.6 real seconds, clock advanced by 2.
//
// So the assertions below come in pairs: not too much, and not too little.

#include <cstdio>

#include "../src/sleepclock.h"

using namespace laundry;

static int checks = 0;
static int failures = 0;

static void ok(bool cond, const char* what) {
  ++checks;
  if (!cond) {
    ++failures;
    printf("  FAIL: %s\n", what);
  }
}

static const uint64_t MS = 1000ULL;
static const uint64_t SEC = 1000000ULL;
static const uint64_t BASE = 1750000000ULL * SEC;  // a plausible epoch reading

static void testTimerWake() {
  printf("A full timer cycle books the whole interval\n");
  // 900 s asleep plus 3 s awake doing the sampling.
  const WakeAccount a = accountWake(BASE, BASE + 903 * SEC, 0, 900);
  ok(a.elapsedMs == 903000, "903s wake-to-wake credits 903s");
  ok(a.windowSec == 903, "and the detector sees a 903s window");
  ok(a.carryMs == 0, "nothing left over");
  ok(a.measured, "reported as measured");
}

static void testAwakeTimeIsCounted() {
  printf("Time spent awake counts, not just time asleep\n");
  // The regression that measuring the sleep alone would miss entirely: a wake
  // that spends 4s awake and then sleeps only 1s before the INT fires again.
  const WakeAccount a = accountWake(BASE, BASE + 5 * SEC, 0, 900);
  ok(a.elapsedMs == 5000, "5s wake-to-wake credits 5s, not the 1s slept");
  ok(a.windowSec == 5, "window matches");
}

static void testMotionStormDoesNotInflate() {
  printf("A motion storm books real seconds, not the armed interval\n");
  const WakeAccount two = accountWake(BASE, BASE + 2 * SEC, 0, 900);
  ok(two.elapsedMs == 2000, "2s into a 900s sleep credits 2s, not 900");

  // The shape of the first capture: four wakes across five real seconds used to
  // advance the clock by 3600s.
  uint32_t total = 0;
  for (int i = 0; i < 4; ++i) {
    total += accountWake(BASE, BASE + 1250 * MS, 0, 900).elapsedMs;
  }
  ok(total == 5000, "four 1.25s wakes total 5s, not 3600s");
}

static void testSubSecondWakesCarryRatherThanVanish() {
  printf("Sub-second wakes accumulate instead of truncating away\n");

  // The shape of the second capture: rapid wakes, each well under a second.
  // Counting whole seconds per wake would score all of these as zero.
  uint64_t clock = 0;
  uint32_t carry = 0;
  uint32_t windowTotal = 0;
  for (int i = 0; i < 9; ++i) {
    const WakeAccount a = accountWake(BASE, BASE + 400 * MS, carry, 900);
    clock += a.elapsedMs;
    carry = a.carryMs;
    windowTotal += a.windowSec;
  }
  ok(clock == 3600, "nine 400ms wakes advance the clock by the full 3.6s");
  ok(windowTotal == 3, "and yield 3 whole seconds of detector credit");
  ok(carry == 600, "with 600ms carried into the next wake");

  // The opposite failure: flooring each window up to 1s would have scored 9.
  ok(windowTotal < 9, "rapid wakes are not each rounded up to a second");
}

static void testCarryIsExactOverTime() {
  printf("The carry makes the sum exact however intervals fall\n");
  uint32_t carry = 0;
  uint64_t clock = 0;
  uint32_t windowTotal = 0;
  // 7 x 1500ms = 10.5s exactly.
  for (int i = 0; i < 7; ++i) {
    const WakeAccount a = accountWake(BASE, BASE + 1500 * MS, carry, 900);
    clock += a.elapsedMs;
    carry = a.carryMs;
    windowTotal += a.windowSec;
  }
  ok(clock == 10500, "clock is exact in milliseconds");
  ok(windowTotal == 10, "ten whole seconds credited");
  ok(carry == 500, "half a second still in hand");
}

static void testClampedToPlausibleCeiling() {
  printf("An impossible interval is clamped, never credited\n");
  // Cannot be further from the last wake than the armed timer plus the longest
  // a wake can stay awake.
  const WakeAccount over = accountWake(BASE, BASE + 5000 * SEC, 0, 900);
  ok(over.elapsedMs == 900000 + MAX_AWAKE_MS, "clamped to timer + max awake");
  ok(over.measured, "clamping does not make it a fallback");

  const WakeAccount fine = accountWake(BASE, BASE + 910 * SEC, 0, 900);
  ok(fine.elapsedMs == 910000, "a normal overshoot inside the ceiling stands");
}

static void testUnusableClockFallsBack() {
  printf("A clock that did not survive the sleep falls back to the intention\n");

  const WakeAccount same = accountWake(BASE, BASE, 0, 900);
  ok(same.elapsedMs == 900000, "a stalled clock credits the intended interval");
  ok(!same.measured, "flagged unmeasured");

  const WakeAccount back = accountWake(BASE, BASE - 5 * SEC, 0, 300);
  ok(back.elapsedMs == 300000, "a clock that ran backwards credits the intention");
  ok(!back.measured, "also flagged unmeasured");
}

static void testColdStartAddsNothing() {
  printf("A cold start has no previous wake and invents nothing\n");
  // rtcInit() zeroes the struct, so lastWakeUs and intendedSleepSec are both 0.
  const WakeAccount a = accountWake(0, BASE, 0, 0);
  ok(a.elapsedMs == 0, "clock stays at zero");
  ok(a.windowSec == 0, "no window credit");
  ok(!a.measured, "flagged unmeasured");
}

int main() {
  printf("\nsleepclock\n----------\n");
  testTimerWake();
  testAwakeTimeIsCounted();
  testMotionStormDoesNotInflate();
  testSubSecondWakesCarryRatherThanVanish();
  testCarryIsExactOverTime();
  testClampedToPlausibleCeiling();
  testUnusableClockFallsBack();
  testColdStartAddsNothing();

  printf("\n%d checks, %d failures\n", checks, failures);
  return failures == 0 ? 0 : 1;
}
