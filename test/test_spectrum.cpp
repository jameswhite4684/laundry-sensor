// test_spectrum.cpp - Correctness tests for the FFT and vibration features.
//
// A wrong FFT produces plausible-looking garbage, which is the worst kind of
// bug in a diagnostic product. These tests use signals with known answers.
//
//   g++ -std=c++17 -O2 -I../src test_spectrum.cpp -o test_spectrum && ./test_spectrum

#include "sensing/spectrum.h"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

using namespace laundry;

static int failures = 0;

static void check(bool ok, const std::string& what, const std::string& detail = "") {
  std::printf("  [%s] %s%s%s\n", ok ? "PASS" : "FAIL", what.c_str(),
              detail.empty() ? "" : "  --  ", detail.c_str());
  if (!ok) ++failures;
}

static void checkNear(float got, float want, float tol, const std::string& what) {
  char d[128];
  std::snprintf(d, sizeof(d), "got %.4f, want %.4f +/- %.4f", got, want, tol);
  check(std::fabs(got - want) <= tol, what, d);
}

struct Rng {
  uint64_t s = 0xDEADBEEF12345678ull;
  uint32_t next() { s ^= s << 13; s ^= s >> 7; s ^= s << 17; return (uint32_t)(s >> 32); }
  float uniform() { return next() / 4294967296.0f; }
  float gauss() {
    float u1 = uniform(); if (u1 < 1e-7f) u1 = 1e-7f;
    return std::sqrt(-2.0f * std::log(u1)) * std::cos(6.2831853f * uniform());
  }
};

