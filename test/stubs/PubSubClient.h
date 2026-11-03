#pragma once
#include <Arduino.h>
#define MQTT_MAX_PACKET_SIZE 256
class PubSubClient {
 public:
  PubSubClient() {}
  PubSubClient(WiFiClient&) {}
  PubSubClient& setServer(const char*, uint16_t) { return *this; }
  PubSubClient& setClient(WiFiClient&) { return *this; }
  PubSubClient& setCallback(void (*)(char*, uint8_t*, unsigned int)) { return *this; }
  PubSubClient& setBufferSize(uint16_t) { return *this; }
  PubSubClient& setKeepAlive(uint16_t) { return *this; }
  bool connect(const char*) { return true; }
  bool connect(const char*, const char*, const char*) { return true; }
  // Full form with the last-will fields, as used for the offline notice.
  bool connect(const char*, const char*, const char*, const char*, uint8_t,
               bool, const char*) { return true; }
  bool connect(const char*, const char*, const char*, const char*, uint8_t,
               bool, const char*, bool) { return true; }
  bool connected() { return true; }
  void disconnect() {}
  bool publish(const char*, const char*, bool = false) { return true; }
  bool publish(const char*, const uint8_t*, unsigned int, bool = false) { return true; }
  bool subscribe(const char*) { return true; }
  bool loop() { return true; }
  int state() { return 0; }
};
