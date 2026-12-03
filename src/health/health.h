// health.h - Appliance condition monitoring by trending cycle-over-cycle features.
//
// Like detector.h, this has no Arduino dependencies so it can be validated on a
// PC. See test/sim_health.cpp.
//
// THE CENTRAL IDEA
// ---------------
// We do not try to recognise "what a failing dryer looks like" in general. That
// would need a labelled dataset of broken appliances that nobody has. Instead we
// compare each machine against ITS OWN history. A dryer that took 24 minutes per
// load for six months and now takes 34 has told us something, and we needed no
// training data to hear it.
//
// This is standard practice in industrial condition monitoring, and it is the
// only version of this that a small company can actually ship.
//
// WHY THE BASELINE IS FROZEN, NOT ADAPTIVE
// ----------------------------------------
// The obvious design is a slow moving average as "normal" and a fast one as
// "recent", then alert when they diverge. It does not work, and the simulation
// in test/sim_health.cpp proves it: a dryer whose cycle time crept from 28 to 50
// minutes over 100 loads produced ZERO alerts, because the slow average simply
// followed the fault up. Degradation is gradual by definition, so any baseline
// that adapts fast enough to be current is also fast enough to learn the fault
// as normal.
//
// So instead: establish a reference during a warm-up window while the machine is
// assumed healthy, then LOCK it. Every later comparison is against that frozen
// reference. This is standard practice in industrial condition monitoring, and
// it is the difference between this working and not working.
//
// The trade-off is honest and worth knowing: a locked reference will eventually
// drift out of date for legitimate reasons (colder incoming water in winter,
// seasonal humidity changing dry times, a household's load sizes changing). That
// is what acknowledge() is for -- when the user says "I fixed it" or "this is
// normal now", the reference re-learns.
//
// THREE RULES THAT KEEP FALSE ALARMS DOWN
// ---------------------------------------
// 1. Warm-up. Say nothing until the reference is established (default 20
//    cycles). A confident wrong alert in week one destroys trust permanently.
// 2. Persistence. One heavy load, one duvet, one overloaded drum will skew every
//    feature. Require several of the last N cycles to agree before speaking.
// 3. Report once. Alert on first occurrence and on genuine escalation only.
//    Repeating the same warning every load trains people to ignore it.

#pragma once

#include <cmath>
#include <cstdint>

namespace laundry {

// ---------------------------------------------------------------------------
// Features trended per cycle
// ---------------------------------------------------------------------------
enum class Feature : uint8_t {
  CycleDuration = 0,   // minutes. Creep => airflow restriction or weak heat
  SpinPeak,            // peak vibration during the most energetic phase
  MeanVibration,       // average vibration across the whole cycle
  CrestFactor,         // peak/RMS. Rises early in bearing/roller damage
  Kurtosis,            // impulsiveness. Rises with localised defects
  HighBandEnergy,      // energy above the drum's own rotation harmonics
  SpectralCentroid,    // "brightness". Shifts up as metal starts knocking
  AmbientTemperature,  // machine surface temperature from the SHT40, °C
  Count
};

static const int HEALTH_V1_FEATURE_COUNT = 7;

inline const char* featureName(Feature f) {
  switch (f) {
    case Feature::CycleDuration:    return "cycle_duration";
    case Feature::SpinPeak:         return "spin_peak";
    case Feature::MeanVibration:    return "mean_vibration";
    case Feature::CrestFactor:      return "crest_factor";
    case Feature::Kurtosis:         return "kurtosis";
    case Feature::HighBandEnergy:   return "high_band_energy";
    case Feature::SpectralCentroid: return "spectral_centroid";
    case Feature::AmbientTemperature: return "ambient_temperature";
    default:                        return "unknown";
  }
}

// How much we trust an alert. This distinction is commercially important: a
// false Warning costs a customer a service call and costs you the account.
enum class Severity : uint8_t {
  None = 0,
  Advisory,  // "worth knowing" -- show in an app, do not push a notification
  Warning    // "act on this" -- push it, physical cause is well understood
};

inline const char* severityName(Severity s) {
  switch (s) {
    case Severity::Advisory: return "advisory";
    case Severity::Warning:  return "warning";
    default:                 return "none";
  }
}

struct Finding {
  Feature feature = Feature::Count;
  Severity severity = Severity::None;
  float baseline = 0.0f;
  float current = 0.0f;
  float absChange = 0.0f;   // signed, in the feature's own units
  float pctChange = 0.0f;   // signed, relative to baseline
  float z = 0.0f;           // robust standard scores from the reference
  // False when the baseline is too close to zero for a percentage to mean
  // anything (excess kurtosis, for example). Show absChange instead.
  bool pctMeaningful = false;
  const char* headline = "";
  const char* likelyCause = "";
  // Short, imperative, and fits in a phone notification.
  //
  // likelyCause runs to 200+ characters, which is right for an app or a Home
  // Assistant attribute and wrong for a push: iOS and Android collapse to about
  // two lines, so the actionable part gets truncated away and the alert becomes
  // useless exactly when it matters. The push uses this; the full explanation
  // stays in the MQTT payload.
  const char* action = "";
};

// ---------------------------------------------------------------------------
// One cycle's worth of measurements, handed over when a cycle completes
// ---------------------------------------------------------------------------
struct CycleFeatures {
  uint32_t durationSec = 0;
  float spinPeakRms = 0.0f;
  float meanRms = 0.0f;
  float crestFactor = 0.0f;
  float kurtosis = 0.0f;
  float highBandEnergy = 0.0f;
  float spectralCentroid = 0.0f;
  bool spectralValid = false;  // false if no high-rate burst was captured
  float ambientTempC = 0.0f;
  bool ambientTempValid = false;
};

struct HealthConfig {
  // Cycles of history before any finding is reported.
  uint32_t warmupCycles = 20;

