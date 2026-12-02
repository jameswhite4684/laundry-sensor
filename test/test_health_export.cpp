#include "health/datalog.h"

#include <cmath>
#include <cstdio>

using namespace laundry;

int fails = 0;

void check(bool condition, const char* message) {
  std::printf("  [%s] %s\n", condition ? "PASS" : "FAIL", message);
  if (!condition) ++fails;
}

bool near(float actual, float expected) {
  return std::fabs(actual - expected) < 0.0001f;
}

int main() {
  CycleRecord record{};
  applyHealthFeatures(record, 0.84f, true, 3.2f, 1.8f, 0.42f, 106.6f);

  check(near(record.meanRms, 0.84f), "burst cycle exports carried mean RMS");
  check((record.flags & DL_FLAG_SPECTRAL_VALID) != 0,
        "burst cycle marks spectral values valid");
  check(near(record.crest, 3.2f) && near(record.kurtosis, 1.8f) &&
            near(record.highBand, 0.42f) && near(record.centroid, 106.6f),
        "burst cycle exports all spectral features");

  applyHealthFeatures(record, 0.31f, false, 0.0f, 0.0f, 0.0f, 0.0f);
  check(near(record.meanRms, 0.31f),
        "no-burst cycle preserves independently measured mean RMS");
  check((record.flags & DL_FLAG_SPECTRAL_VALID) == 0,
        "no-burst cycle clears spectral validity");
  check(near(record.crest, 0.0f) && near(record.kurtosis, 0.0f) &&
            near(record.highBand, 0.0f) && near(record.centroid, 0.0f),
        "no-burst cycle clears spectral columns");

  std::printf("\n  %s (%d failures)\n\n", fails ? "FAILED" : "ALL PASSED",
              fails);
  return fails ? 1 : 0;
}
