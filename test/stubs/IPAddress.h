#pragma once
#include <Arduino.h>
class IPAddress {
 public:
  IPAddress() {}
  IPAddress(uint8_t, uint8_t, uint8_t, uint8_t) {}
  String toString() const { return String(); }
  operator uint32_t() const { return 0; }
};
