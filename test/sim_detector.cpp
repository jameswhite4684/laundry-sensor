// sim_detector.cpp - Offline validation of the cycle detector.
//
// Build and run on any PC, no hardware required:
//   g++ -std=c++17 -O2 -I../src sim_detector.cpp -o sim && ./sim
//
// Generates synthetic accelerometer traces that mimic real washer and dryer
// behaviour (including the mid-cycle lulls that break naive detectors) and
// asserts the detector reports exactly one start and one finish per load.

#include "sensing/detector.h"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

using laundry::Config;
using laundry::Detector;
using laundry::Event;

// ---------------------------------------------------------------------------
// Deterministic PRNG so results are reproducible run to run.
// ---------------------------------------------------------------------------
struct Rng {
  uint64_t s = 0x9E3779B97F4A7C15ull;
  uint32_t next() {
    s ^= s << 13;
    s ^= s >> 7;
    s ^= s << 17;
    return static_cast<uint32_t>(s >> 32);
  }
  float uniform() { return static_cast<float>(next()) / 4294967296.0f; }
  // Box-Muller, good enough for sensor noise.
  float gauss() {
    float u1 = uniform();
    if (u1 < 1e-7f) u1 = 1e-7f;
    const float u2 = uniform();
    return std::sqrt(-2.0f * std::log(u1)) *
           std::cos(6.2831853f * u2);
  }
};

// A stretch of the timeline with a given vibration amplitude (m/s^2).
struct Segment {
  const char* label;
  uint32_t seconds;
  float amplitude;  // 0 == machine still
};

struct Trace {
  std::string name;
  std::vector<Segment> segments;
  float idleNoise = 0.02f;  // LIS3DH high-res noise floor, roughly
};

struct Result {
  int starts = 0;
  int finishes = 0;
  std::vector<uint32_t> finishTimes;   // seconds into the trace
  std::vector<uint32_t> durations;     // reported cycle length, seconds
  float maxRms = 0.0f;
  int naiveFinishes = 0;               // for comparison, see below
  uint32_t longestQuietSec = 0;        // longest below-threshold stretch while
                                       // the machine was actually running
};

// A deliberately naive detector: "quiet for 60 seconds means done". This is
// roughly what a fixed-sensitivity off-the-shelf vibration sensor plus a simple
// hub automation does. Included to quantify the false-alert rate we avoid.
struct NaiveDetector {
  float threshold;
  uint32_t quietNeeded = 60;
  bool running = false;
  uint32_t quiet = 0;
  int finishes = 0;
  void window(float rms) {
    if (rms > threshold) {
      running = true;
      quiet = 0;
    } else if (running) {
      if (++quiet >= quietNeeded) {
        ++finishes;
        running = false;
        quiet = 0;
      }
    }
  }
};

