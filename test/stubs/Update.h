#pragma once
#include <Arduino.h>
class Stream;
#define U_FLASH 0
#define UPDATE_SIZE_UNKNOWN 0xFFFFFFFF
class UpdateClass {
 public:
  bool begin(size_t = UPDATE_SIZE_UNKNOWN, int = U_FLASH) { return true; }
  size_t write(uint8_t*, size_t) { return 0; }
  size_t writeStream(Stream&) { return 0; }
  size_t writeStream(WiFiClient&) { return 0; }
  bool end(bool = false) { return true; }
  void abort() {}
  bool hasError() { return false; }
  int getError() { return 0; }
  const char* errorString() { return "stub"; }
  size_t size() { return 0; }
  size_t progress() { return 0; }
  bool isFinished() { return true; }
  bool setMD5(const char*) { return true; }
};
extern UpdateClass Update;
