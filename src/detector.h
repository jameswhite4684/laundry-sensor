// detector.h - Laundry cycle detection from accelerometer data.
//
// Deliberately free of Arduino/ESP32 dependencies so the same code can be
// compiled and tested on a PC against recorded or synthetic vibration traces.
// See test/sim_detector.cpp.
//
// The core problem this solves: washers and dryers are NOT continuously
// vibrating. A wash cycle has soak phases, drain pauses, and gaps between
// agitation and spin where the machine is nearly still for minutes. A naive
// "vibration stopped -> done" detector fires several false alerts per load.
// This detector requires a long, UNBROKEN quiet period before declaring the
// cycle finished, and a sustained vibration period before declaring it started.

#pragma once

#include <cmath>
#include <cstdint>

namespace laundry {

enum class State : uint8_t {
  Settling,  // just powered on, establishing baseline
  Idle,      // machine appears off
  Starting,  // vibration detected, waiting for confirmation
  Running    // cycle confirmed in progress
};

enum class Event : uint8_t {
  None,
  CycleStarted,
  CycleFinished
};

inline const char* stateName(State s) {
  switch (s) {
    case State::Settling: return "settling";
    case State::Idle:     return "idle";
    case State::Starting: return "starting";
    case State::Running:  return "running";
  }
  return "unknown";
}

struct Config {
  // Absolute vibration floor, in m/s^2 RMS after gravity removal.
  // Set to 0.0f for fully adaptive thresholding (noise floor * multiplier).
  float runThreshold = 0.10f;

  // The effective threshold is max(runThreshold, noiseFloor * noiseMultiplier).
  // This is what lets one firmware image work on a quiet front-loader in a
  // carpeted room and a rattling dryer sharing a wall with a furnace.
  float noiseMultiplier = 4.0f;

  // EMA coefficient used to track gravity + slow orientation drift, applied
  // per sample. 0.002 at 50 Hz gives roughly a 10 second time constant:
  // slow enough to ignore vibration, fast enough to survive being re-stuck
  // to the machine at a different angle.
  float gravityAlpha = 0.002f;

  // EMA coefficient for the idle noise floor, applied per 1-second window.
  float noiseFloorAlpha = 0.01f;

  // Seconds of mostly-above-threshold windows required to confirm a start.
  uint32_t startConfirmSec = 60;

  // Fraction of windows within the confirm period that must exceed the
  // threshold. Below 1.0 because even a running machine has brief still moments.
  float startConfirmFrac = 0.6f;

  // Seconds of UNBROKEN below-threshold windows required to declare the cycle
  // finished. This is the single most important parameter in the whole system.
  // Washers need ~300s; dryers tumble continuously and tolerate ~180s.
  uint32_t quietConfirmSec = 300;

  // Seconds after boot before the detector will act, so the gravity EMA and
  // noise floor can converge.
  uint32_t settleSec = 20;

  // Cap on how many seconds a single window may contribute toward CONFIRMING A
  // START. 0 = no cap.
  //
  // Only matters on battery. There, a window may represent 120 seconds of
  // elapsed time while we actually observed less than a second of it. Crediting
  // the full 120 seconds as "the machine was running" on that evidence is
  // unjustified, and it lets one door slam satisfy the entire start
  // confirmation in a single sample. Capping the credit forces a start to be
  // corroborated across several consecutive wakes.
  //
  // The quiet counter is deliberately NOT capped: there, crediting full elapsed
  // time errs toward waiting longer before declaring a load finished, which is
  // the safe direction.
  uint32_t maxStartCreditSec = 0;