  // Fast EWMA over recent cycles. Averaging several loads is what lifts a small
  // persistent drift above the large cycle-to-cycle noise of varying load sizes.
  // 0.30 gives an effective window of about 6 cycles.
  float fastAlpha = 0.30f;

  // A cycle counts as anomalous for a feature when |z| exceeds this.
  float zAdvisory = 2.5f;
  float zWarning = 4.0f;

  // Persistence gate: need `persistNeeded` of the last `persistWindow` cycles
  // to be anomalous in the same direction.
  uint32_t persistWindow = 8;
  uint32_t persistNeeded = 5;

  // Dryer duration creep is the highest-value, best-understood signal, so it
  // gets an absolute percentage rule as well as a statistical one.
  float durationAdvisoryPct = 0.15f;  // 15% longer than baseline
  float durationWarningPct = 0.30f;   // 30% longer

  // Ignore absurd cycles entirely (interrupted loads, sensor glitches).
  uint32_t minPlausibleSec = 240;
  uint32_t maxPlausibleSec = 4 * 3600;

  // ABSOLUTE noise floor per feature, in that feature's own units.
  //
  // This is not a tuning nicety, it is required for correctness. Some features
  // sit near zero -- excess kurtosis on a healthy machine hovers around 0.0 --
  // and for those, a scale estimate derived from the data collapses toward zero
  // too. Tiny meaningless wobbles then produce enormous z-scores and confident
  // nonsense. The simulation raised a "roller fault" 67 cycles before any fault
  // existed for exactly this reason.
  //
  // Each value below says: changes smaller than this are physically
  // uninteresting no matter how statistically unusual they look.
  float minSigma[static_cast<int>(Feature::Count)] = {
      0.50f,   // CycleDuration    minutes
      0.020f,  // SpinPeak         m/s^2
      0.020f,  // MeanVibration    m/s^2
      0.150f,  // CrestFactor      dimensionless (healthy ~3)
      0.500f,  // Kurtosis         dimensionless, sits near 0
      0.005f,  // HighBandEnergy   fraction of total
      2.000f,  // SpectralCentroid Hz
      1.000f,  // AmbientTemperature °C
  };
};

// ---------------------------------------------------------------------------
// Per-feature tracker
// ---------------------------------------------------------------------------
struct FeatureTracker {
  // Reference established during warm-up, then locked. `slow` keeps its name so
  // callers can keep treating it as "the baseline".
  float slow = 0.0f;         // reference mean (locked after warm-up)
  float meanAbsDev = 0.0f;   // reference mean absolute deviation (locked)
  float fast = 0.0f;         // EWMA of recent cycles
  uint32_t refCount = 0;     // cycles accumulated into the reference
  uint16_t history = 0;      // bitmask, 1 = anomalous high
  uint16_t historyLow = 0;   // bitmask, 1 = anomalous low
  bool referenceLocked = false;
  bool frozen = false;       // set once flagged, purely informational now
  bool primed = false;
  float minSigma = 0.0f;     // absolute noise floor, set from HealthConfig

  // 1/0.7979 -- converts mean absolute deviation to a sigma estimate for
  // normally distributed data. Using MAD rather than variance keeps one duvet
  // from inflating the scale estimate and blinding us for weeks.
  static constexpr float kMadToSigma = 1.2533f;

