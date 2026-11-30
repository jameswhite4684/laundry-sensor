#include <map>
#include <string>
#include <cstring>

#include <Arduino.h>
#include <Preferences.h>
#include "web/settings_api.h"

namespace laundry {
Settings settings;
}

static int checks = 0;
static int failures = 0;

static void check(bool condition, const char* message) {
  ++checks;
  if (!condition) {
    ++failures;
    printf("  FAIL: %s\n", message);
  }
}

static laundry::SaveResult saveSettings(
    const std::map<std::string, std::string>& values, Preferences& prefs) {
  return laundry::applySettings(
      [&](const char* key) {
        const auto it = values.find(key);
        return it == values.end() ? String() : String(it->second);
      },
      prefs);
}

int main() {
  Preferences prefs;
  laundry::settingsDefaults(laundry::settings);
  check(!laundry::settings.mqttEnabled, "MQTT defaults to disabled");
  check(laundry::settings.mqttHost[0] == 0, "broker host defaults to blank");

  laundry::settings.configured = true;
  check(saveSettings({{"mqtt", "1"}, {"mhost", "broker.local"}}, prefs) ==
            laundry::SaveResult::Ok,
        "portal can enable MQTT when a broker is supplied");
  check(laundry::settings.mqttEnabled, "enabled state is saved");

  check(saveSettings({{"mqtt", "0"}}, prefs) == laundry::SaveResult::Ok,
        "portal can disable MQTT without erasing broker details");
  check(!laundry::settings.mqttEnabled, "disabled state is saved");
  check(strcmp(laundry::settings.mqttHost, "broker.local") == 0,
        "disabling MQTT retains broker details");

  laundry::settings.mqttHost[0] = 0;
  const laundry::Settings before = laundry::settings;
  check(saveSettings({{"mqtt", "1"}}, prefs) ==
            laundry::SaveResult::NoMqttHost,
        "enabling MQTT without a broker is rejected");
  check(!laundry::settings.mqttEnabled &&
            laundry::settings.mqttHost[0] == before.mqttHost[0],
        "rejected enable leaves settings unchanged");

  check(saveSettings({{"mqtt", "maybe"}}, prefs) ==
            laundry::SaveResult::InvalidMqttState,
        "invalid MQTT toggle values are rejected");

  printf("\n%d checks, %d failures\n", checks, failures);
  if (failures == 0) printf("PASS\n");
  return failures == 0 ? 0 : 1;
}
