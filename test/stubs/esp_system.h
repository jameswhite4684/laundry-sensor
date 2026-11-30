#pragma once
// Host-build stub for esp_system.h.
//
// status.h calls esp_reset_reason() to report why the device last restarted,
// and main.cpp uses it to decide whether a boot is a deep-sleep wake (which
// governs diag ring capture). Needed by the firmware stub-link checks.
#include <stdint.h>

typedef enum {
  ESP_RST_UNKNOWN = 0,
  ESP_RST_POWERON,
  ESP_RST_EXT,
  ESP_RST_SW,
  ESP_RST_PANIC,
  ESP_RST_INT_WDT,
  ESP_RST_TASK_WDT,
  ESP_RST_WDT,
  ESP_RST_DEEPSLEEP,
  ESP_RST_BROWNOUT,
  ESP_RST_SDIO,
} esp_reset_reason_t;

esp_reset_reason_t esp_reset_reason();
uint32_t esp_get_free_heap_size();
uint32_t esp_get_minimum_free_heap_size();
