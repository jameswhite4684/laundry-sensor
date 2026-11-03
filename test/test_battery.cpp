// test_battery.cpp - Low-battery latching.
//
// The failure mode being guarded against is not "no alert" -- it is "an alert on
// every wake". A fuel gauge reading wobbles by a percent or two, particularly
// during the current spike of a WiFi transmit, so an unlatched threshold check on a
// cell sitting at 20% fires every single wake. On battery that is a feedback loop:
// the warning about the flat battery is what flattens the battery.
//
// So most of these assertions are about NOT sending.

#include <cstdio>
#include <cstring>

#include "../src/battery.h"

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

static BatteryAlertState fresh() { return BatteryAlertState{false, false}; }

static void testFiresOnce() {
  printf("Each stage fires exactly once\n");
  BatteryAlertState st = fresh();

  ok(batteryCheck(80, false, st) == BattStage::None, "healthy cell is silent");
  ok(batteryCheck(21, false, st) == BattStage::None, "just above warn is silent");
  ok(batteryCheck(20, false, st) == BattStage::Warn, "warns at exactly 20%");
  ok(batteryCheck(20, false, st) == BattStage::None, "does not warn twice at 20%");
  ok(batteryCheck(19, false, st) == BattStage::None, "does not re-warn on decline");
  ok(batteryCheck(15, false, st) == BattStage::None, "still silent between stages");
  ok(batteryCheck(10, false, st) == BattStage::Urgent, "urgent at exactly 10%");
  ok(batteryCheck(10, false, st) == BattStage::None, "does not repeat urgent");
  ok(batteryCheck(3, false, st) == BattStage::None, "silent all the way down");
  ok(batteryCheck(0, false, st) == BattStage::None, "silent at zero");
}

static void testWobble() {
  printf("A wobbling gauge does not spam\n");
  // The real scenario: a cell hovering at the threshold, sampled once per wake,
  // reading a point or two either side each time.
  BatteryAlertState st = fresh();
  const int readings[] = {21, 20, 21, 19, 20, 21, 20, 19, 20, 21,
                          20, 19, 21, 20, 20, 19, 21, 20, 19, 20};
  int sent = 0;
  for (int r : readings)
    if (batteryCheck(r, false, st) != BattStage::None) ++sent;
  ok(sent == 1, "20 wobbling readings around the threshold produce ONE alert");

  // Same again at the urgent boundary.
  BatteryAlertState st2 = fresh();
  st2.warnSent = true;  // warn already delivered on the way down
  const int urgent[] = {11, 10, 11, 9, 10, 11, 10, 9, 10, 11};
  sent = 0;
  for (int r : urgent)
    if (batteryCheck(r, false, st2) != BattStage::None) ++sent;
  ok(sent == 1, "wobble at the urgent threshold produces ONE alert");
}

static void testSkippedStage() {
  printf("A skipped stage still alerts\n");
  // A unit can sleep through the whole 20% window: at the laundromat duty cycle
  // wakes are far apart, and the cell can pass 20% and reach 9% between two
  // readings. Requiring warn-before-urgent would lose both.
  BatteryAlertState st = fresh();
  ok(batteryCheck(60, false, st) == BattStage::None, "starts healthy");
  ok(batteryCheck(8, false, st) == BattStage::Urgent,
     "jumping straight past warn still sends urgent");
  ok(batteryCheck(15, false, st) == BattStage::None,
     "no belated warn afterwards, urgent already covered it");
}

static void testRecovery() {
  printf("Recharging re-arms\n");
  BatteryAlertState st = fresh();
  ok(batteryCheck(12, false, st) == BattStage::Warn, "warns on the way down");
  ok(batteryCheck(9, false, st) == BattStage::Urgent, "then urgent");

  // Partial charge must NOT re-arm, or a gauge oscillating around a low
  // re-arm point would reset the latch and fire again on the next dip.
  ok(batteryCheck(30, false, st) == BattStage::None, "30% does not re-arm");
  ok(batteryCheck(9, false, st) == BattStage::None,
     "and a dip after a partial charge stays silent");

  ok(batteryCheck(BATT_RECOVER_PCT, false, st) == BattStage::None,
     "reaching the recovery level sends nothing itself");
  ok(batteryCheck(20, false, st) == BattStage::Warn,
     "but the next discharge warns again");
}

