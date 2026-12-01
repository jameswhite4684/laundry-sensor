#include <cstdio>

#include "sensing/thermal_alarm.h"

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

int main() {
  const ThermalAlarmTransition warmUnplugged =
      thermalAlarmTransition(false, false, THERMAL_RISE_ALARM_COUNTS + 5);
  ok(!warmUnplugged.alarmed, "hot appliance on battery does not latch");
  ok(!warmUnplugged.notify, "hot appliance on battery does not notify");

  const ThermalAlarmTransition belowThreshold =
      thermalAlarmTransition(true, false, THERMAL_RISE_ALARM_COUNTS - 1);
  ok(!belowThreshold.alarmed, "rise below threshold does not latch");
  ok(!belowThreshold.notify, "rise below threshold does not notify");

  const ThermalAlarmTransition crossingThreshold =
      thermalAlarmTransition(true, false, THERMAL_RISE_ALARM_COUNTS);
  ok(crossingThreshold.alarmed, "charging rise at threshold latches");
  ok(crossingThreshold.notify, "charging rise at threshold notifies once");

  const ThermalAlarmTransition stillHot =
      thermalAlarmTransition(true, true, THERMAL_RISE_ALARM_COUNTS + 5);
  ok(stillHot.alarmed, "hot excursion remains latched");
  ok(!stillHot.notify, "latched hot excursion does not notify repeatedly");

  const ThermalAlarmTransition cooled =
      thermalAlarmTransition(true, true, THERMAL_CLEAR_COUNTS);
  ok(!cooled.alarmed, "cooling to clear threshold resets latch");
  ok(cooled.cleared, "cooling transition is reported as cleared");
  ok(!cooled.notify, "cooling transition does not notify");

  printf("%d checks, %d failures\n", checks, failures);
  return failures ? 1 : 0;
}
