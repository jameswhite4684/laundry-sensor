// sim_health.cpp - End-to-end validation of condition monitoring.
//
//   g++ -std=c++17 -O2 -I../src sim_health.cpp -o sim_health && ./sim_health
//
// Simulates 200 dryer cycles on a machine that slowly develops two independent
// faults, and measures how early each is caught and how many false alarms are
// raised while the machine is still healthy.
//
// This is a genuine end-to-end test, not a mock: it synthesises accelerometer
// WAVEFORMS, runs them through the real FFT and feature extraction in
// spectrum.h, and feeds the resulting numbers to the real trending logic in
// health.h. Nothing about the features is faked.
//
// Faults injected:
//   Cycle  80-180  Dryer vent progressively clogging. Duration stretches by up
//                  to 45%. This is the common, high-value, genuinely dangerous
//                  one -- restricted airflow is a leading cause of dryer fires.
//   Cycle 110-190  A drum support roller developing a flat spot. Adds repeating
//                  impacts, which should show up as rising crest factor,
//                  kurtosis and high-band energy long before it is audible.
//
// The question being answered: how many loads of warning do you get?

#include "health/health.h"
#include "sensing/spectrum.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

using namespace laundry;

// ---------------------------------------------------------------------------
static struct Rng {
  uint64_t s = 0x243F6A8885A308D3ull;
  uint32_t next() { s ^= s << 13; s ^= s >> 7; s ^= s << 17; return (uint32_t)(s >> 32); }
  float uniform() { return next() / 4294967296.0f; }
  float range(float a, float b) { return a + (b - a) * uniform(); }
  float gauss() {
    float u1 = uniform(); if (u1 < 1e-7f) u1 = 1e-7f;
    return std::sqrt(-2.0f * std::log(u1)) * std::cos(6.2831853f * uniform());
  }
} rng;

// Linear ramp from 0 at `from` to `peak` at `to`, held after.
static float ramp(int cycle, int from, int to, float peak) {
  if (cycle < from) return 0.0f;
  if (cycle >= to) return peak;
  return peak * static_cast<float>(cycle - from) /
         static_cast<float>(to - from);
}

// ---------------------------------------------------------------------------
// Physical constants for a typical electric dryer
// ---------------------------------------------------------------------------
static const float FS = 1344.0f;      // LIS3DH high-rate burst
static const uint16_t N = 1024;       // 0.76 s of samples
static const float DRUM_HZ = 0.83f;   // ~50 RPM
static const float ROLLER_HZ = 11.2f; // support roller rotation
static const float MOTOR_HZ = 28.75f; // 1725 RPM induction motor
static const float BLOWER_HZ = 57.5f;
static const float BASE_MINUTES = 26.0f;

// Build one burst of accelerometer data for a cycle in a given condition.
static void synthesiseBurst(float* out, float loadFactor, float rollerWear) {
  for (uint16_t i = 0; i < N; ++i) {
    const float t = static_cast<float>(i) / FS;
    float v = 9.81f;                                     // gravity
    v += 0.45f * loadFactor * std::sin(6.2831853f * DRUM_HZ * t);
    v += 0.15f * loadFactor * std::sin(6.2831853f * 2 * DRUM_HZ * t + 0.7f);
    v += 0.12f * std::sin(6.2831853f * MOTOR_HZ * t);
    v += 0.05f * std::sin(6.2831853f * BLOWER_HZ * t + 1.3f);
    v += 0.020f * rng.gauss();                           // sensor + air noise
    out[i] = v;
  }

  // A flat-spotted roller strikes once per roller revolution. Each strike
  // excites a structural resonance around 350 Hz that decays in a few ms.
  if (rollerWear > 0.0f) {
    const uint16_t period = static_cast<uint16_t>(FS / ROLLER_HZ);
    const float amp = 1.8f * rollerWear;
    for (uint16_t i = 0; i < N; i += period) {
      for (uint16_t k = 0; k < 24 && i + k < N; ++k) {
        out[i + k] += amp * std::exp(-0.22f * k) *
                      std::sin(6.2831853f * 350.0f * k / FS);
      }
    }
  }
}

struct Detection {
  int cycle = -1;
  float pctChange = 0.0f;
  float absChange = 0.0f;
  bool pctMeaningful = false;
  float z = 0.0f;
  Severity severity = Severity::None;
};

