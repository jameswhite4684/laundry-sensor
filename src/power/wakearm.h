// wakearm.h - Whether it is safe to arm GPIO wake this sleep.
//
// THE FAILURE THIS PREVENTS
// -------------------------
// GPIO deep-sleep wake on this chip is LEVEL triggered, not edge triggered. Arm
// it on a pin that is already high and the sequence is: sleep, notice the pin is
// high, wake. Immediately. Every time. The unit spends its life in a roughly 1 Hz
// boot loop, works perfectly as far as any log shows, and flattens the pack in
// days instead of years.
//
// The LIS3DH's INT1 is configured to LATCH (CTRL_REG5 = 0x08), so once motion
// trips it the pin stays high until INT1_SRC is read. configureMotionInterrupt()
// does read it -- but that runs early in setup(), and the unit then spends about
// a second awake taking the RMS sample, reading the battery, sometimes bringing
// up WiFi. Movement during THAT second re-latches INT1, and nothing looks at the
// pin again before sleeping.
//
// Observed on device f64a80: twenty-six wakes in thirty-two seconds, on a unit
// that was only being handled. A sensor bolted to a vibrating machine would sit
// in it permanently, which is the entire deployment case.
//
// THE POLICY
// ----------
// Clear the latch immediately before arming, then LOOK AT THE PIN. If it is
// still high, do not arm GPIO wake for this sleep -- take the timer instead.
//
// Refusing to arm costs at most one missed motion trigger. Arming against a high
// pin costs the battery. Those are not comparable, so the decision is not close.
//
// Nor is a missed trigger as expensive as it sounds: the RMS sample taken during
// this same wake has already been through the detector. If the machine is running
// -- the usual reason INT is stuck high -- the state machine has already seen it
// and shortened the interval on its own. The trigger only exists to make us look;
// we just looked.

#pragma once

namespace laundry {

struct WakeArming {
  // Arm GPIO wake for this sleep.
  bool armGpio;

  // INT was still asserted after we cleared the latch. Worth logging: it is
  // normal for a running machine and suspicious for an idle one.
  bool intStuckHigh;
};

// wirePresent    - the INT wire was detected at cold boot
// pinHighAfterClear - the wake pin still reads high after reading INT1_SRC
inline WakeArming decideGpioWake(bool wirePresent, bool pinHighAfterClear) {
  // No wire: the pin is floating or pulled down and means nothing. Arming here
  // is the original "wakes constantly on coupled noise" bug.
  if (!wirePresent) return WakeArming{false, false};

  // Wire present but still asserted. Arming would guarantee an instant wake.
  if (pinHighAfterClear) return WakeArming{false, true};

  return WakeArming{true, false};
}

}  // namespace laundry