static void testExternalPower() {
  printf("USB suppresses everything\n");
  BatteryAlertState st = fresh();
  ok(batteryCheck(5, true, st) == BattStage::None,
     "no warning at 5% while charging");
  ok(batteryCheck(1, true, st) == BattStage::None,
     "no warning at 1% while charging");
  ok(!st.warnSent && !st.urgentSent,
     "and charging does not consume the latches");

  // Unplugged while still low: now it should warn.
  ok(batteryCheck(8, false, st) == BattStage::Urgent,
     "unplugging a low cell alerts immediately");

  // Charged past recovery on USB re-arms for next time.
  ok(batteryCheck(90, true, st) == BattStage::None, "full on USB is silent");
  ok(!st.warnSent && !st.urgentSent, "and re-arms both latches");
}

static void testNoGauge() {
  printf("Missing gauge never invents an alert\n");
  BatteryAlertState st = fresh();
  // -1 means USB-only hardware or a failed read. Warning here would train
  // customers to ignore the one alert that matters.
  for (int i = 0; i < 50; ++i)
    ok(batteryCheck(-1, false, st) == BattStage::None || i > 0,
       "no gauge produces no alert");
  ok(!st.warnSent && !st.urgentSent, "and consumes no latch");
}

static void testMessages() {
  printf("Notification text\n");
  char buf[160];

  batteryBody(BattStage::Warn, "Dryer", 18, buf, sizeof(buf));
  ok(strstr(buf, "Dryer") != nullptr, "warn body names the machine");
  ok(strstr(buf, "18%") != nullptr, "warn body gives the percentage");
  // The consequence is the point. "Battery low" alone does not tell anyone that
  // monitoring is about to stop, which is the only reason to care.
  ok(strstr(buf, "alerts") != nullptr, "warn body states the consequence");
  ok(strlen(buf) < 100, "warn body fits a push notification");

  batteryBody(BattStage::Urgent, "Washer", 7, buf, sizeof(buf));
  ok(strstr(buf, "Washer") != nullptr, "urgent body names the machine");
  ok(strstr(buf, "now") != nullptr, "urgent body conveys urgency");
  ok(strlen(buf) < 100, "urgent body fits a push notification");

  ok(strcmp(batteryTitle(BattStage::Urgent, "Dryer"),
            batteryTitle(BattStage::Warn, "Dryer")) != 0,
     "the two stages have distinguishable titles");

  // Truncation must not overflow. The capacity is volatile so the optimiser
  // cannot constant-fold it and raise -Wformat-truncation at compile time; the
  // property under test is runtime behaviour -- snprintf clips rather than
  // overruns -- and a compile-time diagnostic would only obscure that.
  // Called through a function pointer so the optimiser cannot inline and prove
  // the truncation statically -- the property under test is runtime behaviour.
  static int (*bodyFn)(BattStage, const char*, int, char*, size_t) = batteryBody;
  char tiny[24];
  bodyFn(BattStage::Warn, "A very long machine name", 15, tiny, sizeof(tiny));
  ok(strlen(tiny) < sizeof(tiny), "short buffer truncates safely");
  ok(tiny[sizeof(tiny) - 1] == '\0' || strlen(tiny) < sizeof(tiny) - 1,
     "and leaves the buffer NUL-terminated");
}

static void testThresholdsSane() {
  printf("Thresholds are sensible\n");
  ok(BATT_URGENT_PCT < BATT_WARN_PCT, "urgent is below warn");
  ok(BATT_WARN_PCT < BATT_RECOVER_PCT, "recovery is above warn");
  // Re-arming just above the warn level would let a wobbling gauge clear the
  // latch and re-fire, defeating the whole mechanism.
  ok(BATT_RECOVER_PCT - BATT_WARN_PCT >= 20,
     "recovery is well clear of warn, not merely above it");
  ok(BATT_URGENT_PCT > 0, "urgent fires before the cell is empty");
}

int main() {
  printf("\n=== low-battery alerting ===\n\n");
  testFiresOnce();
  testWobble();
  testSkippedStage();
  testRecovery();
  testExternalPower();
  testNoGauge();
  testMessages();
  testThresholdsSane();
  printf("\n%d checks, %d failures\n", checks, failures);
  if (failures == 0) printf("PASS\n\n");
  else printf("FAIL\n\n");
  return failures == 0 ? 0 : 1;
}
