// settings.h - Runtime configuration in flash, replacing compile-time #defines.
//
// WHY THIS EXISTS
// ---------------
// Everything in config.h is a compile-time constant, which is fine for one unit
// on your own bench and useless for a customer. They cannot install PlatformIO
// to change a WiFi password.
//
// So config.h becomes the DEFAULTS and this becomes the live configuration,
// stored in NVS and edited through the setup portal. A factory-fresh unit boots
// with config.h's values, notices it has never been configured, and opens the
// portal.
//
// DEVICE IDENTITY IS NOT CONFIGURABLE
// ----------------------------------
// nodeId is derived from the MAC address, not entered by the customer. Two
// units bought together would otherwise both be "dryer", collide on MQTT
// topics, and silently overwrite each other's state -- a support nightmare that
// looks like a hardware fault. The customer sets a display NAME; the machine
// keeps a stable, unique id forever.

#pragma once

#include <stddef.h>
#include <Arduino.h>
#include <Preferences.h>
#include <WiFi.h>
#include <esp_mac.h>   // esp_read_mac() -- efuse, works before WiFi init

#include "core/config.h"

namespace laundry {

static const uint32_t SETTINGS_MAGIC = 0x4C534554;  // "LSET"
// Version 3 adds configurable login lockout settings and migrates version 2
// records while preserving their existing configuration.
static const uint16_t SETTINGS_VERSION = 3;
static const uint16_t SETTINGS_VERSION_V2 = 2;
static const uint8_t LOCKOUT_MINUTES_DEFAULT = 5;
static const uint8_t LOCKOUT_MINUTES_MIN = 1;
static const uint8_t LOCKOUT_MINUTES_MAX = 60;

struct Settings {
  uint32_t magic;
  uint16_t version;

  // --- network ---
  char wifiSsid[33];
  char wifiPass[64];

  // --- identity ---
  char nodeName[32];     // shown in Home Assistant and notifications
  uint8_t machineType;   // 1 = washer, 2 = dryer

  // --- notifications ---
  bool ntfyEnabled;
  char ntfyServer[64];
  char ntfyTopic[48];
  // WHICH pushes to send. Independent of whether MQTT publishes state, which it
  // always does -- a laundromat's own dashboard needs "machine 12 is in use" even
  // when nobody wants a phone buzzing about it.
  //
  // The commercial case is the reason these exist: an owner with 60 machines does
  // not want sixty "load is done" notifications a day. They want faults only.
  bool alertCycleDone;
  bool alertReminders;
  bool alertHealth;

  bool mqttEnabled;
  char mqttHost[48];
  uint16_t mqttPort;
  char mqttUser[32];
  char mqttPass[48];

  // --- tuning ---
  float runThreshold;      // 0 = fully adaptive
  uint16_t quietSeconds;
  uint16_t startConfirmSec;
  uint8_t dutyProfile;     // 0 = home, 1 = commercial
  uint8_t nagIntervalMin;
  uint8_t nagMaxRepeats;
  bool healthEnabled;

  // Set once the customer has pressed Save. Until then we open the portal on
  // every boot rather than sitting there looking broken.
  bool configured;

