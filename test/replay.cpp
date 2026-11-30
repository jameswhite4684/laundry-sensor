// replay.cpp - Tune the detector against a REAL recorded load.
//
// Flash with CALIBRATION_MODE 1, capture the serial output of one full load to
// a file, then replay it here to find the right thresholds. Beats guessing, and
// beats waiting three days to test three settings.
//
// Build:
//   g++ -std=c++17 -O2 -I../src replay.cpp -o replay
//
// Usage:
//   ./replay dryer-load-1.csv           # assumes the file contains 1 cycle
//   ./replay washer-load-1.csv 1
//   ./replay two-loads.csv 2
//
// Capture the CSV with (Linux/macOS):
//   pio device monitor --quiet > dryer-load-1.csv
// or on Windows PowerShell:
//   pio device monitor --quiet | Tee-Object dryer-load-1.csv

#include "sensing/detector.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

using laundry::Config;
using laundry::Detector;
using laundry::Event;

// ---------------------------------------------------------------------------
// Parse the calibration CSV: millis,rms,threshold,noise_floor,state
// Tolerates boot banners and any other non-data lines.
// ---------------------------------------------------------------------------
static std::vector<float> loadRms(const char* path) {
  std::vector<float> out;
  FILE* f = std::fopen(path, "r");
  if (!f) {
    std::fprintf(stderr, "cannot open %s\n", path);
    std::exit(2);
  }
  char line[512];
  while (std::fgets(line, sizeof(line), f)) {
    // Field 1 must be an integer (millis), field 2 a float (rms).
    char* p = line;
    while (*p == ' ' || *p == '\t') ++p;
    if (*p < '0' || *p > '9') continue;  // header, banner, log line
    char* comma = std::strchr(p, ',');
    if (!comma) continue;
    char* endp = nullptr;
    const float rms = std::strtof(comma + 1, &endp);
    if (endp == comma + 1) continue;  // second field not numeric
    out.push_back(rms);
  }
  std::fclose(f);
  return out;
}

static float quantile(std::vector<float> v, float q) {
  if (v.empty()) return 0.0f;
  std::sort(v.begin(), v.end());
  size_t i = static_cast<size_t>(q * (v.size() - 1));
  return v[i];
}

struct RunResult {
  int starts = 0;
  int finishes = 0;
  uint32_t longestLull = 0;
  std::vector<uint32_t> durations;
};

static RunResult run(const std::vector<float>& rms, float threshold,
                     uint32_t quietSec, uint32_t startSec, uint32_t minCycleSec) {
  Config cfg;
  cfg.runThreshold = threshold;
  cfg.noiseMultiplier = 0.0f;  // disable adaptation so we test this threshold
  cfg.quietConfirmSec = quietSec;
  cfg.startConfirmSec = startSec;
  cfg.minCycleSec = minCycleSec;
  cfg.settleSec = 5;

  Detector det(cfg);
  RunResult r;
  uint32_t lull = 0;
  bool seenActivity = false;

  for (size_t i = 0; i < rms.size(); ++i) {
    const laundry::Update u =
        det.processWindow(rms[i], static_cast<uint32_t>(i) * 1000u);
    if (u.event == Event::CycleStarted) ++r.starts;
    if (u.event == Event::CycleFinished) {
      ++r.finishes;
      r.durations.push_back(u.cycleDurationSec);
    }
    if (rms[i] > threshold) {
      if (seenActivity && lull > r.longestLull) r.longestLull = lull;
      seenActivity = true;
      lull = 0;
    } else if (seenActivity) {
      ++lull;
    }
  }
  return r;
}

