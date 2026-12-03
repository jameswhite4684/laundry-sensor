// SHT40 temperature and humidity sensor.
#pragma once

#include <math.h>
#include <stddef.h>
#include <stdint.h>

#ifdef ARDUINO
#include <Arduino.h>
#include <Wire.h>
#endif

namespace laundry {

static const uint8_t SHT40_I2C_ADDRESS = 0x44;
static const uint8_t SHT40_HIGH_PRECISION_COMMAND = 0xFD;
static const uint32_t SHT40_MEASUREMENT_DELAY_MS = 10;

struct Sht40Reading {
  int16_t tempCentiC;
  uint16_t humidityCentiPct;
};

inline uint8_t sht40Crc8(const uint8_t* data, size_t length) {
  uint8_t crc = 0xFF;
  for (size_t i = 0; i < length; ++i) {
    crc ^= data[i];
    for (uint8_t bit = 0; bit < 8; ++bit) {
      crc = (crc & 0x80) ? static_cast<uint8_t>((crc << 1) ^ 0x31)
                         : static_cast<uint8_t>(crc << 1);
    }
  }
  return crc;
}

inline bool sht40DecodeMeasurement(const uint8_t bytes[6],
                                   Sht40Reading& reading) {
  if (sht40Crc8(bytes, 2) != bytes[2] ||
      sht40Crc8(bytes + 3, 2) != bytes[5]) {
    return false;
  }

  const uint16_t rawTemp =
      static_cast<uint16_t>((uint16_t(bytes[0]) << 8) | bytes[1]);
  const uint16_t rawHumidity =
      static_cast<uint16_t>((uint16_t(bytes[3]) << 8) | bytes[4]);

  const float tempC = -45.0f + 175.0f * rawTemp / 65535.0f;
  float humidityPct = -6.0f + 125.0f * rawHumidity / 65535.0f;
  if (humidityPct < 0.0f) humidityPct = 0.0f;
  if (humidityPct > 100.0f) humidityPct = 100.0f;

  reading.tempCentiC = static_cast<int16_t>(lroundf(tempC * 100.0f));
  reading.humidityCentiPct =
      static_cast<uint16_t>(lroundf(humidityPct * 100.0f));
  return true;
}

// Wire-like interface keeps the transaction testable without Arduino headers.
template <typename WireType, typename DelayFunction>
inline bool sht40Measure(WireType& wire, DelayFunction wait,
                         Sht40Reading& reading) {
  wire.beginTransmission(SHT40_I2C_ADDRESS);
  wire.write(SHT40_HIGH_PRECISION_COMMAND);
  if (wire.endTransmission() != 0) return false;

  wait(SHT40_MEASUREMENT_DELAY_MS);
  if (wire.requestFrom(SHT40_I2C_ADDRESS, static_cast<uint8_t>(6)) != 6) {
    return false;
  }

  uint8_t bytes[6];
  for (uint8_t i = 0; i < sizeof(bytes); ++i) {
    if (wire.available() <= 0) return false;
    const int value = wire.read();
    if (value < 0) return false;
    bytes[i] = static_cast<uint8_t>(value);
  }
  return sht40DecodeMeasurement(bytes, reading);
}

#ifdef ARDUINO
class Sht40 {
 public:
  bool begin() {
    valid_ = false;
    return read();
  }

  bool read() {
    Sht40Reading next = {};
    if (!sht40Measure(Wire, [](uint32_t ms) { delay(ms); }, next)) {
      valid_ = false;
      return false;
    }
    reading_ = next;
    valid_ = true;
    return true;
  }

  bool valid() const { return valid_; }
  const Sht40Reading& reading() const { return reading_; }

 private:
  Sht40Reading reading_ = {};
  bool valid_ = false;
};
#endif

}  // namespace laundry
