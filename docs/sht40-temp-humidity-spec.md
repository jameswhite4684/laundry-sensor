# SHT40 temperature and humidity

## Purpose

Add absolute sensor-surface temperature and relative humidity measurements for
cycle records and health trends. Keep the LIS3DH `tempDelta` measurement as-is:
it is a relative raw-count value, not an absolute temperature.

## Sensor protocol

- I2C address: `0x44`.
- High-precision measurement command: `0xFD`.
- Wait at least 10 ms after the command before reading six bytes.
- Verify each two-byte measurement word with the SHT40 CRC-8 (polynomial
  `0x31`, initial value `0xFF`).
- Convert raw temperature to °C using `-45 + 175 * raw / 65535`.
- Convert raw humidity to percent using `-6 + 125 * raw / 65535`, clamped to
  0–100%.
- A successful `begin()` requires a complete CRC-valid measurement; an I2C ACK
  alone is not evidence that the sensor works.

Temperature and humidity are stored as centi-units. Invalid reads do not enter
cycle aggregates, health baselines, or valid ambient fields.

## Sampling and cycle data

- In power mode 0, sample while the detector is Running.
- In power mode 1, sample once per wake, preserve the per-cycle sum and count
  in RTC memory, and average them when the cycle closes. The measurement wait
  is honored before returning to other work.
- Add the cycle-average temperature and humidity to `CycleRecord`; the
  `DL_FLAG_AMBIENT_VALID` flag marks both as valid.
- Include validity and nullable absolute readings in `/api/status`, and ambient
  validity, `ambient_temp_c`, and `humidity_pct` columns in `/api/log.csv`.
- Feed absolute temperature to health monitoring only when a valid measurement
  exists. Do not remove or reinterpret LIS3DH `tempDelta`.

## Flash compatibility

Increment `DATALOG_MAGIC` to v2 and preserve the 64-byte ring slot. New records
use a v2 storage structure; the reader must continue decoding v1 records, with
ambient validity clear for legacy data. Do not reformat or erase the existing
ring as part of this feature.

## Scope exclusions

This feature does not persist separate sensor state to NVS, sample outside the
specified power-mode windows, or change the live vibration/detection path. It
does not implement the absolute charge-temperature alarm follow-up in
`thermal_alarm.h`.
