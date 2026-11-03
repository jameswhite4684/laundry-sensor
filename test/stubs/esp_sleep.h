#pragma once
#include <esp_err.h>
#include <stdint.h>
typedef enum { ESP_SLEEP_WAKEUP_UNDEFINED = 0, ESP_SLEEP_WAKEUP_EXT0 = 2,
               ESP_SLEEP_WAKEUP_EXT1 = 3, ESP_SLEEP_WAKEUP_TIMER = 4,
               ESP_SLEEP_WAKEUP_GPIO = 7 } esp_sleep_wakeup_cause_t;
typedef enum { ESP_EXT1_WAKEUP_ALL_LOW = 0, ESP_EXT1_WAKEUP_ANY_HIGH = 1,
               ESP_EXT1_WAKEUP_ANY_LOW = 0 } esp_sleep_ext1_wakeup_mode_t;
typedef int gpio_num_t;
esp_err_t esp_sleep_enable_timer_wakeup(uint64_t us);
esp_err_t esp_sleep_enable_ext0_wakeup(gpio_num_t pin, int level);
esp_err_t esp_sleep_enable_ext1_wakeup(uint64_t mask, esp_sleep_ext1_wakeup_mode_t m);
esp_err_t esp_sleep_enable_gpio_wakeup();
typedef enum { ESP_GPIO_WAKEUP_GPIO_LOW = 0, ESP_GPIO_WAKEUP_GPIO_HIGH = 1 }
    esp_deepsleep_gpio_wake_up_mode_t;
esp_err_t esp_deep_sleep_enable_gpio_wakeup(uint64_t mask,
                                            esp_deepsleep_gpio_wake_up_mode_t m);
esp_err_t esp_deep_sleep_start();
esp_err_t esp_light_sleep_start();
esp_sleep_wakeup_cause_t esp_sleep_get_wakeup_cause();
uint64_t esp_sleep_get_ext1_wakeup_status();
esp_err_t gpio_wakeup_enable(gpio_num_t pin, int type);
esp_err_t gpio_hold_en(gpio_num_t pin);
esp_err_t gpio_deep_sleep_hold_en();
esp_err_t esp_sleep_enable_ext1_wakeup_io(uint64_t mask,
                                          esp_sleep_ext1_wakeup_mode_t m);