  // --- web security ---
  bool lockoutEnabled;
  uint8_t lockoutMinutes;
};

// Exact persisted layout from settings version 2. Keep this compatibility
// reader in sync with the old field order; the two new fields are appended to
// Settings so the existing fields retain their offsets.
struct SettingsV2 {
  uint32_t magic;
  uint16_t version;
  char wifiSsid[33];
  char wifiPass[64];
  char nodeName[32];
  uint8_t machineType;
  bool ntfyEnabled;
  char ntfyServer[64];
  char ntfyTopic[48];
  bool alertCycleDone;
  bool alertReminders;
  bool alertHealth;
  bool mqttEnabled;
  char mqttHost[48];
  uint16_t mqttPort;
  char mqttUser[32];
  char mqttPass[48];
  float runThreshold;
  uint16_t quietSeconds;
  uint16_t startConfirmSec;
  uint8_t dutyProfile;
  uint8_t nagIntervalMin;
  uint8_t nagMaxRepeats;
  bool healthEnabled;
  bool configured;
};

static_assert(offsetof(Settings, configured) ==
                  offsetof(SettingsV2, configured),
              "settings v2 fields must retain their offsets");
static_assert(sizeof(SettingsV2) <= sizeof(Settings),
              "current settings must fit the v2 record");

extern Settings settings;

inline bool parseLockoutMinutes(const char* text, uint8_t& minutes) {
  if (!text || !*text) return false;
  uint32_t value = 0;
  for (const char* p = text; *p; ++p) {
    if (*p < '0' || *p > '9') return false;
    value = value * 10 + (uint32_t)(*p - '0');
    if (value > LOCKOUT_MINUTES_MAX) return false;
  }
  if (value < LOCKOUT_MINUTES_MIN) return false;
  minutes = (uint8_t)value;
  return true;
}

// Stable per-device id from the WiFi MAC, e.g. "a4c1382b7f90" -> "2b7f90".
//
// READ THE MAC FROM EFUSE, NOT THROUGH THE WIFI DRIVER
// ----------------------------------------------------
// That is not cosmetic. This id is the setup SSID, the digest auth realm, the
// status JSON and the key provision.h checks against the revocation list. Every
// unit advertising drumwise-setup-000000 means two units in one house cannot be
// told apart or joined separately -- which is Phase 0, not some distant edge
// case.
//
// esp_read_mac() reads the efuse directly and works before any radio init, so
// the value is correct on the first call no matter who calls it first. The
// guard now tests a separate flag rather than inspecting the string, so a
// legitimately zero-ish id could never latch a bad value again either.
inline const char* deviceId() {
  static char id[13] = {0};
  static bool resolved = false;
  if (!resolved) {
    uint8_t mac[6] = {0};
    if (esp_read_mac(mac, ESP_MAC_WIFI_STA) == ESP_OK) {
      snprintf(id, sizeof(id), "%02x%02x%02x", mac[3], mac[4], mac[5]);
      resolved = true;
    } else {
      // Do not cache a failure. Returning a placeholder is survivable; baking
      // it in for the rest of the boot is not.
      strlcpy(id, "000000", sizeof(id));
    }
  }
  return id;
}

// The setup access point's name, in ONE place.
//
// This existed in two: portal.h built the real SSID, and main.cpp printed a
// label for the customer. They drifted -- the label said "Laundry-Setup-" long
// after the AP became "drumwise-setup-", so the sticker on the unit named a
// network that did not exist. Nothing detected it because both strings compiled
// fine and neither side ever read the other.
//
// A label that disagrees with the radio is a support call from someone standing
// in a laundry room, so the two must come from the same expression. Anything
// that needs the AP name calls this.
inline const char* apName() {
  static char ap[36] = {0};
  if (ap[0] == 0) snprintf(ap, sizeof(ap), "drumwise-setup-%s", deviceId());
  return ap;
}

inline void settingsDefaults(Settings& s) {
  memset(&s, 0, sizeof(s));
  s.magic = SETTINGS_MAGIC;
  s.version = SETTINGS_VERSION;

  strlcpy(s.wifiSsid, WIFI_SSID, sizeof(s.wifiSsid));
  strlcpy(s.wifiPass, WIFI_PASSWORD, sizeof(s.wifiPass));
  strlcpy(s.nodeName, NODE_NAME, sizeof(s.nodeName));
  s.machineType = MACHINE_TYPE;

  s.ntfyEnabled = NTFY_ENABLED;
  strlcpy(s.ntfyServer, NTFY_SERVER, sizeof(s.ntfyServer));
  // Deliberately blank: a shared default topic would mean every unit ever sold
  // publishes to the same public channel. The portal generates a random one.
  s.ntfyTopic[0] = 0;

  // Home defaults. applyDutyProfileDefaults() overrides these when the customer
  // picks the laundromat option in the portal.
  s.alertCycleDone = true;
  s.alertReminders = NAG_INTERVAL_MIN > 0;
  s.alertHealth = true;

  s.mqttEnabled = false;  // Opt in per device through the portal.
  strlcpy(s.mqttHost, MQTT_HOST, sizeof(s.mqttHost));
  s.mqttPort = MQTT_PORT;
  strlcpy(s.mqttUser, MQTT_USER, sizeof(s.mqttUser));
  strlcpy(s.mqttPass, MQTT_PASSWORD, sizeof(s.mqttPass));

  s.runThreshold = OVERRIDE_RUN_THRESHOLD;
  s.quietSeconds = OVERRIDE_QUIET_SECONDS;
  s.startConfirmSec = 0;
  s.dutyProfile = DUTY_PROFILE;
  s.nagIntervalMin = NAG_INTERVAL_MIN;
  s.nagMaxRepeats = NAG_MAX_REPEATS;
  s.healthEnabled = HEALTH_ENABLED;
  s.configured = false;
  s.lockoutEnabled = true;
  s.lockoutMinutes = LOCKOUT_MINUTES_DEFAULT;
}

// Fill a buffer with a random ntfy topic. Anyone who knows a public ntfy topic
// name can read it, so this needs to be unguessable, not merely unique -- the
// MAC address would be neither.
inline void randomNtfyTopic(char* out, size_t len) {
  static const char cs[] = "abcdefghijkmnpqrstuvwxyz23456789";
  snprintf(out, len, "laundry-");
  size_t n = strlen(out);
  for (size_t i = n; i < len - 1 && i < n + 16; ++i) {
    out[i] = cs[esp_random() % (sizeof(cs) - 1)];
    out[i + 1] = 0;
  }
}

// Per-device setup-AP password.
//
// Stored under its own NVS key so that a factory reset does NOT regenerate it --
// otherwise the password printed on the unit's label would stop matching the
// device the first time a customer reset it, which is an unrecoverable state.
// Generated once on the very first boot and printed to serial during flashing so
// it can go on the label.
// WHY 16 CHARACTERS AND NOT 10
// ----------------------------
// This password protects both the WPA2 setup AP and the digest login on the LAN.
// Online guessing was never the threat -- a TLS handshake on a C6 caps an attacker
// at a couple of attempts a second, so even 10 characters was millions of years.
//
// The threat is OFFLINE. Digest's documented weakness is that a captured
// challenge/response pair can be attacked without touching the device, and MD5 is
// fast: one modern GPU does on the order of 100 billion hashes a second.
//
//    31 chars, length 10  ->  49.5 bits  ->  about ONE HOUR
//    31 chars, length 16  ->  79.3 bits  ->  longer than the universe has run
//
// Capturing the exchange still requires defeating TLS -- being on the LAN, running
// a MITM, and having the customer click through a substituted certificate. But
// "narrow window plus one GPU-hour" is not a margin worth defending, and the fix
// costs nothing: no units have shipped and no labels are printed.
//
// AP_PASSWORD_LEN lives in config.h so the PC test suite can assert a floor on it
// without dragging in Preferences.h. 16 characters is still one line on a label,
// grouped 4-4-4-4 for reading, and it is typed once during setup.

inline const char* apPassword(Preferences* prefs = nullptr) {
  static char pw[AP_PASSWORD_LEN + 1] = {0};
  if (pw[0]) return pw;
  if (!prefs) return pw;

  // Accept a shorter stored value rather than regenerating: a unit already in the
  // field has that password on its label, and silently changing it would make the
  // label wrong with no way for the owner to discover why.
  const size_t got = prefs->getBytes("appw", pw, sizeof(pw) - 1);
  if (got >= 8 && pw[0]) {
    pw[got] = 0;
    return pw;
  }

  // Avoid characters that are ambiguous when read off a printed label: no i/l/1,
  // no o/0. 31 usable symbols.
  static const char cs[] = "abcdefghjkmnpqrstuvwxyz23456789";
  for (int i = 0; i < AP_PASSWORD_LEN; ++i)
    pw[i] = cs[esp_random() % (sizeof(cs) - 1)];
  pw[AP_PASSWORD_LEN] = 0;
  prefs->putBytes("appw", pw, AP_PASSWORD_LEN);
  return pw;
}

inline bool settingsLoad(Preferences& prefs) {
  Settings tmp;
  const size_t got = prefs.getBytes("settings", &tmp, sizeof(tmp));
  if (got == sizeof(tmp) && tmp.magic == SETTINGS_MAGIC &&
      tmp.version == SETTINGS_VERSION) {
    settings = tmp;
    return true;
  }

  SettingsV2 old;
  const size_t oldSize = prefs.getBytes("settings", &old, sizeof(old));
  if (oldSize == sizeof(old) && old.magic == SETTINGS_MAGIC &&
      old.version == SETTINGS_VERSION_V2) {
    settingsDefaults(settings);
    memcpy(&settings, &old, sizeof(old));
    settings.version = SETTINGS_VERSION;
    settings.lockoutEnabled = true;
    settings.lockoutMinutes = LOCKOUT_MINUTES_DEFAULT;
    if (prefs.putBytes("settings", &settings, sizeof(settings)) ==
        sizeof(settings)) {
      return true;
    }
    settingsDefaults(settings);
    return false;
  }

  // Missing, corrupt, or from an unsupported version. Do not reinterpret a
  // different layout as current settings.
  settingsDefaults(settings);
  return false;
}

inline bool settingsSave(Preferences& prefs) {
  settings.magic = SETTINGS_MAGIC;
  settings.version = SETTINGS_VERSION;
  return prefs.putBytes("settings", &settings, sizeof(settings)) ==
         sizeof(settings);
}

// TWO KEYS ARE DELIBERATELY NOT REMOVED. Both omissions are load-bearing, so
// neither is safe to "tidy up" by adding a remove() call.
//
//   "appw"   the setup-AP password, printed on the unit's label. Regenerating it
//            on reset would permanently orphan the device -- the label would name
//            a password the firmware no longer accepts.
//
//   "vfloor" the anti-downgrade version floor (provision.h). If a factory reset
//            cleared it, downgrade protection would be defeated by anyone who can
//            hold the button for eight seconds: reset, then install an old signed
//            image with known bugs. The floor is not customer configuration and
//            has no business being reset with it.
//
// The floor still cannot survive a full flash erase over USB, which wipes NVS
// outright. That is the gap an eFuse anti-rollback counter would close, and it
// needs physical access -- see SECURITY.md finding 11 and OTA.md.
inline void settingsFactoryReset(Preferences& prefs) {
  settingsDefaults(settings);
  prefs.remove("settings");
  prefs.remove("health");
}

// Sensible alert defaults for a duty profile, applied when the customer changes
// the profile in the portal rather than being forced on every boot -- so someone
// who deliberately turns done-alerts back on for one commercial machine keeps
// that choice.
//
// A laundromat owner cares that machine 12 needs attention, not that it finished.
// The residents' need -- "which machines are free" -- is a status view, not a
// push, and MQTT already carries it.
inline void applyDutyProfileDefaults(Settings& s) {
  if (s.dutyProfile == 1) {
    s.alertCycleDone = false;
    s.alertReminders = false;
    s.alertHealth = true;
  } else {
    s.alertCycleDone = true;
    s.alertReminders = true;
    s.alertHealth = true;
  }
}

// THE CADENCE THE UNIT IS ACTUALLY RUNNING, from the RUNTIME duty profile.
//
// These are what power.h and main.cpp read, so the active runtime profile
// determines behavior and can be changed without a reflash.
//
// The cadence values come from config.h; the runtime profile selects which
// set is active.
inline uint16_t effectiveIdleInterval() {
  return settings.dutyProfile == 1 ? DUTY_IDLE_SEC_COMMERCIAL
                                   : DUTY_IDLE_SEC_HOME;
}
inline uint16_t effectiveRunningInterval() {
  return settings.dutyProfile == 1 ? DUTY_RUNNING_SEC_COMMERCIAL
                                   : DUTY_RUNNING_SEC_HOME;
}
inline uint16_t effectiveBurstMs() {
  return settings.dutyProfile == 1 ? DUTY_BURST_MS_COMMERCIAL
                                   : DUTY_BURST_MS_HOME;
}

}  // namespace laundry