int main() {
  const uint16_t N = 1024;
  const float FS = 1344.0f;
  const float binHz = FS / N;

  std::vector<float> x(N), im(N), raw(N);

  std::printf("\nFFT correctness (N=%u, Fs=%.0f Hz, bin=%.3f Hz)\n", N, FS, binHz);

  // --- 1. Single tone lands in the right bin -------------------------------
  {
    const float f0 = 100.0f;
    for (uint16_t i = 0; i < N; ++i)
      x[i] = std::sin(6.2831853f * f0 * i / FS);
    SpectrumResult r = analyseSpectrum(x.data(), im.data(), N, FS);
    checkNear(r.peakFreq, f0, binHz * 1.5f, "100 Hz tone -> correct peak bin");
    checkNear(r.centroid, f0, 6.0f, "100 Hz tone -> centroid at 100 Hz");
    checkNear(r.highBandEnergy, 1.0f, 0.02f, "100 Hz tone -> all energy in high band");
  }

  // --- 2. Low-frequency tone routes to the low band ------------------------
  {
    const float f0 = 2.0f;
    for (uint16_t i = 0; i < N; ++i)
      x[i] = std::sin(6.2831853f * f0 * i / FS);
    SpectrumResult r = analyseSpectrum(x.data(), im.data(), N, FS);
    checkNear(r.lowBandEnergy, 1.0f, 0.05f, "2 Hz tone -> energy in low band");
    check(r.highBandEnergy < 0.01f, "2 Hz tone -> negligible high band");
  }

  // --- 3. Mid-band tone (motor shaft) --------------------------------------
  {
    const float f0 = 28.75f;
    for (uint16_t i = 0; i < N; ++i)
      x[i] = std::sin(6.2831853f * f0 * i / FS);
    SpectrumResult r = analyseSpectrum(x.data(), im.data(), N, FS);
    checkNear(r.midBandEnergy, 1.0f, 0.05f, "28.75 Hz motor tone -> mid band");
    checkNear(r.peakFreq, f0, binHz * 1.5f, "28.75 Hz -> correct peak bin");
  }

  // --- 4. Two tones: peak should be the larger one -------------------------
  {
    for (uint16_t i = 0; i < N; ++i)
      x[i] = 0.3f * std::sin(6.2831853f * 30.0f * i / FS) +
             1.0f * std::sin(6.2831853f * 210.0f * i / FS);
    SpectrumResult r = analyseSpectrum(x.data(), im.data(), N, FS);
    checkNear(r.peakFreq, 210.0f, binHz * 1.5f, "two tones -> stronger one wins");
    check(r.highBandEnergy > r.midBandEnergy, "two tones -> high band dominates");
  }

  // --- 5. DC offset must not leak (gravity rejection) ---------------------
  {
    for (uint16_t i = 0; i < N; ++i)
      x[i] = 9.81f + 0.05f * std::sin(6.2831853f * 120.0f * i / FS);
    SpectrumResult r = analyseSpectrum(x.data(), im.data(), N, FS);
    checkNear(r.peakFreq, 120.0f, binHz * 2.0f,
              "9.81 m/s^2 DC offset does not swamp a 0.05 tone");
  }

  std::printf("\nTime-domain features\n");

  // --- 6. Crest factor of a pure sine is sqrt(2) --------------------------
  {
    for (uint16_t i = 0; i < N; ++i)
      x[i] = std::sin(6.2831853f * 50.0f * i / FS);
    checkNear(crestFactor(x.data(), N), 1.41421f, 0.02f,
              "crest factor of a sine = sqrt(2)");
  }

  // --- 7. Kurtosis of Gaussian noise is ~0 (excess) -----------------------
  {
    Rng rng;
    for (uint16_t i = 0; i < N; ++i) x[i] = rng.gauss();
    checkNear(kurtosis(x.data(), N), 0.0f, 0.6f,
              "excess kurtosis of Gaussian noise ~ 0");
    checkNear(crestFactor(x.data(), N), 3.4f, 1.2f,
              "crest factor of Gaussian noise ~ 3-4");
  }

  // --- 8. Impulsive signal: both statistics must rise sharply -------------
  {
    Rng rng;
    for (uint16_t i = 0; i < N; ++i) x[i] = 0.05f * rng.gauss();
    // Sharp decaying impacts every 64 samples.
    for (uint16_t i = 0; i < N; i += 64)
      for (uint16_t k = 0; k < 12 && i + k < N; ++k)
        x[i + k] += 3.0f * std::exp(-0.35f * k) *
                    std::sin(6.2831853f * 350.0f * k / FS);
    const float cf = crestFactor(x.data(), N);
    const float ku = kurtosis(x.data(), N);
    check(cf > 3.5f, "impulse train raises crest factor",
          "cf = " + std::to_string(cf));
    check(ku > 3.0f, "impulse train raises kurtosis",
          "kurtosis = " + std::to_string(ku));
  }

  std::printf("\nEnvelope detection (bearing-fault technique)\n");

  // --- 9. Envelope recovers the impact REPETITION rate, not the ring ------
  // This is the whole point: a bearing defect rings at ~350 Hz here but repeats
  // at 21 Hz. The spectrum shows 350 Hz. The envelope must show 21 Hz.
  {
    const float repeatHz = 21.0f;
    const uint16_t period = (uint16_t)(FS / repeatHz);  // 64 samples
    Rng rng;
    for (uint16_t i = 0; i < N; ++i)
      raw[i] = 0.02f * rng.gauss() +
               0.4f * std::sin(6.2831853f * 0.83f * i / FS);  // drum rotation
    for (uint16_t i = 0; i < N; i += period)
      for (uint16_t k = 0; k < 20 && i + k < N; ++k)
        raw[i + k] += 1.2f * std::exp(-0.25f * k) *
                      std::sin(6.2831853f * 350.0f * k / FS);

    // The plain spectrum CANNOT find the defect rate. Its peak is drum
    // rotation, because a single concentrated tone beats impact energy that is
    // smeared across hundreds of bins. This is exactly why envelope analysis
    // exists, and why "just FFT it" is not a bearing-diagnosis strategy.
    std::memcpy(x.data(), raw.data(), N * sizeof(float));
    SpectrumResult direct = analyseSpectrum(x.data(), im.data(), N, FS);
    check(std::fabs(direct.peakFreq - repeatHz) > 10.0f,
          "direct spectrum FAILS to find the defect rate (peak is drum rotation)",
          "peak = " + std::to_string(direct.peakFreq) + " Hz");
    check(direct.highBandEnergy > 0.10f,
          "direct spectrum does see the ring energy in the high band",
          "high band = " + std::to_string(direct.highBandEnergy));

    // Envelope finds the repetition rate.
    const uint16_t decim = 8;
    const uint16_t envN = 128;  // N/decim
    std::vector<float> env(envN), envIm(envN);
    const float envFs = computeEnvelope(raw.data(), N, FS, env.data(), decim);
    checkNear(envFs, FS / decim, 0.1f, "envelope sample rate = Fs/decim");

    SpectrumResult e = analyseSpectrum(env.data(), envIm.data(), envN, envFs,
                                       4.0f, 60.0f);
    const float envBin = envFs / envN;
    checkNear(e.peakFreq, repeatHz, envBin * 2.0f,
              "envelope spectrum recovers the 21 Hz defect rate");
  }

  std::printf("\n  %s (%d failure%s)\n\n",
              failures == 0 ? "ALL TESTS PASSED" : "TESTS FAILED",
              failures, failures == 1 ? "" : "s");
  return failures == 0 ? 0 : 1;
}
