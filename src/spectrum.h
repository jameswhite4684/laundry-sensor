// spectrum.h - Vibration feature extraction from a high-rate burst.
//
// No Arduino dependencies, no external libraries. Runs on the ESP32 and on a PC.
//
// WHY A BURST RATHER THAN CONTINUOUS
// ----------------------------------
// Cycle detection needs 50 Hz, which is nothing. Mechanical diagnosis needs
// hundreds of Hz, which at 24/7 would waste power and produce data nobody reads.
// So: detect the cycle at 50 Hz, and when we know the machine is in its most
// energetic phase, switch the accelerometer to a high output data rate and grab
// a few seconds. One burst per cycle, compared against the same machine's
// previous bursts.
//
// WHAT IS AND ISN'T REACHABLE
// ---------------------------
// Sampling at Fs resolves content up to Fs/2 (Nyquist). Anything above that
// aliases and lies to you, which is worse than not measuring it.
//
//   Drum rotation          0.5 - 1 Hz      (dryer ~50 RPM)
//   Washer spin basket     10 - 25 Hz      (600 - 1400 RPM)
//   Drum support rollers   5 - 15 Hz       (small diameter, so faster)
//   Motor shaft            ~29 Hz          (1725 RPM induction motor)
//   Belt / pulley rates    2 - 30 Hz
//   Bearing defect freqs   3 - 10x shaft   => 90 - 300 Hz
//   Bearing resonances     1 - 5 kHz       (needs envelope analysis)
//
// At the LIS3DH's 1344 Hz rate we resolve to 672 Hz, which covers everything
// through bearing defect frequencies. That is the right operating point: it
// reaches the faults that matter without needing a piezo accelerometer.

#pragma once

#include <cmath>
#include <cstdint>

