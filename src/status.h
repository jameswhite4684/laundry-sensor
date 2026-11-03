// Status JSON, built in ONE place and served from TWO.
//
// WHY THIS IS NOT JUST INLINE IN netserver.h
// ------------------------------------------
// The LAN server in netserver.h only runs when loop() runs -- POWER_MODE 0, or
// a mains unit. Every battery unit built so far never reaches it, so anything
// added there alone is dead code on the hardware that actually exists.
//
// The AP portal DOES run on battery: hold the button, it comes up, and it
// already serves /api/log.csv. So the same JSON belongs on both, and the only
// way that stays true is if there is one function producing it.
//
// Two copies of a status payload drift the first time a field is added to one
// of them, and the drift is silent because both still return valid JSON.
//
// WHAT EARNED A PLACE HERE
// ------------------------
// Every field below is here because its absence cost real time, not because it
// was available:
//
//   preset/threshold/quiet  DW-01 ran on the dryer preset with a WASHER's 360 s
//                           quiet window. Found only by reading a boot banner
//                           over USB. On a bonded unit that is a portal visit
//                           to discover a three-minute-late alert.
//   wire                    The INT wire is worth 5 months vs 2-3 years, and is
//                           invisible once the case is shut. Reported only in
//                           the boot banner until now.
//   reset                   A unit that silently reboots looks identical to a
//                           healthy one from outside. Brownout on a tired cell
//                           is a real failure mode on this hardware.
//   uptime/wakes            A reboot loop is likewise invisible. wakeCount sits
//                           in RTC memory and survives deep sleep, so it is a
//                           real odometer rather than a since-boot counter.
//   heap                    "Did httpd_ssl_start fail for memory?" was
//                           unanswerable on 26 Sep. It asks for a 10 KB stack
//                           for the TLS handshake, and POWER_MODE 0 keeps WiFi,
//                           MQTT and the detector all resident at once.
//   heapmin                 Free heap alone cannot tell a LEAK from memory that
//                           is merely in use. DW-01 read 252,980 then 175,976
//                           over one browser visit on 27 Sep -- 77 KB, equally
//                           consistent with "several TLS sockets are open" and
//                           with "something is not being freed". Closing the tab
//                           and re-polling returned 253,204, so it was held and
//                           not lost: an mbedTLS context runs to tens of KB and
//                           esp_https_server keeps it for the socket's life.
//                           NOT A LEAK, and worth writing down so the next
//                           person to see that drop does not go hunting.
//                           getMinFreeHeap() is the watermark since boot and
//                           never recovers, so this test no longer needs a tab
//                           closed and a minute of waiting: heapmin sinking
//                           visit after visit is a leak, heapmin holding while
//                           heap moves is traffic. It is also the number that
//                           decides whether the next TLS handshake gets its
//                           10 KB -- which matters on a mains unit expected to
//                           stay up for months, not on battery, where every
//                           wake starts from a reboot.
//   name                    Six units. "Which one is this?" should not need a
//                           lookup table.
//   ntfy/mqtt/alerts        DW-01 ran two full dryer cycles on 27 Sep 2026 and
//                           notified nobody. Every precondition for that was
//                           already reported here -- preset, threshold, quiet
//                           window, wire, battery -- except the one that decides
//                           whether the device can do its job at all: whether it
//                           has a delivery channel, and whether the alert types
//                           are switched on. A unit with neither is silent by
//                           configuration and looks identical to a healthy one.
//                           Booleans only: the ntfy topic is a bearer token and
//                           this payload gets pasted into chats.
//   slot/image              Added 26 Sep 2026, after an OTA whose whole purpose
//                           was to fix rollback confirmation -- and nothing in
//                           the reply or this JSON could say whether the new
//                           image had confirmed itself. "ok, rebooting" and a
//                           status page that answers are not proof: a
//                           PENDING_VERIFY image serves requests perfectly well
//                           right up until it reverts on the next boot.

#pragma once

