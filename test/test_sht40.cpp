#include "sensing/sht40.h"

#include <cstdio>
#include <cstring>

using namespace laundry;

static int checks = 0;
static int failures = 0;

static void check(bool condition, const char* message) {
  ++checks;
  std::printf("  [%s] %s\n", condition ? "PASS" : "FAIL", message);
  if (!condition) ++failures;
}

struct FakeWire {
  uint8_t response[6] = {};
  int readIndex = 0;
  int endStatus = 0;
  int responseLength = 6;
  uint8_t address = 0;
  uint8_t command = 0;
  bool requested = false;

  void beginTransmission(uint8_t addr) { address = addr; }
  size_t write(uint8_t value) { command = value; return 1; }
  uint8_t endTransmission() { return static_cast<uint8_t>(endStatus); }
  uint8_t requestFrom(uint8_t addr, uint8_t length) {
    requested = true;
    address = addr;
    readIndex = 0;
    return static_cast<uint8_t>(responseLength < length ? responseLength
                                                        : length);
  }
  int available() const { return responseLength - readIndex; }
  int read() {
    return readIndex < responseLength ? response[readIndex++] : -1;
  }
};

static void setWord(uint8_t* bytes, uint16_t value) {
  bytes[0] = static_cast<uint8_t>(value >> 8);
  bytes[1] = static_cast<uint8_t>(value);
  bytes[2] = sht40Crc8(bytes, 2);
}

static void testCrcAndConversion() {
  check(sht40Crc8(reinterpret_cast<const uint8_t*>("\xBE\xEF"), 2) == 0x92,
        "CRC-8 matches the Sensirion 0xBEEF check vector");

  uint8_t bytes[6];
  setWord(bytes, 0x6666);
  setWord(bytes + 3, 0x8000);
  Sht40Reading reading = {-1, 0};
  check(sht40DecodeMeasurement(bytes, reading),
        "valid temperature and humidity CRCs decode");
  check(reading.tempCentiC == 2500,
        "temperature converts to centi-degrees C");
  check(reading.humidityCentiPct == 5650,
        "humidity converts to centi-percent RH");

  setWord(bytes, 0);
  setWord(bytes + 3, 0xFFFF);
  check(sht40DecodeMeasurement(bytes, reading) &&
            reading.tempCentiC == -4500 &&
            reading.humidityCentiPct == 10000,
        "temperature conversion and humidity clamping cover endpoints");

  bytes[2] ^= 0x01;
  const Sht40Reading before = reading;
  check(!sht40DecodeMeasurement(bytes, reading) &&
            reading.tempCentiC == before.tempCentiC &&
            reading.humidityCentiPct == before.humidityCentiPct,
        "bad CRC rejects the sample without changing the output");
}

static void testBusTransaction() {
  FakeWire wire;
  setWord(wire.response, 0x6666);
  setWord(wire.response + 3, 0x8000);
  Sht40Reading reading = {};
  uint32_t waited = 0;
  const bool ok = sht40Measure(
      wire, [&](uint32_t ms) { waited = ms; }, reading);
  check(ok && wire.address == SHT40_I2C_ADDRESS &&
            wire.command == SHT40_HIGH_PRECISION_COMMAND,
        "driver uses address 0x44 and the 0xFD high-precision command");
  check(waited == SHT40_MEASUREMENT_DELAY_MS,
        "driver waits the required conversion interval before reading");

  FakeWire nack;
  nack.endStatus = 2;
  waited = 0;
  reading = {123, 456};
  check(!sht40Measure(nack, [&](uint32_t ms) { waited = ms; }, reading) &&
            !nack.requested && waited == 0 &&
            reading.tempCentiC == 123 &&
            reading.humidityCentiPct == 456,
        "I2C NAK fails the measurement and does not invent a reading");

  FakeWire shortRead;
  shortRead.responseLength = 5;
  check(!sht40Measure(shortRead, [](uint32_t) {}, reading),
        "short I2C response is invalid");
}

int main() {
  std::printf("\n=== SHT40 measurement ===\n\n");
  testCrcAndConversion();
  testBusTransaction();
  std::printf("\n%d checks, %d failures\n", checks, failures);
  return failures ? 1 : 0;
}