Result runTrace(const Trace& trace, const Config& cfg, bool verbose) {
  Detector det(cfg);
  Rng rng;
  Result res;

  // The naive detector needs a threshold; give it the same fixed one so the
  // comparison isolates the timing logic rather than the sensitivity.
  NaiveDetector naive{cfg.runThreshold > 0.0f ? cfg.runThreshold : 0.10f};

  const int hz = 50;
  const uint32_t dtMs = 1000 / hz;
  uint32_t nowMs = 0;
  uint32_t elapsedSec = 0;

  // Measures the longest below-threshold stretch that is later followed by more
  // vibration -- i.e. a mid-cycle lull rather than the true end of the load.
  // quietConfirmSec must exceed this or the detector will fire early.
  uint32_t quietRun = 0;
  bool seenActivity = false;

  for (const Segment& seg : trace.segments) {
    for (uint32_t s = 0; s < seg.seconds; ++s) {
      for (int i = 0; i < hz; ++i) {
        const float t = static_cast<float>(nowMs) / 1000.0f;
        const float a = seg.amplitude;
        // Multi-axis pseudo-periodic motion plus sensor noise. Gravity on Z.
        const float x = a * 0.7f * std::sin(6.2831853f * 7.3f * t + 1.0f) +
                        trace.idleNoise * rng.gauss();
        const float y = a * 0.5f * std::cos(6.2831853f * 5.1f * t) +
                        trace.idleNoise * rng.gauss();
        const float z = 9.81f + a * std::sin(6.2831853f * 11.7f * t) +
                        trace.idleNoise * rng.gauss();

        const laundry::Update u = det.addSample(x, y, z, nowMs);
        nowMs += dtMs;

        if (!u.windowReady) continue;

        if (u.rms > res.maxRms) res.maxRms = u.rms;
        naive.window(u.rms);

        if (u.rms > u.threshold) {
          if (seenActivity && quietRun > res.longestQuietSec) {
            res.longestQuietSec = quietRun;
          }
          seenActivity = true;
          quietRun = 0;
        } else if (seenActivity) {
          ++quietRun;
        }

        if (u.event == Event::CycleStarted) {
          ++res.starts;
          if (verbose) {
            std::printf("      t=%5us  START            (rms %.3f, thr %.3f)\n",
                        elapsedSec, u.rms, u.threshold);
          }
        } else if (u.event == Event::CycleFinished) {
          ++res.finishes;
          res.finishTimes.push_back(elapsedSec);
          res.durations.push_back(u.cycleDurationSec);
          if (verbose) {
            std::printf("      t=%5us  FINISH           (active %us, peak rms %.2f)\n",
                        elapsedSec, u.cycleDurationSec, u.cyclePeakRms);
          }
        }
      }
      ++elapsedSec;
    }
  }

  res.naiveFinishes = naive.finishes;
  return res;
}

// ---------------------------------------------------------------------------
// Test harness
// ---------------------------------------------------------------------------
int failures = 0;

void check(bool ok, const std::string& what) {
  std::printf("      [%s] %s\n", ok ? "PASS" : "FAIL", what.c_str());
  if (!ok) ++failures;
}