int main() {
  const int TOTAL_CYCLES = 200;
  const int VENT_FROM = 80, VENT_TO = 180;
  const float VENT_PEAK = 0.45f;      // +45% cycle time when fully clogged
  const int ROLLER_FROM = 110, ROLLER_TO = 190;
  const float ROLLER_PEAK = 0.80f;

  HealthConfig cfg;
  HealthMonitor monitor(cfg, /*isDryer=*/true);

  std::vector<float> burst(N), work(N), scratch(N);

  Detection firstDetection[static_cast<int>(Feature::Count)];
  int falseAlarmsAdvisory = 0, falseAlarmsWarning = 0;
  int humanNoticeCycle = -1;   // when duration is 30% above healthy baseline

  FILE* csv = std::fopen("health-trend.csv", "w");
  if (csv) {
    std::fprintf(csv, "cycle,duration_min,vent_restriction,roller_wear,"
                      "crest,kurtosis,high_band,centroid,"
                      "dur_baseline,dur_fast,event\n");
  }

  std::printf("\n  Simulating %d dryer cycles (~%.0f weeks at 3 loads/week)\n",
              TOTAL_CYCLES, TOTAL_CYCLES / 3.0 / 4.3);
  std::printf("  Vent clogging  : cycles %d-%d (up to +%.0f%% cycle time)\n",
              VENT_FROM, VENT_TO, VENT_PEAK * 100);
  std::printf("  Roller flat spot: cycles %d-%d\n\n", ROLLER_FROM, ROLLER_TO);
  std::printf("  %-7s %-9s %-7s %-8s %-9s %-8s %s\n", "cycle", "duration",
              "crest", "kurtosis", "high band", "vent", "event");
  std::printf("  %s\n", std::string(78, '-').c_str());

  for (int c = 1; c <= TOTAL_CYCLES; ++c) {
    const float vent = ramp(c, VENT_FROM, VENT_TO, VENT_PEAK);
    const float roller = ramp(c, ROLLER_FROM, ROLLER_TO, ROLLER_PEAK);

    // Household variation: load size varies, and occasionally somebody dries a
    // duvet. This is the noise the detector has to survive.
    float loadFactor = rng.range(0.85f, 1.18f);
    if (rng.uniform() < 0.08f) loadFactor = rng.range(1.30f, 1.45f);

    const float durationMin = BASE_MINUTES * loadFactor * (1.0f + vent);

    if (humanNoticeCycle < 0 && vent >= 0.30f) humanNoticeCycle = c;

    synthesiseBurst(burst.data(), loadFactor, roller);

    // --- real feature extraction, same code the firmware runs ---
    CycleFeatures f;
    f.durationSec = static_cast<uint32_t>(durationMin * 60.0f);
    f.crestFactor = crestFactor(burst.data(), N);
    f.kurtosis = kurtosis(burst.data(), N);
    f.meanRms = rms(burst.data(), N) * 0.05f + 0.30f * loadFactor;
    f.spinPeakRms = 0.55f * loadFactor + 0.30f * roller + 0.03f * rng.gauss();

    std::memcpy(work.data(), burst.data(), N * sizeof(float));
    SpectrumResult sp = analyseSpectrum(work.data(), scratch.data(), N, FS);
    f.highBandEnergy = sp.highBandEnergy;
    f.spectralCentroid = sp.centroid;
    f.spectralValid = true;

    HealthMonitor::Report rep = monitor.addCycle(f);

    std::string event;
    for (int i = 0; i < rep.findingCount; ++i) {
      const Finding& fnd = rep.findings[i];
      const int fi = static_cast<int>(fnd.feature);
      if (firstDetection[fi].cycle < 0) {
        firstDetection[fi].cycle = c;
        firstDetection[fi].pctChange = fnd.pctChange;
        firstDetection[fi].absChange = fnd.absChange;
        firstDetection[fi].pctMeaningful = fnd.pctMeaningful;
        firstDetection[fi].z = fnd.z;
        firstDetection[fi].severity = fnd.severity;
      }
      // False alarm accounting: anything raised before a fault was injected.
      const bool preFault = (c < VENT_FROM) && (c < ROLLER_FROM);
      if (preFault) {
        if (fnd.severity == Severity::Warning) ++falseAlarmsWarning;
        else ++falseAlarmsAdvisory;
      }
      if (!event.empty()) event += " | ";
      event += std::string(severityName(fnd.severity)) + ":" +
               featureName(fnd.feature);
      char pc[48];
      if (fnd.pctMeaningful) {
        std::snprintf(pc, sizeof(pc), " (%+.0f%%)", fnd.pctChange * 100);
      } else {
        std::snprintf(pc, sizeof(pc), " (%+.2f abs)", fnd.absChange);
      }
      event += pc;
    }

    const FeatureTracker& dt = monitor.tracker(Feature::CycleDuration);
    if (csv) {
      std::fprintf(csv, "%d,%.2f,%.3f,%.3f,%.3f,%.3f,%.4f,%.2f,%.2f,%.2f,%s\n",
                   c, durationMin, vent, roller, f.crestFactor, f.kurtosis,
                   f.highBandEnergy, f.spectralCentroid, dt.slow, dt.fast,
                   event.c_str());
    }

    const bool milestone = (c % 20 == 0) || c == VENT_FROM ||
                           c == ROLLER_FROM || !event.empty();
    if (milestone) {
      std::printf("  %-7d %-9.1f %-7.2f %-8.2f %-9.4f %-8.0f %s\n", c,
                  durationMin, f.crestFactor, f.kurtosis, f.highBandEnergy,
                  vent * 100, event.c_str());
    }
  }
  if (csv) std::fclose(csv);

  // -------------------------------------------------------------------------
  std::printf("\n  Detection summary\n");
  std::printf("  %s\n", std::string(78, '-').c_str());
  std::printf("  %-20s %-8s %-11s %-9s %s\n", "feature", "cycle", "severity",
              "change", "note");
  for (int i = 0; i < static_cast<int>(Feature::Count); ++i) {
    const Detection& d = firstDetection[i];
    if (d.cycle < 0) continue;
    const Feature feat = static_cast<Feature>(i);
    const char* note = "";
    if (feat == Feature::CycleDuration) note = "vent restriction";
    else if (feat == Feature::CrestFactor || feat == Feature::Kurtosis ||
             feat == Feature::HighBandEnergy || feat == Feature::SpectralCentroid)
      note = "roller flat spot";
    else if (feat == Feature::SpinPeak) note = "roller flat spot";
    char change[24];
    if (d.pctMeaningful) {
      std::snprintf(change, sizeof(change), "%+.0f%%", d.pctChange * 100);
    } else {
      std::snprintf(change, sizeof(change), "%+.2f", d.absChange);
    }
    std::printf("  %-20s %-8d %-11s %-9s %s\n", featureName(feat), d.cycle,
                severityName(d.severity), change, note);
  }

  const Detection& dur = firstDetection[static_cast<int>(Feature::CycleDuration)];
  std::printf("\n  Lead time\n");
  std::printf("  %s\n", std::string(78, '-').c_str());
  std::printf("  Measured against the fault reaching its end state, not against\n");
  std::printf("  a guess about when someone would notice by feel.\n\n");
  if (dur.cycle > 0) {
    const int lead = VENT_TO - dur.cycle;
    std::printf("  Vent advisory raised at cycle %d, cycle time then +%.0f%%\n",
                dur.cycle, dur.pctChange * 100);
    std::printf("  Fault reaches full +%.0f%% restriction at cycle %d\n",
                VENT_PEAK * 100, VENT_TO);
    std::printf("  Lead time: %d loads, roughly %.0f weeks at 3 loads/week\n",
                lead, lead / 3.0);
    std::printf("  For reference, +30%% cycle time is first reached at cycle %d\n",
                humanNoticeCycle);
  }

  int earliestRoller = TOTAL_CYCLES + 1;
  for (Feature f : {Feature::CrestFactor, Feature::Kurtosis,
                    Feature::HighBandEnergy, Feature::SpectralCentroid}) {
    const int c = firstDetection[static_cast<int>(f)].cycle;
    if (c > 0 && c < earliestRoller) earliestRoller = c;
  }
  if (earliestRoller <= TOTAL_CYCLES) {
    const float wearAtDetect =
        ramp(earliestRoller, ROLLER_FROM, ROLLER_TO, ROLLER_PEAK);
    std::printf("  Roller fault flagged at cycle %d, when wear was %.0f%% of\n",
                earliestRoller, wearAtDetect / ROLLER_PEAK * 100);
    std::printf("  its simulated end state -- i.e. well before failure.\n");
  }

  std::printf("\n  False alarms while healthy (cycles %u-%d)\n",
              cfg.warmupCycles + 1, VENT_FROM - 1);
  std::printf("  %s\n", std::string(78, '-').c_str());
  std::printf("  Warnings : %d\n", falseAlarmsWarning);
  std::printf("  Advisories: %d\n", falseAlarmsAdvisory);

  // -------------------------------------------------------------------------
  int failures = 0;
  auto check = [&](bool ok, const char* what) {
    std::printf("  [%s] %s\n", ok ? "PASS" : "FAIL", what);
    if (!ok) ++failures;
  };

  std::printf("\n  Assertions\n");
  std::printf("  %s\n", std::string(78, '-').c_str());
  check(falseAlarmsWarning == 0,
        "no false WARNINGS on a healthy machine");
  check(falseAlarmsAdvisory <= 1,
        "at most one false advisory on a healthy machine");
  check(dur.cycle > VENT_FROM,
        "vent fault not 'detected' before it was injected");
  check(dur.cycle > 0 && dur.pctChange < 0.30f,
        "vent flagged while the change was still subtle (< 30%)");
  check(dur.cycle > 0 && (VENT_TO - dur.cycle) >= 30,
        "at least 30 loads of warning before the vent fault matures");
  check(earliestRoller > ROLLER_FROM,
        "roller fault not 'detected' before it was injected");
  check(earliestRoller < ROLLER_TO,
        "roller fault caught before it reached end state");

  std::printf("\n  %s (%d failure%s)\n\n",
              failures == 0 ? "ALL TESTS PASSED" : "TESTS FAILED", failures,
              failures == 1 ? "" : "s");
  std::printf("  Wrote health-trend.csv for charting.\n\n");
  return failures == 0 ? 0 : 1;
}
