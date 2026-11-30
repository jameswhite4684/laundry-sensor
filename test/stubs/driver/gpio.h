#pragma once
// Host-build stub for driver/gpio.h.
//
// main.cpp calls gpio_hold_dis() to release pad latches left by deep sleep
// (see the note at the call site in setup()). The host tests do not have the
// ESP-IDF, so the symbol has to exist for the firmware stub-link checks.
//
// gpio_num_t and gpio_hold_en() already come from esp_sleep.h in this stub
// tree, so only gpio_hold_dis() is added here -- declaring the other again is
// a redefinition once stubs.cpp defines it.
#include <esp_err.h>
#include <esp_sleep.h>

esp_err_t gpio_hold_dis(gpio_num_t pin);
