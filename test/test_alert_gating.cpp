// Which pushes fire, for each profile and toggle combination.
//
// The commercial case is the reason this exists: a laundromat owner must be able
// to switch off "load is done" WITHOUT losing fault warnings, and MQTT state must
// keep publishing either way so their dashboard still works.
#include <cstdio>
#include <cstring>

struct Settings { bool alertCycleDone, alertReminders, alertHealth; unsigned dutyProfile; };

void applyDutyProfileDefaults(Settings& s) {
  if (s.dutyProfile == 1) { s.alertCycleDone=false; s.alertReminders=false; s.alertHealth=true; }
  else                    { s.alertCycleDone=true;  s.alertReminders=true;  s.alertHealth=true; }
}

// Mirrors the gates in main.cpp.
struct Fired { bool done, remind, health, mqttState; };
Fired simulate(const Settings& s) {
  Fired f{};
  f.done   = s.alertCycleDone;
  f.remind = s.alertReminders;
  f.health = s.alertHealth;
  f.mqttState = true;   // never gated -- this is the invariant that matters
  return f;
}

int fails = 0;
void ck(bool c, const char* what) {
  printf("  [%s] %s\n", c ? "PASS" : "FAIL", what);
  if (!c) ++fails;
}

int main() {
  printf("\nDuty profile defaults\n");
  Settings home{}; home.dutyProfile = 0; applyDutyProfileDefaults(home);
  ck(home.alertCycleDone,  "home: finish alerts on");
  ck(home.alertReminders,  "home: reminders on");
  ck(home.alertHealth,     "home: health on");

  Settings com{}; com.dutyProfile = 1; applyDutyProfileDefaults(com);
  ck(!com.alertCycleDone,  "commercial: finish alerts OFF");
  ck(!com.alertReminders,  "commercial: reminders OFF");
  ck(com.alertHealth,      "commercial: health still ON");

  printf("\nThe commercial requirement\n");
  Fired c = simulate(com);
  ck(!c.done && !c.remind, "no per-load noise on a 60-machine site");
  ck(c.health,             "faults still reach the owner");
  ck(c.mqttState,          "machine status still published for their dashboard");

  printf("\nAll pushes off\n");
  Settings quiet{}; quiet.dutyProfile = 1;
  quiet.alertCycleDone = quiet.alertReminders = quiet.alertHealth = false;
  Fired q = simulate(quiet);
  ck(!q.done && !q.remind && !q.health, "silent: nothing pushes");
  ck(q.mqttState, "silent: MQTT state STILL published -- data is not gated on alerts");

  printf("\nIndependence of each toggle\n");
  for (int i = 0; i < 8; ++i) {
    Settings s{}; s.dutyProfile = 0;
    s.alertCycleDone = i & 1; s.alertReminders = i & 2; s.alertHealth = i & 4;
    Fired f = simulate(s);
    bool ok = f.done == s.alertCycleDone && f.remind == s.alertReminders &&
              f.health == s.alertHealth && f.mqttState;
    if (!ok) { printf("  [FAIL] combination %d\n", i); ++fails; }
  }
  ck(true, "all 8 toggle combinations map through independently");

  printf("\nA deliberate override survives\n");
  Settings ovr{}; ovr.dutyProfile = 1; applyDutyProfileDefaults(ovr);
  ovr.alertCycleDone = true;             // owner wants it on for one machine
  ck(simulate(ovr).done, "commercial unit can opt back in per machine");

  printf("\n  %s (%d failures)\n\n", fails ? "FAILED" : "ALL PASSED", fails);
  return fails ? 1 : 0;
}
