// esp_mac.h - host stub for the ESP-IDF MAC reader.
//
// settings.h reads the MAC from efuse via esp_read_mac() rather than through
// WiFi.macAddress(), because the WiFi driver returns zeros before it starts and
// deviceId() is needed during config load. See the comment there.
//
// The link check builds the firmware against these stubs on a host compiler, so
// the header has to exist. It returns a fixed, obviously-fake MAC: a test that
// happens to pass because it read the developer's actual hardware would be worse
// than useless.

#pragma once

#include <stdint.h>

#include "esp_err.h"

typedef enum {
  ESP_MAC_WIFI_STA,
  ESP_MAC_WIFI_SOFTAP,
  ESP_MAC_BT,
  ESP_MAC_ETH,
} esp_mac_type_t;

inline esp_err_t esp_read_mac(uint8_t* mac, esp_mac_type_t) {
  if (!mac) return ESP_FAIL;
  // 02:00:00 is a locally-administered prefix, so this can never collide with a
  // real Espressif device. deviceId() takes the last three octets -> "aabbcc".
  mac[0] = 0x02; mac[1] = 0x00; mac[2] = 0x00;
  mac[3] = 0xAA; mac[4] = 0xBB; mac[5] = 0xCC;
  return ESP_OK;
}