  float sigma() const {
    float s = meanAbsDev * kMadToSigma;
    // Relative floor: guards very steady features.
    const float relFloor = std::fabs(slow) * 0.02f + 1e-6f;
    if (s < relFloor) s = relFloor;
    // Absolute floor: guards features that legitimately sit near zero, where a
    // data-derived scale estimate collapses and every wobble looks significant.
    if (s < minSigma) s = minSigma;
    return s;
  }

  // Standard error of the fast EWMA, not of a single cycle. For an EWMA of
  // independent samples, var = sigma^2 * alpha/(2-alpha). At alpha=0.30 this is
  // about 0.42 * sigma, so averaging six loads buys us roughly 2.4x sensitivity
  // over judging a single load. That factor is what makes slow drift visible.
  float standardError(float fastAlpha) const {
    return sigma() * std::sqrt(fastAlpha / (2.0f - fastAlpha));
  }

  float z(float fastAlpha) const {
    return (fast - slow) / standardError(fastAlpha);
  }

  float pctChange() const {
    if (std::fabs(slow) < 1e-6f) return 0.0f;
    return (fast - slow) / slow;
  }

  void update(float value, const HealthConfig& cfg) {
    if (!primed) {
      primed = true;
      fast = value;
    } else {
      fast += cfg.fastAlpha * (value - fast);
    }

    if (!referenceLocked) {
      // Running mean and running mean-absolute-deviation over the warm-up.
      ++refCount;
      const float delta = value - slow;
      slow += delta / static_cast<float>(refCount);
      meanAbsDev += (std::fabs(delta) - meanAbsDev) / static_cast<float>(refCount);
      if (refCount >= cfg.warmupCycles) referenceLocked = true;
    }
  }

  void pushOutcome(bool high, bool low) {
    history = static_cast<uint16_t>((history << 1) | (high ? 1u : 0u));
    historyLow = static_cast<uint16_t>((historyLow << 1) | (low ? 1u : 0u));
  }

  static uint32_t popcount(uint16_t v) {
    uint32_t n = 0;
    while (v) {
      n += v & 1u;
      v >>= 1;
    }
    return n;
  }

  uint32_t recentHigh(uint32_t window) const {
    const uint16_t mask = static_cast<uint16_t>((1u << window) - 1u);
    return popcount(static_cast<uint16_t>(history & mask));
  }

  uint32_t recentLow(uint32_t window) const {
    const uint16_t mask = static_cast<uint16_t>((1u << window) - 1u);
    return popcount(static_cast<uint16_t>(historyLow & mask));
  }
};

// ---------------------------------------------------------------------------
// Monitor
// ---------------------------------------------------------------------------
class HealthMonitor {
 public:
  static constexpr int kMaxFindings = 4;

  struct Report {
    uint32_t cyclesObserved = 0;
    bool warmedUp = false;
    int findingCount = 0;
    Finding findings[kMaxFindings];
  };

  explicit HealthMonitor(const HealthConfig& cfg, bool isDryer)
      : cfg_(cfg), isDryer_(isDryer) {
    for (int i = 0; i < static_cast<int>(Feature::Count); ++i) {
      trackers_[i].minSigma = cfg_.minSigma[i];
    }
  }

  uint32_t cyclesObserved() const { return cycles_; }
  bool warmedUp() const { return cycles_ >= cfg_.warmupCycles; }
  uint32_t warmupTarget() const { return cfg_.warmupCycles; }
  const FeatureTracker& tracker(Feature f) const {
    return trackers_[static_cast<int>(f)];
  }

  // Restore/persist baselines across reboots so a power blip doesn't erase
  // months of learning. main.cpp maps this onto ESP32 NVS.
  struct Persisted {
    uint32_t cycles;
    FeatureTracker trackers[static_cast<int>(Feature::Count)];
    Severity reported[static_cast<int>(Feature::Count)];
  };
  struct PersistedV1 {
    uint32_t cycles;
    FeatureTracker trackers[HEALTH_V1_FEATURE_COUNT];
    Severity reported[HEALTH_V1_FEATURE_COUNT];
  };
  Persisted save() const {
    Persisted p;
    p.cycles = cycles_;
    for (int i = 0; i < static_cast<int>(Feature::Count); ++i) {
      p.trackers[i] = trackers_[i];
      p.reported[i] = reported_[i];
    }
    return p;
  }
  void restore(const Persisted& p) {
    cycles_ = p.cycles;
    for (int i = 0; i < static_cast<int>(Feature::Count); ++i) {
      trackers_[i] = p.trackers[i];
      reported_[i] = p.reported[i];
    }
  }
  void restore(const PersistedV1& p) {
    cycles_ = p.cycles;
    for (int i = 0; i < HEALTH_V1_FEATURE_COUNT; ++i) {
      trackers_[i] = p.trackers[i];
      reported_[i] = p.reported[i];
    }
  }

