// Settings writes, shared by the AP portal and the LAN server.
//
// WHY THIS EXISTS
// ---------------
// Settings editing used to live only in portal.h, which only runs in
// access-point mode, which only happens when someone is holding the BOOT
// button. That is fine for a unit on a bench and wrong for the two cases this
// project is heading into:
//
//   - a BONDED case, where the button is sealed inside it
//   - a MAINS unit on a LAN, permanently reachable and permanently
//     unconfigurable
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

#include "config.h"
#include "settings.h"

namespace laundry {

enum class SaveResult { Ok, NoSsid };

// The machine-type default for the quiet window. Kept as a function because it
// is needed in two places and getting it wrong is silent.
inline uint16_t defaultQuietSeconds(uint8_t machineType) {
  return machineType == 1 ? 360 : 180;   // 1 = washer, else dryer
}

// arg(key) must return something String-like: .length(), .c_str(), .toInt(),
// .toFloat(), .indexOf().
// ABSENT MEANS "LEAVE ALONE". IT USED TO MEAN "RESET TO DEFAULT".
//
// The portal's page always submits every field, so a full-replace was correct
// there and invisible. Over the LAN you type a URL by hand, and on 26 Sep 2026
// a save of just name/mtype/quiet also cleared mqttHost, mqttUser, mqttPass and
// reset dutyProfile -- none of which the command mentioned.
//
// The same save wrote a placeholder WiFi password, because pass= was required
// and got filled in with the literal text from an example. The device stayed up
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

  if (has("ssid")) strlcpy(settings.wifiSsid, arg("ssid").c_str(), sizeof(settings.wifiSsid));
  if (has("pass")) strlcpy(settings.wifiPass, arg("pass").c_str(), sizeof(settings.wifiPass));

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
  settings.mqttEnabled = settings.mqttHost[0] != 0;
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

  // THE FALLBACK FOLLOWS MACHINE TYPE. IT USED TO BE A HARD 360.
  //
  // An out-of-range quiet value wrote 360 onto every unit regardless of what it
  // was watching -- and 360 is the WASHER number; a dryer wants 180.
  //
  // DW-01 was found reporting "dryer preset" with "quiet 360" and it was
  // assumed to be a leftover from an earlier washer configuration. It was not:
  // the portal wrote 360 to anything whenever the field was out of range, so
  // every dryer set up through that page had it. The effect was a "laundry's
  // done" alert three minutes late on a device whose entire job is that alert,
  // and nothing reported it because both numbers looked plausible alone.
  if (has("quiet")) {
    const int q = arg("quiet").toInt();
    settings.quietSeconds = (q >= 60 && q <= 1200)
                                ? (uint16_t)q
                                : defaultQuietSeconds(settings.machineType);
  }

  settings.configured = true;
  settingsSave(prefs);

  Serial.printf("[cfg] saved: ssid=%s name=%s type=%u quiet=%us\n",
                settings.wifiSsid, settings.nodeName, settings.machineType,
                settings.quietSeconds);
  return SaveResult::Ok;
}

}  // namespace laundry
