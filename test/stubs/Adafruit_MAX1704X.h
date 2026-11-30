#pragma once
#include <Arduino.h>
#include <Wire.h>
class Adafruit_MAX17048 {
 public:
  bool begin(TwoWire* = &Wire) { return true; }
  float cellVoltage() { return 3.9f; }
  float cellPercent() { return 84.0f; }
  float chargeRate() { return 0.0f; }
  void sleep(bool) {}
  void quickStart() {}
  bool isDeviceReady() { return true; }
  // Logged when VCELL reads outside 2.5-4.5 V, to distinguish a gauge that is
  // absent from one that answers on I2C and returns nonsense -- DW-01 and
  // DW-02 both reported 0.00V against a measured 4.06 V at the terminals.
  uint16_t getICversion() { return 0x0012; }
};
typedef Adafruit_MAX17048 Adafruit_MAX1704X;
