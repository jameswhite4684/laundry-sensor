# SHT40 temperature + humidity — firmware integration

**Status:** ready to implement. Hardware is the **Adafruit SHT40 (PID 4885)**,
STEMMA QT, **I2C 0x44** — daisy-chained off the LIS3DH's spare QT port. No address
conflict (0x18 accel, 0x36 fuel gauge). Implements the `HEALTH.md` section 7
temperature item (clogged vent vs failing element) and the `FUTURE.md`
"temperature sensor".

## Hardware context
- **Always powered.** Board mod 2 (`PARTS.md`) ties the QT red line to always-on
  3.3 V, so the SHT40 is up during deep sleep and readable immediately on each
  wake. Idle draw is sub-microamp, negligible against the ~20 uA sleep budget.
- I2C 0x44 (SHT4x default), shares SDA(19)/SCL(18) with the LIS3DH and MAX17048.

## Driver (new: `src/sensing/sht40.h`)
No Adafruit library needed; the SHT40 is a 2-command part:
- Measure: write `0xFD` (high precision), wait ~10 ms, read 6 bytes
  (temp MSB/LSB/CRC, RH MSB/LSB/CRC). Optional soft reset `0x94` + ~1 ms at init.
- **Verify CRC-8** (poly 0x31, init 0xFF) on each pair. On CRC or NAK failure,
  return invalid -- do NOT invent a value (the "answers before it can measure"
  rule at the top of `DEVNOTES.md`).
- Convert: `T_C = -45 + 175 * raw/65535`; `RH = -6 + 125 * raw/65535`, clamp 0..100.
- `begin()` marks the sensor present only after a **successful measurement**
  (plausible reading), not a bare I2C ACK -- same lesson as the fuel gauge.

## Reading -- BOTH power modes
Temperature matters DURING a running cycle (a hot panel means a restricted vent),
so capture it while the machine runs, not at an arbitrary idle moment.

- **Mode 0 (mains, continuous):** read in the service loop each tick while
  `state == Running`; track the cycle's peak temperature and the humidity. Write
  at cycle close in `logCycle()`.
- **Mode 1 (battery, deep-sleep):** read once per wake in `batteryWake()` while
  the cycle is active. Each wake is a reboot, so persist the running values in RTC
  (e.g. `rtc.cycleTempMaxC`, `rtc.cycleRh`) alongside `cycleRmsSum`, and write them
  at cycle close. Sensor is always powered, so no power-up delay -- just honor the
  ~10 ms measurement wait.
- If the SHT40 is absent or a read fails, report temp/humidity as **unknown via a
  validity flag**, not a sentinel -- same pattern as `DL_FLAG_RF_VALID` /
  `DL_FLAG_TEMP_VALID`.

## Record / status / CSV
- Add to `CycleRecord`: absolute temp (`int16_t` centi-C, 2345 = 23.45 C) and
  humidity (`uint8_t` %), guarded by a new `DL_FLAG_AMBIENT_VALID`.
- **Bump `DATALOG_MAGIC` and add the compatibility reader.** Adding fields shears
  the ring against existing records -- see the `DEVNOTES.md` data-record
  compatibility section. (`FUTURE.md` claims ~9 reserved bytes; `DEVNOTES` says the
  last 9 were spent on 27 Sep -- reconcile against the actual struct; if there is
  no room, the magic bump + migration is mandatory, not optional.)
- Add temp + humidity (+ validity) to `/api/status` JSON and the `/api/log.csv`
  header and columns.
- **Keep** the existing LIS3DH relative `tempDelta` column -- it is a different
  signal; the SHT40 is the new *absolute ambient*.

## Health use (`HEALTH.md` section 7)
Feed absolute temperature into the health monitor as an additional cycle feature:
a vent restriction raises running temperature, a failing element lowers it. Treat
it like the other features (baseline + deviation) and **gate findings on actually
having real data** -- the lesson from the spectral false-finding episode; never
fire off a feature that is not present. Humidity is context (seasonal dry-time
drift, per the `health.h` comment), useful for normalizing, not a fault signal on
its own.

## Optional, MODE 1 ONLY: absolute charge-temp alarm (separate PR)
The charge-temperature alarm is already `#if POWER_MODE == 1` (battery-charging
safety). Today it is RELATIVE and uncalibrated (LIS3DH delta vs coldest-ever). The
SHT40 gives real degrees, so in mode 1 the alarm can gate on an **absolute ceiling**
(e.g. panel/cell > ~45 C while charging) instead of a relative guess -- a genuinely
better safety signal, and the charger-disable is still only a warning (solder
jumper, no GPIO). **This touches `thermal_alarm.h` / the thermal path the other
agent has been in, so land it as a separate PR after the core logging**, and keep
the relative path as the fallback for units with no SHT40.

## Tests
- `test/test_sht40.cpp`: CRC verify (good + corrupted), raw->C/RH conversion at
  known points, invalid-on-NAK.
- Record round-trip with the new fields, plus a magic-bump compatibility test (an
  old record reads without ambient fields; a new one carries them).
- Build C6 in battery and mode-0.

## Do not
- Do not read before the ~10 ms measurement completes (stale/garbage).
- Do not invent a temperature on a failed read -- flag it invalid.
- Do not fold the charge-temp-alarm change into the core-logging PR.