  // Cycles with less than this much active vibration are discarded rather than
  // reported. Guards against a door slam or someone leaning on the machine.
  uint32_t minCycleSec = 120;
};

inline Config washerPreset() {
  Config c;
  c.runThreshold = 0.12f;
  c.startConfirmSec = 60;
  c.quietConfirmSec = 300;
  c.minCycleSec = 300;
  return c;
}

inline Config dryerPreset() {
  Config c;
  c.runThreshold = 0.08f;
  c.startConfirmSec = 45;
  c.quietConfirmSec = 180;
  c.minCycleSec = 300;
  return c;
}

// Returned from every addSample() call. Only meaningful when windowReady is
// true, which happens once per second of input.
struct Update {
  bool windowReady = false;
  float rms = 0.0f;              // vibration energy for the window, m/s^2
  float threshold = 0.0f;        // effective threshold used this window
  float noiseFloor = 0.0f;       // current estimate of the idle noise floor
  State state = State::Settling;
  Event event = Event::None;
  uint32_t quietSec = 0;         // unbroken quiet seconds so far (when Running)
  uint32_t cycleDurationSec = 0; // set on CycleFinished
  float cyclePeakRms = 0.0f;     // set on CycleFinished
};

class Detector {
 public:
  explicit Detector(const Config& cfg) : cfg_(cfg) {}

  void setConfig(const Config& cfg) { cfg_ = cfg; }
  const Config& config() const { return cfg_; }
  State state() const { return state_; }

  // Feed one accelerometer sample. Units must be m/s^2 (or any consistent
  // unit, as long as thresholds use the same one). nowMs is a monotonic
  // millisecond clock.
  Update addSample(float x, float y, float z, uint32_t nowMs) {
    Update u;

    const float mag = std::sqrt(x * x + y * y + z * z);

    if (!primed_) {
      primed_ = true;
      gravity_ = mag;
      windowStartMs_ = nowMs;
      bootMs_ = nowMs;
    }

    // High-pass: subtract a slow EMA of magnitude. This removes gravity and
    // any mounting orientation without needing to know which way is down.
    gravity_ += cfg_.gravityAlpha * (mag - gravity_);
    const float dev = mag - gravity_;

    sumSq_ += dev * dev;
    ++sampleCount_;

    if (nowMs - windowStartMs_ < 1000 || sampleCount_ == 0) {
      u.state = state_;
      u.noiseFloor = noiseFloor_;
      return u;
    }

    // ---- one-second window boundary ----
    const float rms = std::sqrt(sumSq_ / static_cast<float>(sampleCount_));
    sumSq_ = 0.0f;
    sampleCount_ = 0;
    windowStartMs_ = nowMs;

    return processWindow(rms, nowMs);
  }

