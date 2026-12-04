#include <map>
#include <string>
#include <cstring>
#include <math.h>

#include <Arduino.h>
#include <Preferences.h>
#include "web/settings_api.h"
#include "web/status.h"

namespace laundry {
Settings settings;
#if POWER_MODE == 1
RtcState rtc;
#endif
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

static void testLockoutSettings(Preferences& prefs) {
  printf("Lockout settings persist and validate\n");
  check(laundry::settings.lockoutEnabled, "lockout defaults enabled");
  check(laundry::settings.lockoutMinutes == 5,
        "lockout defaults to five minutes");

  check(saveSettings({{"lockoutEnabled", "0"}, {"lockoutMinutes", "37"}},
                     prefs) == laundry::SaveResult::Ok,
        "valid lockout settings save");
  laundry::settingsDefaults(laundry::settings);
  check(laundry::settingsLoad(prefs), "saved settings load");
  check(!laundry::settings.lockoutEnabled &&
            laundry::settings.lockoutMinutes == 37,
        "lockout choice and duration round-trip");

  const laundry::Settings before = laundry::settings;
  check(saveSettings({{"lockoutEnabled", "maybe"}}, prefs) ==
            laundry::SaveResult::InvalidSecuritySettings,
        "non-boolean lockout setting is rejected");
  check(!laundry::settings.lockoutEnabled &&
            laundry::settings.lockoutMinutes == before.lockoutMinutes,
        "invalid toggle leaves settings unchanged");
  check(saveSettings({{"lockoutMinutes", "61"}}, prefs) ==
            laundry::SaveResult::InvalidSecuritySettings,
        "lockout duration above 60 is rejected");
}

static void testSettingsV2Migration() {
  printf("Version 2 settings migrate without losing configuration\n");
  Preferences prefs;
  laundry::SettingsV2 old = {};
  old.magic = laundry::SETTINGS_MAGIC;
  old.version = laundry::SETTINGS_VERSION_V2;
  strlcpy(old.wifiSsid, "saved-network", sizeof(old.wifiSsid));
  strlcpy(old.nodeName, "Legacy washer", sizeof(old.nodeName));
  old.machineType = 1;
  old.quietSeconds = 420;
  old.alertHealth = false;
  old.configured = true;
  check(prefs.putBytes("settings", &old, sizeof(old)) == sizeof(old),
        "version 2 record fixture is stored");

  laundry::settingsDefaults(laundry::settings);
  check(laundry::settingsLoad(prefs), "version 2 settings migrate successfully");
  check(strcmp(laundry::settings.wifiSsid, "saved-network") == 0 &&
            strcmp(laundry::settings.nodeName, "Legacy washer") == 0,
        "migration preserves network and identity");
  check(laundry::settings.machineType == 1 &&
            laundry::settings.quietSeconds == 420 &&
            !laundry::settings.alertHealth &&
            laundry::settings.configured,
        "migration preserves operating and alert settings");
  check(laundry::settings.version == laundry::SETTINGS_VERSION &&
            laundry::settings.lockoutEnabled &&
            laundry::settings.lockoutMinutes ==
                laundry::LOCKOUT_MINUTES_DEFAULT,
        "migration enables the five-minute lockout by default");

  laundry::settingsDefaults(laundry::settings);
  check(laundry::settingsLoad(prefs) &&
            laundry::settings.lockoutEnabled &&
            laundry::settings.lockoutMinutes == 5,
        "migrated version 3 record reloads");
}

int main() {
  Preferences prefs;
  laundry::settingsDefaults(laundry::settings);
  char power[40];
#if POWER_MODE == 0
  laundry::formatPowerSource(power, sizeof(power), -1, false, false);
  check(strcmp(power, "Not monitored in mode 0") == 0,
        "mode 0 does not claim an unmeasured power source");
#else
  laundry::formatPowerSource(power, sizeof(power), 72, false, true);
  check(strcmp(power, "Battery 72%") == 0,
        "battery reports the gauge percentage");
  laundry::formatPowerSource(power, sizeof(power), 72, true, true);
  check(strcmp(power, "External / charging (72%)") == 0,
        "external power reports charging and the gauge percentage");
  laundry::formatPowerSource(power, sizeof(power), -1, false, false);
  check(strcmp(power, "Gauge not reading") == 0,
        "a failed fuel gauge is not presented as a battery measurement");
#endif
  char status[1024];
  laundry::buildStatusJson(status, sizeof(status), 72, false,
                           POWER_MODE == 1, 5, "test-fingerprint",
                           0.125f, "running", 15);
#if POWER_MODE == 0
  check(strstr(status, "\"power_source\":\"Not monitored in mode 0\"") != nullptr,
        "status JSON reports power-source monitoring is unavailable in mode 0");
#else
  check(strstr(status, "\"power_source\":\"Battery 72%\"") != nullptr,
        "status JSON reports the gauge percentage in mode 1");
#endif
  check(strstr(status, "\"fingerprint\":\"test-fingerprint\"}") != nullptr,
        "status JSON fits its 1 KB buffer without truncation");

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

  testLockoutSettings(prefs);
  testSettingsV2Migration();

  printf("\n%d checks, %d failures\n", checks, failures);
  if (failures == 0) printf("PASS\n");
  return failures == 0 ? 0 : 1;
}
