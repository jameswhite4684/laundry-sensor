#pragma once
#include <Arduino.h>
#include <IPAddress.h>
typedef enum { WL_IDLE_STATUS = 0, WL_CONNECTED = 3, WL_CONNECT_FAILED = 4,
               WL_DISCONNECTED = 6 } wl_status_t;
#define WIFI_AUTH_OPEN 0
#define WIFI_AUTH_WPA2_PSK 3
#define WIFI_MODE_STA 1
#define WIFI_MODE_AP 2
#define WIFI_MODE_APSTA 3
#define WIFI_AP_STA 3
#define WIFI_STA 1
#define WIFI_AP 2
#define WIFI_OFF 0
// Negative return codes from scanComplete(), matching the ESP32 core. Anything
// >= 0 is a network count.
#define WIFI_SCAN_RUNNING (-1)
#define WIFI_SCAN_FAILED  (-2)
class WiFiClass {
 public:
  wl_status_t begin(const char*, const char* = nullptr) { return WL_CONNECTED; }
  wl_status_t status() { return WL_CONNECTED; }
  void disconnect(bool = false) {}
  void mode(int) {}
  bool softAP(const char*, const char* = nullptr, int = 1, int = 0, int = 4) { return true; }
  void softAPdisconnect(bool = false) {}
  IPAddress localIP() { return IPAddress(); }
  IPAddress softAPIP() { return IPAddress(); }
  String macAddress() { return String(); }
  uint8_t* macAddress(uint8_t* m) { return m; }
  int RSSI() { return -58; }
  String SSID() { return String(); }
  // Full signature: the portal starts an ASYNC scan with an explicit
  // per-channel dwell, because a blocking scan froze the whole web server --
  // including the live vibration readout the customer is watching. See
  // portal.h::apiScan().
  int scanNetworks(bool = false, bool = false, bool = false, uint32_t = 300,
                   uint8_t = 0) {
    return 0;
  }
  // Returns the count once finished, or one of the negative states below while
  // running. The stub reports "done, nothing found", which exercises the
  // results path rather than the polling path.
  int scanComplete() { return 0; }
  String SSID(int) { return String(); }
  int RSSI(int) { return 0; }
  uint8_t encryptionType(int) { return 0; }
  void scanDelete() {}
  void setSleep(bool) {}
  void setHostname(const char*) {}
  bool softAPConfig(IPAddress, IPAddress, IPAddress) { return true; }
  int softAPgetStationNum() { return 0; }
};
extern WiFiClass WiFi;
