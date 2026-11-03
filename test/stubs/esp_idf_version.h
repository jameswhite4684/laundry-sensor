// Stub for esp_idf_version.h. The value matters: power.h selects between
// esp_sleep_enable_ext1_wakeup_io() and the older esp_sleep_enable_ext1_wakeup()
// on it, so pinning this to the version the pioarduino platform actually ships
// is what makes the host build check the SAME branch the firmware compiles.
#pragma once
#define ESP_IDF_VERSION_VAL(major, minor, patch) \
  ((major) * 10000 + (minor) * 100 + (patch))
#define ESP_IDF_VERSION_MAJOR 5
#define ESP_IDF_VERSION_MINOR 4
#define ESP_IDF_VERSION_PATCH 0
#define ESP_IDF_VERSION ESP_IDF_VERSION_VAL(5, 4, 0)