  // Call when the user says they've fixed it (cleaned the vent, relevelled the
  // machine). Unfreezes the baseline and relearns from current behaviour, so a
  // genuine repair silences the alert instead of it nagging forever.
  void acknowledge(Feature f) {
    const int i = static_cast<int>(f);
    FeatureTracker& t = trackers_[i];
    t.frozen = false;
    t.history = 0;
    t.historyLow = 0;
    // Re-open the reference so it relearns over the next warm-up window.
    t.referenceLocked = false;
    t.refCount = 0;
    t.slow = t.fast;
    t.meanAbsDev = 0.0f;
    reported_[i] = Severity::None;
  }

  void acknowledgeAll() {
    for (int i = 0; i < static_cast<int>(Feature::Count); ++i) {
      acknowledge(static_cast<Feature>(i));
    }
  }

  Report addCycle(const CycleFeatures& f) {
    Report rep;

    if (f.durationSec < cfg_.minPlausibleSec ||
        f.durationSec > cfg_.maxPlausibleSec) {
      rep.cyclesObserved = cycles_;
      rep.warmedUp = cycles_ >= cfg_.warmupCycles;
      return rep;  // implausible cycle, learn nothing from it
    }

    ++cycles_;

    const float durationMin = f.durationSec / 60.0f;
    ingest(Feature::CycleDuration, durationMin);
    ingest(Feature::SpinPeak, f.spinPeakRms);
    ingest(Feature::MeanVibration, f.meanRms);
    if (f.spectralValid) {
      ingest(Feature::CrestFactor, f.crestFactor);
      ingest(Feature::Kurtosis, f.kurtosis);
      ingest(Feature::HighBandEnergy, f.highBandEnergy);
      ingest(Feature::SpectralCentroid, f.spectralCentroid);
    }
    if (f.ambientTempValid) {
      ingest(Feature::AmbientTemperature, f.ambientTempC);
    }

    rep.cyclesObserved = cycles_;
    rep.warmedUp = cycles_ >= cfg_.warmupCycles;
    if (!rep.warmedUp) return rep;

    evaluate(rep);
    return rep;
  }

 private:
  void ingest(Feature feat, float value) {
    FeatureTracker& t = trackers_[static_cast<int>(feat)];
    t.update(value, cfg_);
    if (!t.primed || !t.referenceLocked) return;
    const float z = t.z(cfg_.fastAlpha);
    t.pushOutcome(z > cfg_.zAdvisory, z < -cfg_.zAdvisory);
  }

