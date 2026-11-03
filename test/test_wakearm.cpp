// test_wakearm.cpp - Refusing to arm GPIO wake against a pin that is already high.
//
// This guards a policy, not an algorithm. The arithmetic is three branches; the
// value is that the branches cannot be quietly simplified away by someone who
// reads `decideGpioWake` and concludes it is doing nothing useful.
//
// It is doing something useful. GPIO deep-sleep wake on the ESP32-C6 is LEVEL
// triggered. Arm it on a high pin and the chip sleeps, immediately sees a high
// pin, and wakes -- forever, at roughly 1 Hz, with every log line looking
// perfectly healthy. Device f64a80 did twenty-six wakes in thirty-two seconds
// this way, because the LIS3DH's latched INT1 had been re-tripped by handling
// during the second the unit spends awake after the latch is cleared in setup().
//
// The asymmetry is the whole argument: refusing to arm costs at most one missed
// motion trigger, and the RMS sample from the same wake has already been through
// the detector anyway. Arming against a high pin costs the battery.

#include <cstdio>

#include "../src/wakearm.h"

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

static void testNormalCase() {
  printf("Wire present and INT released -> arm\n");
  const WakeArming w = decideGpioWake(true, false);
  ok(w.armGpio, "arms GPIO wake");
  ok(!w.intStuckHigh, "nothing to report");
}

static void testStuckHigh() {
  printf("Wire present but INT still asserted -> do NOT arm\n");
  const WakeArming w = decideGpioWake(true, true);
  ok(!w.armGpio, "refuses to arm against a high pin");
  ok(w.intStuckHigh, "flags it so the log shows why");
}

static void testNoWire() {
  printf("No INT wire -> never arm, whatever the pin reads\n");
  // A pin with no wire on it is floating or pulled down and carries no
  // information. Arming on it is the original "wakes on coupled noise" bug.
  const WakeArming low = decideGpioWake(false, false);
  ok(!low.armGpio, "no wire, pin low: does not arm");
  ok(!low.intStuckHigh, "and does not blame INT");

  const WakeArming high = decideGpioWake(false, true);
  ok(!high.armGpio, "no wire, pin high: still does not arm");
  ok(!high.intStuckHigh,
     "a high pin with no wire is noise, not a stuck interrupt");
}

static void testArmingRequiresBoth() {
  printf("Arming is the narrow case, not the default\n");
  int armed = 0;
  for (int wire = 0; wire < 2; ++wire) {
    for (int high = 0; high < 2; ++high) {
      if (decideGpioWake(wire != 0, high != 0).armGpio) ++armed;
    }
  }
  ok(armed == 1, "exactly one of the four input combinations arms");
}

int main() {
  printf("\nwakearm\n-------\n");
  testNormalCase();
  testStuckHigh();
  testNoWire();
  testArmingRequiresBoth();

  printf("\n%d checks, %d failures\n", checks, failures);
  return failures == 0 ? 0 : 1;
}