#include <Arduino.h>
#include <WiFi.h>
#include <esp_ota_ops.h>
#include <esp_system.h>

#include "config.h"
#include "settings.h"
#if POWER_MODE == 1
#include "power.h"
#endif

namespace laundry {

// Short, stable strings -- these end up in logs and scripts, so they are not
// prose and should not be reworded casually.
inline const char* resetReasonName() {
  switch (esp_reset_reason()) {
    case ESP_RST_POWERON:  return "poweron";
    case ESP_RST_EXT:      return "external";
    case ESP_RST_SW:       return "software";
    case ESP_RST_PANIC:    return "panic";
    case ESP_RST_INT_WDT:  return "int_wdt";
    case ESP_RST_TASK_WDT: return "task_wdt";
    case ESP_RST_WDT:      return "wdt";
    case ESP_RST_DEEPSLEEP:return "deepsleep";
    case ESP_RST_BROWNOUT: return "brownout";
    case ESP_RST_SDIO:     return "sdio";
    default:               return "unknown";
  }
}

// Rollback state of the RUNNING image.
//
// esp_ota_ops.h is included directly rather than ota.h, deliberately: this is a
// property of the running partition, true whether or not OTA_ENABLED is set, and
// ota.h would drag HTTPClient and Update into every translation unit that only
// wants to report status.
//
// "undefined" is the normal, healthy answer for a USB-flashed build -- esptool
// writes the image without touching the otadata partition, so there is no
// rollback record to read. It means "not under OTA management", not "broken".
//
// The one that matters is "pending": the image is on probation and WILL be
// reverted on the next boot unless something calls
// esp_ota_mark_app_valid_cancel_rollback(). On a battery unit that check used to
// be unreachable, so every OTA'd image silently reverted. This field is how you
// see the difference from outside the case.
inline const char* otaImageStateName() {
  const esp_partition_t* running = esp_ota_get_running_partition();
  if (!running) return "unknown";
  esp_ota_img_states_t st;
  if (esp_ota_get_state_partition(running, &st) != ESP_OK) return "undefined";
  switch (st) {
    case ESP_OTA_IMG_NEW:            return "new";
    case ESP_OTA_IMG_PENDING_VERIFY: return "pending";
    case ESP_OTA_IMG_VALID:          return "valid";
    case ESP_OTA_IMG_INVALID:        return "invalid";
    case ESP_OTA_IMG_ABORTED:        return "aborted";
    case ESP_OTA_IMG_UNDEFINED:      return "undefined";
    default:                         return "unknown";
  }
}

// Which partition is running. On the Arduino-ESP32 default partition table this
// is "app0" or "app1" -- NOT "ota_0"/"ota_1", which is what the ESP-IDF
// documentation shows and what was wrongly written here first. Confirmed against
// DW-01 on 26 Sep 2026.
//
// It alternates on every successful OTA, which is the value of reporting it: if
// the slot does not change after an update the image did not take, and if it
// changes back the image was reverted. Neither is visible in FIRMWARE_VERSION
// unless you remembered to bump it.
inline const char* otaRunningSlotName() {
  const esp_partition_t* p = esp_ota_get_running_partition();
  // label is a char[17] inside the struct, not a pointer, so it can never be
  // null -- testing it drew -Waddress. Only the partition pointer needs checking.
  return p ? p->label : "?";
}

// batteryPct, records and fingerprint are passed in because the two callers get
// them from different places. Everything else is global state either way.
// rms/noiseFloor/state describe what the machine is producing RIGHT NOW. Pass
// rms < 0 when the caller has no live reading (a battery unit between wakes),
// and they are reported as null rather than as a convincing-looking zero.
inline void buildStatusJson(char* out, size_t n, int batteryPct,
                            unsigned long records, const char* fingerprint,
                            float liveRms = -1.0f, const char* liveState = "",
                            unsigned liveQuiet = 0) {
  // Effective detector config, NOT the preset defaults. The whole point is to
  // expose overrides -- settings.quietSeconds is why this field exists.
  const bool washer = (settings.machineType == 1);
  const float thr = settings.runThreshold > 0.0f
                        ? settings.runThreshold
                        : (washer ? 0.120f : 0.080f);
  const unsigned quiet = settings.quietSeconds > 0
                             ? (unsigned)settings.quietSeconds
                             : (washer ? 360u : 180u);

  // laundry::rtc LIVES IN RTC MEMORY AND ONLY EXISTS IN POWER_MODE 1 --
  // main.cpp defines it inside that guard. Referencing it unconditionally here
  // linked fine against a mode 1 build and failed with "undefined reference to
  // laundry::rtc" the moment a mode 0 build was attempted.
  //
  // Not just a missing symbol either: mode 0 never deep-sleeps, so there is no
  // wake counter, and motion wake is a deep-sleep feature. Both fields are
  // INAPPLICABLE there rather than unknown, which is why wire reports null.
#if POWER_MODE == 1
  const char* wire = rtc.motionWireChecked
                         ? (rtc.motionWirePresent ? "true" : "false")
                         : "null";
  const unsigned long wakes = (unsigned long)rtc.wakeCount;
#else
  const char* wire = "null";
  const unsigned long wakes = 0UL;
#endif

  // null, not 0.0, when there is no live reading. A zero here would read as "the
  // machine is perfectly still", which is a measurement, and no measurement was
  // taken -- the same reasoning as wire and the cycle-record validity flags.
  char rmsStr[16];
  if (liveRms < 0.0f) {
    snprintf(rmsStr, sizeof(rmsStr), "null");
  } else {
    snprintf(rmsStr, sizeof(rmsStr), "%.4f", liveRms);
  }

  snprintf(out, n,
           "{\"device\":\"%s\",\"name\":\"%s\",\"fw\":\"%s\","
           "\"preset\":\"%s\",\"threshold\":%.3f,\"quiet\":%u,"
           "\"wire\":%s,\"battery\":%d,\"records\":%lu,"
           "\"rssi\":%d,\"bssid\":\"%s\",\"chan\":%d,"
           "\"uptime\":%lu,\"wakes\":%lu,\"reset\":\"%s\","
           "\"heap\":%lu,\"heapmin\":%lu,"
           "\"ntfy\":%s,\"mqtt\":%s,"
           "\"alerts\":\"%s%s%s\","
           "\"rms\":%s,\"state\":\"%s\",\"quiet_for\":%u,"
           "\"slot\":\"%s\",\"image\":\"%s\","
           "\"fingerprint\":\"%s\"}",
           deviceId(), settings.nodeName, FIRMWARE_VERSION,
           washer ? "washer" : "dryer", thr, quiet,
           // null when unchecked or inapplicable. Saying "false" when nothing
           // looked is worse than saying nothing -- it reads as a measurement
           // and is not one.
           wire,
           batteryPct, records,
           (int)WiFi.RSSI(), WiFi.BSSIDstr().c_str(), (int)WiFi.channel(),
           (unsigned long)(millis() / 1000UL), wakes,
           resetReasonName(),
           (unsigned long)ESP.getFreeHeap(),
           (unsigned long)ESP.getMinFreeHeap(),
           // Whether this unit can reach anyone at all, and with what. The
           // topic and host themselves are deliberately NOT here -- an ntfy
           // topic is a bearer token, and /api/status is the one endpoint
           // people paste into chats and issue trackers.
           (settings.ntfyEnabled && settings.ntfyTopic[0]) ? "true" : "false",
           (settings.mqttEnabled && settings.mqttHost[0]) ? "true" : "false",
           settings.alertCycleDone ? "done " : "",
           settings.alertReminders ? "remind " : "",
           settings.alertHealth ? "health" : "",
           rmsStr, liveState ? liveState : "", liveQuiet,
           otaRunningSlotName(), otaImageStateName(),
           fingerprint ? fingerprint : "");
}

}  // namespace laundry