int main() {
  std::printf("\n");

  // -------------------------------------------------------------------------
  // 1. Top-load washer. Note the 180s soak and the 150s pause before the
  //    final spin: these are where naive detectors fire early.
  // -------------------------------------------------------------------------
  {
    Trace t;
    t.name = "Top-load washer, normal cycle";
    t.segments = {
        {"off",           120, 0.00f},
        {"fill",          240, 0.04f},  // water only, barely registers
        {"agitate",       480, 0.45f},
        {"soak (still)",  180, 0.02f},  // <-- trap for naive detectors
        {"agitate",       300, 0.45f},
        {"drain",          60, 0.10f},
        {"spin",          360, 1.60f},
        {"pause",         150, 0.02f},  // <-- second trap
        {"rinse fill",    120, 0.04f},
        {"rinse agitate", 240, 0.40f},
        {"drain",          60, 0.10f},
        {"final spin",    420, 1.80f},
        {"done, sitting", 900, 0.00f},
    };
    std::printf("  %s\n", t.name.c_str());
    Result r = runTrace(t, laundry::washerPreset(), true);
    check(r.starts == 1, "exactly one cycle start (got " + std::to_string(r.starts) + ")");
    check(r.finishes == 1, "exactly one cycle finish (got " + std::to_string(r.finishes) + ")");
    if (r.finishes == 1) {
      // Final spin ends at t = 2730s. Finish is reported quietConfirmSec later.
      const uint32_t expected = 2730 + 300;
      const long drift = static_cast<long>(r.finishTimes[0]) - static_cast<long>(expected);
      check(std::abs(drift) <= 5,
            "finish reported ~5min after final spin (drift " + std::to_string(drift) + "s)");
      check(r.durations[0] > 2000 && r.durations[0] < 2800,
            "reported duration plausible (" + std::to_string(r.durations[0]) + "s)");
    }
    std::printf("      longest mid-cycle lull: %us  (quietConfirmSec must exceed this)\n",
                r.longestQuietSec);
    std::printf("      naive 60s-quiet detector would have fired %d times\n",
                r.naiveFinishes);
    check(r.naiveFinishes > 1, "naive detector demonstrably false-fires");
    check(laundry::washerPreset().quietConfirmSec > r.longestQuietSec,
          "washer preset quiet window clears the longest lull");
    std::printf("\n");
  }

  // -------------------------------------------------------------------------
  // 2. Electric dryer. Continuous tumble, brief cooldown at the end.
  // -------------------------------------------------------------------------
  {
    Trace t;
    t.name = "Electric dryer, timed dry";
    t.segments = {
        {"off",            120, 0.00f},
        {"tumble",        1800, 0.55f},
        {"cooldown",       240, 0.35f},
        {"done, sitting",  900, 0.00f},
    };
    std::printf("  %s\n", t.name.c_str());
    Result r = runTrace(t, laundry::dryerPreset(), true);
    check(r.starts == 1, "exactly one cycle start (got " + std::to_string(r.starts) + ")");
    check(r.finishes == 1, "exactly one cycle finish (got " + std::to_string(r.finishes) + ")");
    std::printf("\n");
  }

  // -------------------------------------------------------------------------
  // 3. Someone slams the lid / leans on the machine. Must not report anything.
  // -------------------------------------------------------------------------
  {
    Trace t;
    t.name = "Bumps and slams, machine never runs";
    t.segments = {
        {"off",     120, 0.00f},
        {"slam",      4, 2.50f},
        {"off",     200, 0.00f},
        {"lean",      8, 0.60f},
        {"off",     300, 0.00f},
        {"slam",      3, 3.00f},
        {"off",     600, 0.00f},
    };
    std::printf("  %s\n", t.name.c_str());
    Result r = runTrace(t, laundry::washerPreset(), true);
    check(r.starts == 0, "no cycle start (got " + std::to_string(r.starts) + ")");
    check(r.finishes == 0, "no cycle finish (got " + std::to_string(r.finishes) + ")");
    std::printf("\n");
  }

  // -------------------------------------------------------------------------
  // 4. Noisy room: elevated background from a furnace or neighbouring machine
  //    sitting just under the default fixed threshold. The adaptive noise
  //    floor should raise the bar rather than treating it as a running cycle.
  // -------------------------------------------------------------------------
  {
    Trace t;
    t.name = "Noisy room (high background), then a real cycle";
    t.idleNoise = 0.11f;  // above the 0.12 washer threshold at times
    t.segments = {
        {"background",     600, 0.00f},
        {"tumble",        1500, 0.70f},
        {"done, sitting",  900, 0.00f},
    };
    std::printf("  %s\n", t.name.c_str());
    Result r = runTrace(t, laundry::dryerPreset(), true);
    check(r.starts == 1, "exactly one cycle start (got " + std::to_string(r.starts) + ")");
    check(r.finishes == 1, "exactly one cycle finish (got " + std::to_string(r.finishes) + ")");
    std::printf("\n");
  }

  // -------------------------------------------------------------------------
  // 5. Two loads back to back. Must report two distinct cycles.
  // -------------------------------------------------------------------------
  {
    Trace t;
    t.name = "Two dryer loads back to back";
    t.segments = {
        {"off",            120, 0.00f},
        {"tumble",        1500, 0.55f},
        {"unload",         420, 0.00f},
        {"tumble",        1500, 0.55f},
        {"done, sitting",  900, 0.00f},
    };
    std::printf("  %s\n", t.name.c_str());
    Result r = runTrace(t, laundry::dryerPreset(), true);
    check(r.starts == 2, "two cycle starts (got " + std::to_string(r.starts) + ")");
    check(r.finishes == 2, "two cycle finishes (got " + std::to_string(r.finishes) + ")");
    std::printf("\n");
  }

  // -------------------------------------------------------------------------
  // 6. Sensitivity sweep: how does the washer trace behave as the quiet
  //    confirmation window changes? Shows why 300s is the right default.
  // -------------------------------------------------------------------------
  {
    Trace t;
    t.name = "Top-load washer, normal cycle";
    t.segments = {
        {"off",           120, 0.00f},
        {"fill",          240, 0.04f},
        {"agitate",       480, 0.45f},
        {"soak (still)",  180, 0.02f},
        {"agitate",       300, 0.45f},
        {"drain",          60, 0.10f},
        {"spin",          360, 1.60f},
        {"pause",         150, 0.02f},
        {"rinse fill",    120, 0.04f},
        {"rinse agitate", 240, 0.40f},
        {"drain",          60, 0.10f},
        {"final spin",    420, 1.80f},
        {"done, sitting", 900, 0.00f},
    };
    std::printf("  Quiet-window sensitivity sweep (washer trace)\n");
    std::printf("      %-14s %-10s %s\n", "quiet window", "finishes", "verdict");
    bool sweepOk = true;
    for (uint32_t q : {30u, 60u, 120u, 180u, 240u, 270u, 300u, 360u, 420u}) {
      Config c = laundry::washerPreset();
      c.quietConfirmSec = q;
      Result r = runTrace(t, c, false);
      const bool ok = (r.finishes == 1);
      std::printf("      %-14u %-10d %s\n", q, r.finishes,
                  ok ? "correct" : "FALSE ALERTS");
      // 300s is the documented washer default; everything at or above it must
      // be correct. Below that, false alerts are expected and are the point.
      if (q >= 300 && !ok) sweepOk = false;
    }
    check(sweepOk, "windows >= 300s all report exactly one finish");
    std::printf("\n");
  }

  // -------------------------------------------------------------------------
  // 7. Battery mode: the sensor sleeps between samples instead of running
  //    continuously. Waking every N seconds and sampling briefly must produce
  //    the SAME cycle count as sampling continuously, with latency degrading
  //    gracefully rather than the detector falling over.
  // -------------------------------------------------------------------------
  {
    Trace t;
    t.name = "Duty-cycled sampling (battery mode)";
    t.segments = {
        {"off",           120, 0.00f},
        {"fill",          240, 0.04f},
        {"agitate",       480, 0.45f},
        {"soak (still)",  180, 0.02f},
        {"agitate",       300, 0.45f},
        {"drain",          60, 0.10f},
        {"spin",          360, 1.60f},
        {"pause",         150, 0.02f},
        {"rinse fill",    120, 0.04f},
        {"rinse agitate", 240, 0.40f},
        {"drain",          60, 0.10f},
        {"final spin",    420, 1.80f},
        {"done, sitting", 900, 0.00f},
    };

    std::printf("  %s\n", t.name.c_str());
    std::printf("      Same washer trace, sampled at different wake intervals.\n");
    std::printf("      %-12s %-9s %-10s %s\n", "wake every", "finishes",
                "latency", "verdict");

    Config baseCfg = laundry::washerPreset();
    baseCfg.quietConfirmSec = 360;         // per the sweep above
    baseCfg.maxStartCreditSec = 15;        // battery mode: cap start credit

    // Reference: continuous 1 Hz sampling.
    Result ref = runTrace(t, baseCfg, false);
    const uint32_t refFinish = ref.finishTimes.empty() ? 0 : ref.finishTimes[0];

    bool dutyOk = true;
    for (uint32_t interval : {1u, 5u, 15u, 30u, 60u, 120u, 300u}) {
      // Rebuild the per-second RMS series, then feed the detector only every
      // `interval` seconds, telling it each window covers `interval` seconds.
      Detector det(baseCfg);
      Rng rng2;
      int finishes = 0, starts = 0;
      uint32_t finishAt = 0;
      uint32_t elapsed = 0;
      float sumSq = 0.0f;
      int n = 0;
      float gravity = 9.81f;
      bool gravityPrimed = false;

      for (const Segment& seg : t.segments) {
        for (uint32_t s = 0; s < seg.seconds; ++s) {
          for (int i = 0; i < 50; ++i) {
            const float tt = (elapsed * 50 + i) / 50.0f;
            const float a = seg.amplitude;
            const float x = a * 0.7f * std::sin(6.2831853f * 7.3f * tt + 1.0f) +
                            t.idleNoise * rng2.gauss();
            const float y = a * 0.5f * std::cos(6.2831853f * 5.1f * tt) +
                            t.idleNoise * rng2.gauss();
            const float z = 9.81f + a * std::sin(6.2831853f * 11.7f * tt) +
                            t.idleNoise * rng2.gauss();
            const float mag = std::sqrt(x * x + y * y + z * z);
            if (!gravityPrimed) { gravity = mag; gravityPrimed = true; }
            gravity += 0.002f * (mag - gravity);
            const float dev = mag - gravity;
            sumSq += dev * dev;
            ++n;
          }
          ++elapsed;

          if (elapsed % interval != 0) continue;

          const float rms = std::sqrt(sumSq / n);
          sumSq = 0.0f;
          n = 0;

          const laundry::Update u =
              det.processWindow(rms, elapsed * 1000u, interval);
          if (u.event == Event::CycleStarted) ++starts;
          if (u.event == Event::CycleFinished) {
            ++finishes;
            if (finishAt == 0) finishAt = elapsed;
          }
        }
      }

      const bool ok = (finishes == 1 && starts == 1);
      if (!ok) dutyOk = false;
      char lat[32];
      if (finishAt && refFinish) {
        std::snprintf(lat, sizeof(lat), "%+ds", (int)finishAt - (int)refFinish);
      } else {
        std::snprintf(lat, sizeof(lat), "n/a");
      }
      std::printf("      %-12u %-9d %-10s %s\n", interval, finishes, lat,
                  ok ? "correct" : "WRONG");
    }
    check(dutyOk, "duty-cycled sampling matches continuous at every interval");
    std::printf("      (latency is relative to continuous sampling)\n");
    std::printf("\n");

    // Somebody loads the machine: two thumps a couple of minutes apart, then
    // they walk away without starting it. At a 120 s idle interval those land
    // in two consecutive windows. Uncapped, each is credited as 120 seconds of
    // running, which clears the 60 s start confirmation outright and reports a
    // cycle that never happened. Capping the credit forces the vibration to
    // persist across four wakes before it counts.
    std::printf("      Loading thumps at a 120s idle interval (no cycle run):\n");
    struct { const char* label; uint32_t cap; } caps[] = {
        {"no cap (naive)", 0}, {"capped at 15s", 15}};
    bool capOk = false, naiveFailed = false;
    for (const auto& cse : caps) {
      Config c = laundry::washerPreset();
      c.maxStartCreditSec = cse.cap;
      Detector det(c);
      int starts = 0;
      for (int w = 0; w < 80; ++w) {
        const float rms = (w == 40 || w == 41) ? 2.5f : 0.02f;
        const laundry::Update up = det.processWindow(rms, (w + 1) * 120000u, 120);
        if (up.event == Event::CycleStarted) ++starts;
      }
      std::printf("      %-18s starts = %d  %s\n", cse.label, starts,
                  starts == 0 ? "correct" : "FALSE START");
      if (cse.cap == 0 && starts > 0) naiveFailed = true;
      if (cse.cap == 15 && starts == 0) capOk = true;
    }
    check(naiveFailed, "uncapped credit demonstrably false-starts");
    check(capOk, "start-credit cap rejects it");
    std::printf("\n");
  }

  std::printf("  %s (%d failure%s)\n\n",
              failures == 0 ? "ALL TESTS PASSED" : "TESTS FAILED",
              failures, failures == 1 ? "" : "s");
  return failures == 0 ? 0 : 1;
}
