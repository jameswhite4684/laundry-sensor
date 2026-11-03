#pragma once
#include <Arduino.h>
class WiFiClient;
class HTTPClient {
 public:
  bool begin(const String&) { return true; }
  bool begin(WiFiClient&, const String&) { return true; }
  void end() {}
  int GET() { return 200; }
  int POST(const String&) { return 200; }
  int POST(uint8_t* payload, size_t size) { (void)payload; (void)size; return 200; }
  int POST(const char*) { return 200; }
  int PUT(const String&) { return 200; }
  String getString() { return String(); }
  int getSize() { return 0; }
  void addHeader(const String&, const String&) {}
  void setTimeout(uint16_t) {}
  void setReuse(bool) {}
  Stream* getStreamPtr() { return nullptr; }
  Stream& getStream() { static Stream s; return s; }
};
