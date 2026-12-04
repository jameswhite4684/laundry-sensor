// Settings writes, shared by the AP portal and the LAN server.
//
//
// netserver.h could already read status, download the log and take a firmware
// image. It could not change a machine type or a quiet window. So a unit could
// be diagnosed remotely and then only fixed by walking to it -- which is the
// same gap netserver.h was written to close for log collection.
//
// The only thing tying the original to WebServer was one line:
//
//     auto arg = [&](const char* k) { return server_.arg(k); };
//
// so this takes that lookup as a parameter. A template rather than
// std::function: both callers are known at compile time and this runs on a
// device where a heap allocation per settings write is not free.

#pragma once

#include <Arduino.h>
#include <Preferences.h>

#include "core/config.h"
#include "core/settings.h"

namespace laundry {

enum class SaveResult {
  Ok,
  NoSsid,
  NoMqttHost,
  InvalidMqttState,
  InvalidSecuritySettings,
  StorageError
};

// The machine-type default for the quiet window. Kept as a function because it
// is needed in two places and getting it wrong is silent.
inline uint16_t defaultQuietSeconds(uint8_t machineType) {
  return machineType == 1 ? 360 : 180;   // 1 = washer, else dryer
}

// arg(key) must return something String-like: .length(), .c_str(), .toInt(),
// .toFloat(), .indexOf().
// ABSENT MEANS "LEAVE ALONE".
// on its existing association and would have failed to rejoin on next boot.
//
// So: a key that is not present is not changed. The ntfy topic already worked
// this way for its own reasons; it turns out to be the right rule for all of
// them.
//
// Clearing a field therefore needs the portal. That is the correct trade -- an
// accidental wipe over a hand-typed URL is far more likely than a deliberate
// clear, and the portal is where destructive edits belong.
template <typename ArgFn>
inline SaveResult applySettings(ArgFn arg, Preferences& prefs) {
  auto has = [&](const char* k) { return arg(k).length() > 0; };

  // SSID is required for FIRST configuration only. Demanding it on every edit
  // is what made a one-field tweak carry a password it did not need.
  if (!settings.configured && !has("ssid")) return SaveResult::NoSsid;

  const Settings previous = settings;
  const bool ssidProvided = has("ssid");
  const String incomingSsid = arg("ssid");
  const bool networkChanged =
      ssidProvided && incomingSsid != settings.wifiSsid;
  if (ssidProvided) {
    strlcpy(settings.wifiSsid, incomingSsid.c_str(), sizeof(settings.wifiSsid));
  }
  // A blank password means "keep the current one" when editing other fields,
  // but selecting a different network with a blank password means open Wi-Fi.
  if (has("pass") || !settings.configured || networkChanged) {
    strlcpy(settings.wifiPass, arg("pass").c_str(), sizeof(settings.wifiPass));
  }

  if (has("name")) {
    strlcpy(settings.nodeName, arg("name").c_str(), sizeof(settings.nodeName));
    // The name is echoed inside JSON we build with snprintf, so a quote or
    // backslash in it would produce a malformed document and break the page.
    for (char* c = settings.nodeName; *c; ++c) {
      if (*c == '"' || *c == '\\' || (unsigned char)*c < 0x20) *c = ' ';
    }
  }
  if (settings.nodeName[0] == 0) strlcpy(settings.nodeName, "Laundry", 8);

  if (has("mtype")) settings.machineType = arg("mtype").toInt() == 1 ? 1 : 2;

  if (has("duty")) {
    const uint8_t newDuty = arg("duty").toInt() == 1 ? 1 : 0;
    if (newDuty != settings.dutyProfile) {
      settings.dutyProfile = newDuty;
      // If the customer just switched profile and left the toggles alone, move
      // them to that profile's sensible defaults first.
      applyDutyProfileDefaults(settings);
    }
  }

  // ALERTS ARE A SET, AND THE EMPTY SET IS A LEGITIMATE ANSWER.
  //
  // The rule everywhere else in this function is "absent means leave alone",
  // which is right for a text field and wrong for a checkbox group: a caller who
  // wants all three off has nothing to send, so alerts= reads as absent and the
  // old settings survive. Silencing a unit entirely was the one edit the API
  // could not express.
  //
  // So "none" is the explicit empty set. It happens to fall out of the indexOf
  // tests below anyway -- "none" contains none of the three words -- but relying
  // on that would be an accident waiting to be broken by renaming a flag, so it
  // is named.
  //
  // NOTE THE ORDER: this runs AFTER the duty block above, deliberately.
  // Switching profile calls applyDutyProfileDefaults(), which rewrites these
  // three; an explicit alerts= must be able to override that in the same save.
  if (has("alerts")) {
    const String a = arg("alerts");
    const bool none = (a == "none");
    settings.alertCycleDone = !none && a.indexOf("done") >= 0;
    settings.alertReminders = !none && a.indexOf("remind") >= 0;
    settings.alertHealth = !none && a.indexOf("health") >= 0;
  }

  if (has("ntfy")) {
    strlcpy(settings.ntfyTopic, arg("ntfy").c_str(), sizeof(settings.ntfyTopic));
  }
  settings.ntfyEnabled = settings.ntfyTopic[0] != 0;

  if (has("mhost")) strlcpy(settings.mqttHost, arg("mhost").c_str(), sizeof(settings.mqttHost));
  if (has("mqtt")) {
    const String enabled = arg("mqtt");
    if (enabled != "0" && enabled != "1") {
      settings = previous;
      return SaveResult::InvalidMqttState;
    }
    if (enabled == "1" && settings.mqttHost[0] == 0) {
      settings = previous;
      return SaveResult::NoMqttHost;
    }
    settings.mqttEnabled = enabled == "1";
  }
  if (has("mport")) {
    const int port = arg("mport").toInt();
    settings.mqttPort = (port > 0 && port < 65536) ? (uint16_t)port : 1883;
  }
  if (has("muser")) strlcpy(settings.mqttUser, arg("muser").c_str(), sizeof(settings.mqttUser));
  if (has("mpass")) strlcpy(settings.mqttPass, arg("mpass").c_str(), sizeof(settings.mqttPass));

  if (has("thr")) {
    const float thr = arg("thr").toFloat();
    settings.runThreshold = (thr > 0.0f && thr < 5.0f) ? thr : 0.0f;
  }

  // THE FALLBACK FOLLOWS MACHINE TYPE.
  // every dryer set up through that page had it. The effect was a "laundry's
  // done" alert three minutes late on a device whose entire job is that alert,
  // and nothing reported it because both numbers looked plausible alone.
  if (has("quiet")) {
    const int q = arg("quiet").toInt();
    settings.quietSeconds = (q >= 60 && q <= 1200)
                                ? (uint16_t)q
                                : defaultQuietSeconds(settings.machineType);
  }

  if (has("lockoutEnabled")) {
    const String enabled = arg("lockoutEnabled");
    if (enabled != "0" && enabled != "1") {
      settings = previous;
      return SaveResult::InvalidSecuritySettings;
    }
    settings.lockoutEnabled = enabled == "1";
  }
  if (has("lockoutMinutes")) {
    uint8_t minutes = 0;
    if (!parseLockoutMinutes(arg("lockoutMinutes").c_str(), minutes)) {
      settings = previous;
      return SaveResult::InvalidSecuritySettings;
    }
    settings.lockoutMinutes = minutes;
  }

  settings.configured = true;
  if (!settingsSave(prefs)) {
    settings = previous;
    Serial.println("[cfg] save failed: settings were not written to NVS");
    return SaveResult::StorageError;
  }

  Serial.printf("[cfg] saved: ssid=%s name=%s type=%u quiet=%us\n",
                settings.wifiSsid, settings.nodeName, settings.machineType,
                settings.quietSeconds);
  return SaveResult::Ok;
}

}  // namespace laundry
