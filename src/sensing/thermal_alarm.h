// thermal_alarm.h - Charge-evidence and hysteresis policy for the warning.

#pragma once

// About 25 counts of rise over this unit's coldest observed value. The
// uncalibrated sensor reports relative change, not absolute temperature.
#ifndef THERMAL_RISE_ALARM_COUNTS
#define THERMAL_RISE_ALARM_COUNTS 25
#endif

// Re-arm below the warning threshold to avoid repeated alerts near the edge.
#ifndef THERMAL_CLEAR_COUNTS
#define THERMAL_CLEAR_COUNTS 18
#endif

namespace laundry {

struct ThermalAlarmTransition {
  bool alarmed;
  bool notify;
  bool cleared;
};

// Voltage alone is not evidence of USB power: an unplugged, fully charged cell
// can remain at high voltage. The external-power flag is based on observed
// charge rate and retained across ambiguous readings.
inline ThermalAlarmTransition thermalAlarmTransition(bool onExternalPower,
                                                      bool wasAlarmed,
                                                      int delta) {
  if (!onExternalPower) return {false, false, false};
  if (!wasAlarmed && delta >= THERMAL_RISE_ALARM_COUNTS)
    return {true, true, false};
  if (wasAlarmed && delta <= THERMAL_CLEAR_COUNTS)
    return {false, false, true};
  return {wasAlarmed, false, false};
}

}  // namespace laundry
