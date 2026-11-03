#pragma once
#include <Arduino.h>
class WiFiClientSecure : public WiFiClient {
 public:
  void setCACert(const char*) {}
  void setInsecure() {}
  void setCertificate(const char*) {}
  void setPrivateKey(const char*) {}
  bool verify(const char*, const char*) { return true; }
  void setHandshakeTimeout(unsigned long) {}
};