  // Advance the state machine by one pre-computed window.
  //
  // `windowSeconds` is how much REAL TIME this window represents, which is not
  // necessarily how long we spent sampling it. On mains power we sample
  // continuously and every window is 1 second. On battery we wake, sample for
  // two seconds, and sleep for thirteen -- that window still represents 15
  // seconds of the machine's life.
  //
  // Getting this wrong is subtle and severe: if confirmation counted windows
  // instead of seconds, a 300-second quiet gate would become 300 WAKES, which
  // at a 15-second interval is 75 minutes, and the sensor would appear to
  // simply never report a finished load.
  //
  // Also used by test/replay.cpp to replay recorded RMS logs offline.
  Update processWindow(float rms, uint32_t nowMs, uint32_t windowSeconds = 1) {
    Update u;

    if (!primed_) {
      primed_ = true;
      bootMs_ = nowMs;
      windowStartMs_ = nowMs;
    }

    if (!noiseFloorPrimed_) {
      noiseFloor_ = rms;
      noiseFloorPrimed_ = true;
    }

    const float threshold = effectiveThreshold();
    const bool above = rms > threshold;

    // See Config::maxStartCreditSec.
    uint32_t startCredit = windowSeconds;
    if (cfg_.maxStartCreditSec > 0 && startCredit > cfg_.maxStartCreditSec) {
      startCredit = cfg_.maxStartCreditSec;
    }

    u.windowReady = true;
    u.rms = rms;
    u.threshold = threshold;

    switch (state_) {
      case State::Settling:
        // Track the noise floor aggressively while settling.
        noiseFloor_ += 0.2f * (rms - noiseFloor_);
        if (nowMs - bootMs_ >= cfg_.settleSec * 1000u) {
          state_ = State::Idle;
        }
        break;

      case State::Idle:
        // Only learn the noise floor when we believe nothing is running,
        // and only downward-biased so a running machine can never train
        // the floor up to its own vibration level.
        if (!above) {
          // DOWN IMMEDIATELY, UP SLOWLY. The comment above has always claimed
          // this was downward-biased; the arithmetic was symmetric, and the two
          // disagreed until 27 Sep 2026.
          //
          // The floor is an estimate of the QUIETEST the environment gets, so a
          // window quieter than the current estimate is proof the estimate is
          // too high -- there is nothing to average, the old value was simply
          // wrong. Rising, by contrast, should take real evidence, which is what
          // the slow alpha is for.
          //
          // Asymmetry matters because the two errors are not equal. A floor too
          // LOW costs a false "running", which the start-confirmation window
          // then rejects. A floor too HIGH means the machine is never seen at
          // all, silently, which is the failure this project spent a day on.
          //
          // Concretely: handling a unit during its 20-second settle trained the
          // floor to 0.35 and the threshold to 1.42, and it could not come back
          // down in any useful time. Putting the lid on after pressing reset is
          // enough to cause it, and on a bonded case reset is not reachable
          // anyway -- so self-healing is the only workable answer.
          //
          // Safe because the effective threshold is max(runThreshold, floor *
          // multiplier): a spuriously quiet window cannot drive sensitivity
          // below the configured hard minimum.
          if (rms < noiseFloor_) {
            noiseFloor_ = rms;
          } else {
            noiseFloor_ += cfg_.noiseFloorAlpha * (rms - noiseFloor_);
          }
        }
        if (above) {
          state_ = State::Starting;
          confirmSec_ = startCredit;
          aboveSec_ = startCredit;
        }
        break;

      case State::Starting:
        confirmSec_ += startCredit;
        if (above) aboveSec_ += startCredit;
        if (confirmSec_ >= cfg_.startConfirmSec) {
          const float frac = static_cast<float>(aboveSec_) /
                             static_cast<float>(confirmSec_);
          if (frac >= cfg_.startConfirmFrac) {
            state_ = State::Running;
            cycleStartMs_ = nowMs - confirmSec_ * 1000u;
            lastAboveMs_ = nowMs;
            quietSec_ = 0;
            peakRms_ = rms;
            u.event = Event::CycleStarted;
          } else {
            state_ = State::Idle;
          }
          confirmSec_ = 0;
          aboveSec_ = 0;
        }
        break;

      case State::Running:
        if (rms > peakRms_) peakRms_ = rms;
        if (above) {
          quietSec_ = 0;
          lastAboveMs_ = nowMs;
        } else {
          quietSec_ += windowSeconds;
          if (quietSec_ >= cfg_.quietConfirmSec) {
            const uint32_t activeSec = (lastAboveMs_ - cycleStartMs_) / 1000u;
            state_ = State::Idle;
            quietSec_ = 0;
            if (activeSec >= cfg_.minCycleSec) {
              u.event = Event::CycleFinished;
              u.cycleDurationSec = activeSec;
              u.cyclePeakRms = peakRms_;
            }
            peakRms_ = 0.0f;
          }
        }
        break;
    }

    u.state = state_;
    u.noiseFloor = noiseFloor_;
    u.quietSec = quietSec_;
    return u;
  }

  float effectiveThreshold() const {
    const float adaptive = noiseFloor_ * cfg_.noiseMultiplier;
    return adaptive > cfg_.runThreshold ? adaptive : cfg_.runThreshold;
  }