  // Physical interpretation. This mapping is where domain knowledge lives, and
  // it is what separates a useful alert from "anomaly score 0.83".
  void interpret(Feature feat, bool rising, Finding& out) const {
    switch (feat) {
      case Feature::CycleDuration:
        if (rising) {
          out.headline = isDryer_ ? "Taking longer to dry"
                                  : "Cycles running longer than usual";
          out.likelyCause =
              isDryer_ ? "Restricted airflow (lint trap, vent duct or exterior "
                         "flap) is the usual cause. A weakening heating element "
                         "or thermostat is the next thing to check."
                       : "Slow fill from a partly closed valve or clogged inlet "
                         "screen, or a drain restriction extending the cycle.";
          out.action = isDryer_ ? "Check the lint trap and vent duct."
                                : "Check the water inlet screens.";
        } else {
          out.headline = "Cycles finishing early";
          out.likelyCause =
              "Cycles ending sooner than normal can mean loads are being "
              "interrupted, or a sensor-dry control is cutting out early.";
          out.action = "Check whether loads are being stopped early.";
        }
        break;
      case Feature::SpinPeak:
        out.headline = rising ? "Vibrating harder than usual"
                              : "Vibrating less than usual";
        out.likelyCause =
            rising ? "Check levelling feet first, they loosen over time. Then "
                     "worn suspension (shock absorbers or struts on a "
                     "front-loader), worn drum support rollers on a dryer, or a "
                     "loose counterweight."
                   : "Reduced vibration can mean the drum is not reaching full "
                     "speed, pointing at a slipping belt or a motor problem.";
        out.action = rising ? "Check the levelling feet first."
                            : "Check the drive belt.";
        break;
      case Feature::MeanVibration:
        out.headline = rising ? "Overall vibration trending up"
                              : "Overall vibration trending down";
        out.likelyCause =
            "A broad shift in vibration level usually follows the machine "
            "moving, an unlevel floor, or general wear in the drive system.";
        out.action = "Check the machine is level and hasn't shifted.";
        break;
      case Feature::CrestFactor:
        out.headline = "Knocking or impact noise developing";
        out.likelyCause =
            "Rising crest factor means short sharp impacts rather than smooth "
            "motion, the classic early sign of a flat-spotted drum roller, a "
            "spalled bearing, or something loose inside the drum.";
        out.action = "Listen for knocking; worth a service check.";
        break;
      case Feature::Kurtosis:
        out.headline = "Impulsive vibration developing";
        out.likelyCause =
            "Rising kurtosis points at a localised mechanical defect, typically "
            "a bearing or roller, before it becomes audible.";
        out.action = "Early bearing or roller wear; monitor it.";
        break;
      case Feature::HighBandEnergy:
        out.headline = "New high-frequency vibration";
        out.likelyCause =
            "Energy appearing above the drum's normal rotation harmonics "
            "suggests bearing or motor wear rather than a balance problem.";
        out.action = "Possible bearing or motor wear.";
        break;
      case Feature::SpectralCentroid:
        out.headline = "Vibration character has changed";
        out.likelyCause =
            "The mix of frequencies has shifted, which usually accompanies wear "
            "somewhere in the drive train.";
        out.action = "Worth a look at the drive train.";
        break;
      case Feature::AmbientTemperature:
        out.headline = "Machine temperature has shifted";
        out.likelyCause =
            "A sustained temperature change can follow a seasonal room change "
            "or a change in how the machine is used.";
        out.action = "Check the machine and its surroundings.";
        break;
      default:
        out.headline = "Unusual behaviour";
        out.likelyCause = "";
        out.action = "";
        break;
    }
  }

  void evaluate(Report& rep) {
    for (int i = 0; i < static_cast<int>(Feature::Count); ++i) {
      if (rep.findingCount >= kMaxFindings) break;

      FeatureTracker& t = trackers_[i];
      if (!t.primed || !t.referenceLocked) continue;

      const Feature feat = static_cast<Feature>(i);
      const uint32_t hi = t.recentHigh(cfg_.persistWindow);
      const uint32_t lo = t.recentLow(cfg_.persistWindow);

      const bool persistentHigh = hi >= cfg_.persistNeeded;
      const bool persistentLow = lo >= cfg_.persistNeeded;
      if (!persistentHigh && !persistentLow) continue;

      const float z = t.z(cfg_.fastAlpha);
      const float pct = t.pctChange();

      Severity sev = Severity::Advisory;

      if (feat == Feature::CycleDuration && persistentHigh) {
        // Duration creep has a clear physical cause and a clear remedy, so it
        // is allowed to escalate to Warning on the percentage rule alone.
        if (pct >= cfg_.durationWarningPct) {
          sev = Severity::Warning;
        } else if (pct >= cfg_.durationAdvisoryPct) {
          sev = Severity::Advisory;
        } else {
          continue;  // statistically odd but physically trivial, stay quiet
        }
      } else {
        // Everything else needs a much stronger statistical case before we are
        // willing to tell someone to call a technician.
        if (std::fabs(z) >= cfg_.zWarning && hi + lo >= cfg_.persistWindow - 1) {
          sev = Severity::Warning;
        } else {
          sev = Severity::Advisory;
        }
      }

      // Freeze so the baseline cannot absorb the fault and go quiet.
      t.frozen = true;

      // Report only on first occurrence or genuine escalation. Without this the
      // user gets the same "taking longer to dry" push after every single load,
      // which trains them to ignore it.
      if (sev <= reported_[i]) continue;
      reported_[i] = sev;

      Finding& fnd = rep.findings[rep.findingCount++];
      fnd.feature = feat;
      fnd.severity = sev;
      fnd.baseline = t.slow;
      fnd.current = t.fast;
      fnd.absChange = t.fast - t.slow;
      fnd.pctChange = pct;
      fnd.z = z;
      // A percentage is only meaningful when the baseline is comfortably away
      // from zero relative to the feature's own noise floor.
      fnd.pctMeaningful = std::fabs(t.slow) > 4.0f * t.minSigma;
      interpret(feat, persistentHigh, fnd);
    }
  }

  HealthConfig cfg_;
  bool isDryer_;
  uint32_t cycles_ = 0;
  FeatureTracker trackers_[static_cast<int>(Feature::Count)];
  Severity reported_[static_cast<int>(Feature::Count)] = {};
};

}  // namespace laundry
