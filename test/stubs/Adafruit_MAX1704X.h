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
};
typedef Adafruit_MAX17048 Adafruit_MAX1704X;