namespace laundry {

// ---------------------------------------------------------------------------
// In-place iterative radix-2 FFT. n must be a power of two.
// ---------------------------------------------------------------------------
inline void fft(float* re, float* im, uint16_t n) {
  // Bit-reversal permutation.
  for (uint16_t i = 1, j = 0; i < n; ++i) {
    uint16_t bit = n >> 1;
    for (; j & bit; bit >>= 1) j ^= bit;
    j ^= bit;
    if (i < j) {
      float t = re[i]; re[i] = re[j]; re[j] = t;
      t = im[i]; im[i] = im[j]; im[j] = t;
    }
  }

  for (uint16_t len = 2; len <= n; len <<= 1) {
    const float ang = -6.28318530718f / static_cast<float>(len);
    const float wr = std::cos(ang);
    const float wi = std::sin(ang);
    for (uint16_t i = 0; i < n; i += len) {
      float cr = 1.0f, ci = 0.0f;
      for (uint16_t k = 0; k < len / 2; ++k) {
        const uint16_t a = i + k;
        const uint16_t b = i + k + len / 2;
        const float xr = re[b] * cr - im[b] * ci;
        const float xi = re[b] * ci + im[b] * cr;
        re[b] = re[a] - xr;
        im[b] = im[a] - xi;
        re[a] += xr;
        im[a] += xi;
        // Advance the twiddle factor.
        const float ncr = cr * wr - ci * wi;
        ci = cr * wi + ci * wr;
        cr = ncr;
      }
    }
  }
}

// ---------------------------------------------------------------------------
// Scalar time-domain features
// ---------------------------------------------------------------------------

// Crest factor = peak / RMS. A smooth rotating machine sits around 3-4. Sharp
// repeating impacts push it up. It is the cheapest early-warning statistic in
// rotating machinery, and it has a quirk worth knowing: it RISES as a defect
// forms, then FALLS again once damage spreads and the signal becomes broadband.
// A falling crest factor after a sustained rise is bad news, not recovery.
// NOTE: the mean is removed first. This matters enormously -- raw accelerometer
// samples carry a 9.81 m/s^2 gravity offset, and leaving it in pins the crest
// factor near 1.0 for every possible signal, which looks like a working feature
// that never moves. That bug is easy to ship and hard to notice.
inline float crestFactor(const float* x, uint16_t n) {
  if (n == 0) return 0.0f;
  float mean = 0.0f;
  for (uint16_t i = 0; i < n; ++i) mean += x[i];
  mean /= static_cast<float>(n);

  float peak = 0.0f, sumSq = 0.0f;
  for (uint16_t i = 0; i < n; ++i) {
    const float d = x[i] - mean;
    const float a = std::fabs(d);
    if (a > peak) peak = a;
    sumSq += d * d;
  }
  const float rmsVal = std::sqrt(sumSq / static_cast<float>(n));
  return rmsVal > 1e-9f ? peak / rmsVal : 0.0f;
}

// Excess kurtosis. Gaussian noise gives ~0. Localised impacts give large
// positive values. More sensitive than crest factor to occasional impulses,
// and correspondingly twitchier.
inline float kurtosis(const float* x, uint16_t n) {
  if (n < 4) return 0.0f;
  float mean = 0.0f;
  for (uint16_t i = 0; i < n; ++i) mean += x[i];
  mean /= static_cast<float>(n);

  float m2 = 0.0f, m4 = 0.0f;
  for (uint16_t i = 0; i < n; ++i) {
    const float d = x[i] - mean;
    const float d2 = d * d;
    m2 += d2;
    m4 += d2 * d2;
  }
  m2 /= static_cast<float>(n);
  m4 /= static_cast<float>(n);
  if (m2 < 1e-12f) return 0.0f;
  return m4 / (m2 * m2) - 3.0f;
}

inline float rms(const float* x, uint16_t n) {
  float s = 0.0f;
  for (uint16_t i = 0; i < n; ++i) s += x[i] * x[i];
  return std::sqrt(s / static_cast<float>(n));
}

// ---------------------------------------------------------------------------
// Spectral analysis
// ---------------------------------------------------------------------------

struct SpectrumResult {
  float totalEnergy = 0.0f;
  float lowBandEnergy = 0.0f;    // rotation and its harmonics
  float midBandEnergy = 0.0f;    // motor, belt, roller rates
  float highBandEnergy = 0.0f;   // bearing defect territory
  float centroid = 0.0f;         // Hz, energy-weighted mean frequency
  float peakFreq = 0.0f;         // Hz, dominant component
  float peakMag = 0.0f;
};

// Analyse a burst. `x` is modified (windowed) in place -- copy first if you
// still need the raw samples. `scratchIm` must be at least n floats.
//
// Band edges default to the boundaries that matter for laundry appliances:
//   low  : below 4 Hz    -- drum rotation, imbalance, walking
//   mid  : 4 to 60 Hz    -- rollers, belts, motor shaft, spin basket
//   high : above 60 Hz   -- bearing defect frequencies
inline SpectrumResult analyseSpectrum(float* x, float* scratchIm, uint16_t n,
                                      float sampleRateHz,
                                      float lowEdgeHz = 4.0f,
                                      float midEdgeHz = 60.0f) {
  SpectrumResult r;

  // Remove DC (gravity) before windowing, or the DC bin swamps everything.
  float mean = 0.0f;
  for (uint16_t i = 0; i < n; ++i) mean += x[i];
  mean /= static_cast<float>(n);

  // Hann window: reduces spectral leakage so a strong low-frequency component
  // cannot smear into the high band and masquerade as a bearing fault.
  for (uint16_t i = 0; i < n; ++i) {
    const float w = 0.5f * (1.0f - std::cos(6.28318530718f *
                                            static_cast<float>(i) /
                                            static_cast<float>(n - 1)));
    x[i] = (x[i] - mean) * w;
    scratchIm[i] = 0.0f;
  }

  fft(x, scratchIm, n);

  const float binHz = sampleRateHz / static_cast<float>(n);
  const uint16_t half = n / 2;

  float weighted = 0.0f;
  // Skip bin 0 (residual DC).
  for (uint16_t k = 1; k < half; ++k) {
    const float mag = std::sqrt(x[k] * x[k] + scratchIm[k] * scratchIm[k]);
    const float freq = static_cast<float>(k) * binHz;
    const float e = mag * mag;

    r.totalEnergy += e;
    weighted += freq * e;

    if (freq < lowEdgeHz) {
      r.lowBandEnergy += e;
    } else if (freq < midEdgeHz) {
      r.midBandEnergy += e;
    } else {
      r.highBandEnergy += e;
    }

    if (mag > r.peakMag) {
      r.peakMag = mag;
      r.peakFreq = freq;
    }
  }

  if (r.totalEnergy > 1e-12f) r.centroid = weighted / r.totalEnergy;

  // Report bands as fractions of total. Absolute energy scales with load size,
  // which would swamp the trend; the RATIO between bands is what carries the
  // mechanical information.
  if (r.totalEnergy > 1e-12f) {
    r.lowBandEnergy /= r.totalEnergy;
    r.midBandEnergy /= r.totalEnergy;
    r.highBandEnergy /= r.totalEnergy;
  }

  return r;
}

// ---------------------------------------------------------------------------
// Envelope detection for bearing faults
// ---------------------------------------------------------------------------
// A spalled bearing does not produce a clean tone at its defect frequency. It
// produces sharp impacts that RING the structure at 1-5 kHz, repeating at the
// defect frequency. Looking for the defect frequency directly finds nothing.
// The trick is to rectify the high-frequency content and low-pass it, which
// recovers the repetition rate as a low-frequency signal you can then FFT.
//
// This is the single most effective bearing-fault technique in industrial
// monitoring. At the LIS3DH's ceiling it is only partly reachable, so treat
// results as advisory. Doing this properly wants a 5+ kHz accelerometer.
//
// `out` receives n/decim samples of envelope. Returns the envelope sample rate.
inline float computeEnvelope(const float* x, uint16_t n, float sampleRateHz,
                             float* out, uint16_t decim,
                             float highPassAlpha = 0.85f) {
  // One-pole high-pass to isolate the impact ringing from bulk drum motion.
  float prevIn = x[0], prevOut = 0.0f;
  float acc = 0.0f;
  uint16_t outIdx = 0;
  uint16_t count = 0;

  for (uint16_t i = 0; i < n; ++i) {
    const float hp = highPassAlpha * (prevOut + x[i] - prevIn);
    prevIn = x[i];
    prevOut = hp;

    acc += std::fabs(hp);  // rectify
    if (++count >= decim) {
      out[outIdx++] = acc / static_cast<float>(count);  // decimating low-pass
      acc = 0.0f;
      count = 0;
    }
  }
  return sampleRateHz / static_cast<float>(decim);
}

}  // namespace laundry