int main(int argc, char** argv) {
  if (argc < 2) {
    std::printf("usage: %s <calibration.csv> [expected_cycles]\n", argv[0]);
    return 1;
  }
  const int expected = (argc >= 3) ? std::atoi(argv[2]) : 1;

  const std::vector<float> rms = loadRms(argv[1]);
  if (rms.size() < 120) {
    std::fprintf(stderr,
                 "only %zu usable windows parsed -- is this a calibration CSV "
                 "captured with CALIBRATION_MODE 1?\n",
                 rms.size());
    return 2;
  }

  const float p05 = quantile(rms, 0.05f);
  const float p50 = quantile(rms, 0.50f);
  const float p95 = quantile(rms, 0.95f);
  const float peak = *std::max_element(rms.begin(), rms.end());

  std::printf("\n  Recording: %s\n", argv[1]);
  std::printf("  %zu windows (%.1f minutes), expecting %d cycle%s\n\n",
              rms.size(), rms.size() / 60.0, expected,
              expected == 1 ? "" : "s");
  std::printf("  Vibration distribution (m/s^2 RMS)\n");
  std::printf("    noise floor (p05) %8.4f\n", p05);
  std::printf("    median      (p50) %8.4f\n", p50);
  std::printf("    busy        (p95) %8.4f\n", p95);
  std::printf("    peak              %8.4f\n\n", peak);

  if (peak < p05 * 3.0f) {
    std::printf("  WARNING: peak is barely above the noise floor. The sensor is\n");
    std::printf("  probably mounted somewhere that does not move, or the machine\n");
    std::printf("  never ran during this recording. Try a side panel.\n\n");
  }

  // Threshold candidates as multiples of the measured noise floor.
  std::vector<std::pair<std::string, float>> cands;
  for (float m : {2.0f, 3.0f, 4.0f, 6.0f, 8.0f, 12.0f}) {
    char label[32];
    std::snprintf(label, sizeof(label), "%.0fx noise", m);
    cands.emplace_back(label, p05 * m);
  }

  const uint32_t quiets[] = {60, 120, 180, 240, 300, 360, 420, 480};

  std::printf("  Cycles detected per (threshold x quiet window). Want exactly %d.\n\n",
              expected);
  std::printf("    %-11s %-9s %-8s", "threshold", "value", "lull");
  for (uint32_t q : quiets) std::printf("%6u", q);
  std::printf("\n");
  std::printf("    %s\n", std::string(11 + 9 + 8 + 6 * 8, '-').c_str());

  for (const auto& c : cands) {
    const RunResult probe = run(rms, c.second, 300, 45, 120);
    std::printf("    %-11s %-9.4f %-8u", c.first.c_str(), c.second,
                probe.longestLull);
    for (uint32_t q : quiets) {
      const RunResult r = run(rms, c.second, q, 45, 120);
      std::printf("%6d", r.finishes);
    }
    std::printf("\n");
  }
  std::printf("\n");

  // Pick a threshold in preference order rather than taking the lowest one
  // that happens to work. 4x the noise floor is the robust default: low enough
  // to catch a gentle cycle, high enough that sensor noise and a passing truck
  // cannot cross it. Only fall back to tighter or looser values if 4x fails on
  // this particular machine.
  float bestThreshold = 0.0f;
  uint32_t bestQuiet = 0;
  uint32_t bestLull = 0;

  for (float m : {4.0f, 6.0f, 3.0f, 8.0f, 2.0f, 12.0f}) {
    const float threshold = p05 * m;
    const RunResult probe = run(rms, threshold, 300, 45, 120);
    for (uint32_t q : quiets) {
      const RunResult r = run(rms, threshold, q, 45, 120);
      if (r.finishes == expected && r.starts == expected) {
        bestThreshold = threshold;
        bestQuiet = q;
        bestLull = probe.longestLull;
        break;
      }
    }
    if (bestQuiet != 0) break;
  }

  if (bestQuiet == 0) {
    std::printf("  No combination produced exactly %d cycle(s).\n", expected);
    std::printf("  Most likely causes:\n");
    std::printf("    - the recording is cut off before the machine went quiet\n");
    std::printf("      for the full quiet window (record 10 min past the end)\n");
    std::printf("    - the sensor is mounted somewhere that barely moves\n");
    std::printf("    - expected_cycles argument is wrong\n\n");
    return 1;
  }

  // Add margin over the observed lull, since the next load will differ.
  uint32_t recQuiet = bestLull + 90;
  recQuiet = ((recQuiet + 29) / 30) * 30;  // round up to 30s
  if (recQuiet < bestQuiet) recQuiet = bestQuiet;

  const RunResult check = run(rms, bestThreshold, recQuiet, 45, 120);

  std::printf("  Recommended settings for config.h\n\n");
  std::printf("    #define OVERRIDE_RUN_THRESHOLD %.3ff\n", bestThreshold);
  std::printf("    #define OVERRIDE_QUIET_SECONDS %u\n\n", recQuiet);
  std::printf("  Longest mid-cycle lull observed: %us\n", bestLull);
  std::printf("  Recommendation adds %us of margin on top of that.\n",
              recQuiet - bestLull);
  std::printf("  Verified: %d start(s), %d finish(es)", check.starts,
              check.finishes);
  if (!check.durations.empty()) {
    std::printf(", cycle length %u min", (check.durations[0] + 30) / 60);
  }
  std::printf("\n");
  std::printf("  Expect alerts about %.1f minutes after the machine stops.\n",
              recQuiet / 60.0);
  std::printf("  Threshold is %.1fx the measured noise floor.\n",
              bestThreshold / (p05 > 0.0f ? p05 : 1.0f));
  if (recQuiet > 480) {
    std::printf("\n  NOTE: this machine has unusually long mid-cycle lulls, so\n");
    std::printf("  alerts will lag by over 8 minutes. Consider mounting the\n");
    std::printf("  sensor lower on the chassis where water movement registers.\n");
  }
  std::printf("\n  Re-run with a second recording to confirm these settings\n");
  std::printf("  generalise before trusting them.\n\n");

  return (check.finishes == expected) ? 0 : 1;
}
