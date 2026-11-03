// Stub for driver/rtc_io.h -- see test/stubs/README.md on why signatures are
// copied from the real API rather than invented to make a call site compile.
#pragma once
#include <esp_err.h>
#include <esp_sleep.h>  // for gpio_num_t

esp_err_t rtc_gpio_pullup_en(gpio_num_t gpio_num);
esp_err_t rtc_gpio_pullup_dis(gpio_num_t gpio_num);
esp_err_t rtc_gpio_pulldown_en(gpio_num_t gpio_num);
esp_err_t rtc_gpio_pulldown_dis(gpio_num_t gpio_num);
