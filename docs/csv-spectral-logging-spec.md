# CSV / MQTT spectral export — reset-order logging bug

**Status:** open, ready to implement. Detection and the health decisions are
correct; this is **export-only**. Found 1 Dec 2026 on DW-01 (f64a80).

## Symptom
Every logged `CycleRecord` has `mean_rms = 0`, `spectral_valid` clear, and
`crest/kurtosis/high_band/centroid = 0`, in ALL power modes — even on cycles
where `/api/diag.txt` shows real bursts, a learned baseline, and a fired finding
(e.g. `[health] warning ... spectral_centroid baseline 246.13 -> 106.61, z -6.0`).
The MQTT `T_RECORD` JSON is zeroed the same way. `healthSeverity` logs correctly.

## Root cause (main.cpp)
Order inside `onCycleFinished()`:
1. `healthOnCycleFinished(durationSec)` (def ~L724):
   - builds `cf` from the live globals (`cycleRmsSum/Count`, `haveBurstFeatures`,
     `burstCrest/Kurtosis/HighBand/Centroid`) — all valid here;
   - `health->addCycle(cf)` -> fires the real finding;
   - computes `lastHealthSeverity`;
   - **calls `healthResetCycle()` (~L762)**, zeroing `cycleRmsSum`,
     `cycleRmsCount`, `haveBurstFeatures`.
2. `logCycle(...)` (def ~L2674) runs next and reads the SAME globals (~L2735):
   - `r.meanRms = cycleRmsCount ? sum/count : 0` -> count is 0 -> `0`;
   - `if (haveBurstFeatures) { r.crest=...; r.flags |= DL_FLAG_SPECTRAL_VALID; }`
     -> false -> spectral columns stay 0, flag never set.

`lastHealthSeverity` survives only because it is a separate holder that
`healthResetCycle()` does not clear. The spectral features were never given the
same carry.

## Fix (preferred: mirror the severity carry)
In `healthOnCycleFinished()`, BEFORE `healthResetCycle()`, stash the exported
numbers into file-scope holders:
```
static float lastMeanRms = 0.0f;
static bool  lastSpectralValid = false;
static float lastCrest = 0, lastKurtosis = 0, lastHighBand = 0, lastCentroid = 0;
```
Set them from `cf` where `lastHealthSeverity` is set:
```
lastMeanRms = cf.meanRms;
lastSpectralValid = cf.spectralValid;
if (cf.spectralValid) { lastCrest=cf.crestFactor; lastKurtosis=cf.kurtosis;
                        lastHighBand=cf.highBandEnergy; lastCentroid=cf.spectralCentroid; }
```
Then in `logCycle()` replace the live-global reads (~L2735) with the holders:
```
r.meanRms = lastMeanRms;
if (lastSpectralValid) { r.crest=lastCrest; r.kurtosis=lastKurtosis;
  r.highBand=lastHighBand; r.centroid=lastCentroid; r.flags |= DL_FLAG_SPECTRAL_VALID; }
```
Reset these holders wherever `lastHealthSeverity` is reset, so a cycle that
captured no burst logs honest zeros with the flag clear.

Alternative: move `healthResetCycle()` out of `healthOnCycleFinished()` to the
end of `onCycleFinished()` AFTER `logCycle()`. Simpler, but first confirm the
`POWER_MODE==1` RTC save of `cycleRmsSum/Count/haveBurstFeatures` (~L1635) still
sees the values it expects before the reset. The stash avoids that question and
matches the existing `lastHealthSeverity` pattern.

## Test
Add a HEALTH suite case: drive a cycle that triggers >= 1 burst, finish it,
assert the logged record has `DL_FLAG_SPECTRAL_VALID` set and non-zero
`meanRms/crest/centroid`; and that a no-burst cycle logs them zero with the flag
clear. Check `/api/log.csv` and the `T_RECORD` JSON both carry the values.
Build C6 in battery and mode-0.

## Do not
Do not "fix" this by touching detection or baselines — both are correct. Do NOT
reset DW-01's baseline; it is real and currently flagging a live drive-train
finding.