  // Update the gravity estimate from one raw sample and return the high-passed
  // deviation, without advancing the state machine.
  //
  // Battery mode needs this: it does its own windowing (sample 2 s, sleep 13 s)
  // and then calls processWindow() once, so it needs the gravity tracking
  // without the 1-second windowing that addSample() imposes. Keeping the
  // estimate inside the Detector means it persists across deep sleep with the
  // rest of the state, rather than being re-learned from scratch every wake.
  float highPass(float x, float y, float z) {
    const float mag = std::sqrt(x * x + y * y + z * z);

    // NEVER PRIME THE FILTER FROM A DEAD READING.
    //
    // A sensor that has not produced its first conversion returns zeros, and a
    // magnitude of zero is not a measurement -- a device in genuine free fall is
    // not a condition a sensor epoxied to an appliance will ever report. Priming
    // gravity_ to 0 makes every subsequent real sample look like a 9.8 m/s^2
    // deviation, which is how a still machine came to report an RMS of 8.
    // A gravity-band test, not merely "non-zero". Rejecting only zeros still let
    // partially-settled readings prime gravity_ to a wrong value, which is worse
    // than rejecting them: a wrong reference makes every correct sample after it
    // look like motion. See the measurements in main.cpp's burst settle block.
    //
    // 6-14 m/s^2 is deliberately wide. A dryer at full spin adds tenths, so this
    // rejects nothing real while excluding anything that is not a measurement of
    // a device sitting in earth's gravity.
    if (mag < 6.0f || mag > 14.0f) return 0.0f;

    if (!primed_) {
      primed_ = true;
      gravity_ = mag;
    }
    gravity_ += cfg_.gravityAlpha * (mag - gravity_);
    return mag - gravity_;
  }

  // ---- persistence across deep sleep -------------------------------------
  // On battery the chip powers down between samples and all RAM is lost, so
  // the state machine has to be carried in RTC memory. Config is deliberately
  // NOT saved: it comes from the firmware image, so reflashing with new
  // thresholds takes effect immediately instead of being silently overridden
  // by a stale copy in RTC memory.
  struct Persisted {
    float gravity;
    float noiseFloor;
    float sumSq;
    uint32_t sampleCount;
    uint32_t bootMs;
    uint32_t windowStartMs;
    uint32_t cycleStartMs;
    uint32_t lastAboveMs;
    uint32_t confirmSec;
    uint32_t aboveSec;
    uint32_t quietSec;
    float peakRms;
    State state;
    bool primed;
    bool noiseFloorPrimed;
  };

  Persisted save() const {
    Persisted p;
    p.gravity = gravity_;
    p.noiseFloor = noiseFloor_;
    p.sumSq = sumSq_;
    p.sampleCount = sampleCount_;
    p.bootMs = bootMs_;
    p.windowStartMs = windowStartMs_;
    p.cycleStartMs = cycleStartMs_;
    p.lastAboveMs = lastAboveMs_;
    p.confirmSec = confirmSec_;
    p.aboveSec = aboveSec_;
    p.quietSec = quietSec_;
    p.peakRms = peakRms_;
    p.state = state_;
    p.primed = primed_;
    p.noiseFloorPrimed = noiseFloorPrimed_;
    return p;
  }

  void restore(const Persisted& p) {
    gravity_ = p.gravity;
    noiseFloor_ = p.noiseFloor;
    sumSq_ = p.sumSq;
    sampleCount_ = p.sampleCount;
    bootMs_ = p.bootMs;
    windowStartMs_ = p.windowStartMs;
    cycleStartMs_ = p.cycleStartMs;
    lastAboveMs_ = p.lastAboveMs;
    confirmSec_ = p.confirmSec;
    aboveSec_ = p.aboveSec;
    quietSec_ = p.quietSec;
    peakRms_ = p.peakRms;
    state_ = p.state;
    primed_ = p.primed;
    noiseFloorPrimed_ = p.noiseFloorPrimed;
  }

 private:
  Config cfg_;

  bool primed_ = false;
  bool noiseFloorPrimed_ = false;

  float gravity_ = 0.0f;
  float noiseFloor_ = 0.0f;
  float sumSq_ = 0.0f;
  uint32_t sampleCount_ = 0;

  uint32_t bootMs_ = 0;
  uint32_t windowStartMs_ = 0;
  uint32_t cycleStartMs_ = 0;
  uint32_t lastAboveMs_ = 0;

  // All three accumulate REAL SECONDS, not window counts, so the same
  // thresholds hold whether we sample continuously or duty-cycle on battery.
  uint32_t confirmSec_ = 0;
  uint32_t aboveSec_ = 0;
  uint32_t quietSec_ = 0;
  float peakRms_ = 0.0f;

  State state_ = State::Settling;
};

}  // namespace laundry
