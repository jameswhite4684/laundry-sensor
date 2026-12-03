# Power-source & Mode — honest device status

**Status:** planned. The *display* half is being done by Claude in the tabbed-UI
rework of `netserver.h` (`hIndex`). The *firmware* half (status fields + the
optional probe) is open for whoever picks this up next. **Do not double-edit
`hIndex`'s power line** — coordinate so the two halves meet.

## Problem
`netserver.h` `hIndex` renders the Power field as:
```c
if (batt < 0) -> "USB"   else -> "<pct>%"
```
`batt < 0` (`batteryPct_ == -1`) is the **fuel-gauge-read-failed** sentinel
(`fuelGaugeOk == false`), NOT a USB-present signal. So a unit whose MAX17048
fails to read prints **"USB"** even on battery. Observed on **f64a80** (dryer),
whose MAX17048 returns `-1` repeatedly (`battery:-1` in `/api/status`, blank
`temp_delta` on the same wake). Two different conditions — "on USB" vs "can't
read the battery" — are collapsed into one wrong label.

## Hardware constraints (from `config.h`)
- The Adafruit ESP32-C6 Feather has **no VBUS-sense pin wired to an ADC**. There
  is no direct "USB present" line to read.
- External power is therefore **inferred from charge rate**: `main.cpp` (~L988)
  reads `fuelGauge.chargeRate()` and sets `rtc.onExternalPower`
  (`> +0.5 %/hr` -> external, `< -0.5 %/hr` -> battery, ambiguous -> keep last).
  The thermal "charging + hot" alarm already gates on this.
- Blind spots: (a) a FULL battery on USB charges at ~0 %/hr, indistinguishable
  from idle; (b) when the gauge fails (`fuelGaugeOk == false`), BOTH the battery%
  and `onExternalPower` go blind. f64a80 is in case (b) right now.

## Two separate things to show
1. **Mode** — compile-time `POWER_MODE` (`0` = Mains/continuous,
   `1` = Battery/deep-sleep). 100% certain, never inferred. (`wakes == 0` is a
   runtime proxy, but the macro is authoritative.)
2. **Power source** — best-effort: `Battery <pct>%` / `External / charging` /
   `Gauge not reading`. From `rtc.onExternalPower` + `fuelGaugeOk`.
   **Never "USB" for a failed read.**

## Required changes
### status.h (`buildStatusJson`) + both callers (netserver.h, portal.h)
Add three fields (keep existing `battery`, still `-1` on failure):
- `"mode": 0|1` — from `POWER_MODE`.
- `"external": true|false` — `rtc.onExternalPower`.
- `"gauge_ok": true|false` — the `fuelGaugeOk` the caller already computes
  (thread it in; today only `batteryPct` is passed, which can't cleanly tell the
  page "-1 = failed" apart from anything else).
Verify the additions still fit `body[1024]` (it is near-full); bump if needed.

### Display (page / hIndex) — Claude is doing this in the UI rework
- Mode: `POWER_MODE==0 ? "Mains (continuous)" : "Battery (deep-sleep)"`.
- Power source:
  `!gauge_ok ? "Gauge not reading" : external ? "External / charging (<pct>%)" : "Battery <pct>%"`.

## Optional, bench-gated: a gauge-independent USB probe
The ESP32-C6 USB-Serial/JTAG peripheral exposes a **bus-connected status**
(ESP-IDF `usb_serial_jtag_is_connected()`, or the peripheral's frame/connection
status bit). This is a direct "USB bus powered/connected" signal that **does not
depend on the fuel gauge** — exactly what is wanted given f64a80's flaky MAX17048.

**A bench test is the gate before committing anything:**
- Does the bit assert on a plain USB **charger** (power-only, no host), or only
  when plugged into a **computer**?
  - Trips on a charger -> use it as the authoritative external-power source; feed
    it into `rtc.onExternalPower` (replacing/augmenting the charge-rate
    inference). Immune to gauge failure.
  - Only a host -> partial signal; keep charge-rate as primary and use the JTAG
    bit as confirmation.
- Deep sleep: the USB peripheral is off/irrelevant while the unit sleeps, so this
  is meaningful in mode 0 / while awake only. Battery-mode external detection
  stays charge-rate-based.
- Record the bench result at commit.

**Secondary benefit:** a gauge-independent USB-present signal also hardens the
thermal "charging + hot" alarm, which today gates on `onExternalPower` and goes
blind whenever the gauge does (the f64a80 case). Worth speccing jointly with
thermal.

## Related hardware issue (not this change)
f64a80's MAX17048 returning `-1` twice is a solder/I2C reliability problem to run
down before pilot. It disables battery% AND the charge-rate external inference on
that unit regardless of this display fix — the same assembly-reliability pattern
as the two intermittent accelerometers (DW-02, e58484).

## Tests
- C6 build in battery and mode-0.
- Display logic: `gauge_ok=false` -> "Gauge not reading" (NOT "USB");
  `external=true` -> charging; valid -> "<pct>%".
- `/api/status` JSON still fits `body[1024]`.
