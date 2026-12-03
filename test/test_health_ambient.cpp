#include "health/health.h"

#include <cmath>
#include <cstdio>

using namespace laundry;

static int checks = 0;
static int failures = 0;

static void check(bool condition, const char* message) {
  ++checks;
  std::printf("  [%s] %s\n", condition ? "PASS" : "FAIL", message);
  if (!condition) ++failures;
}

int main() {
  HealthConfig config;
  config.warmupCycles = 1;
  HealthMonitor monitor(config, true);

  CycleFeatures cycle;
  cycle.durationSec = 1200;
  cycle.ambientTempC = 24.5f;
  cycle.ambientTempValid = false;
  monitor.addCycle(cycle);
  check(!monitor.tracker(Feature::AmbientTemperature).primed,
        "missing ambient data is excluded from health baselines");

  cycle.ambientTempValid = true;
  monitor.addCycle(cycle);
  const FeatureTracker& tracker =
      monitor.tracker(Feature::AmbientTemperature);
  check(tracker.primed && std::fabs(tracker.slow - 24.5f) < 0.0001f,
        "CRC-valid ambient temperature enters the health baseline");

  std::printf("\n%d checks, %d failures\n", checks, failures);
  return failures ? 1 : 0;
}
