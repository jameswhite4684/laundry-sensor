// ota.h - Wireless firmware update, built for a 60-unit site.
//
// WHY NOT A USB STICK
// -------------------
// The obvious idea -- plug a thumb drive into each sensor and let it flash
// itself -- is not possible on this hardware, and it is worth being clear about
// why rather than half-implementing it.
//
// The ESP32-C6's USB peripheral is USB-Serial-JTAG: DEVICE mode only. It can
// present itself to a computer as a serial port, which is how you flash it. It
// has no USB HOST controller, so it cannot enumerate, power, or read a mass
// storage device. No amount of firmware fixes that; it needs different silicon
// (an S2/S3 with USB-OTG, or a separate host chip), which would cost more, draw
// more, and still be slower than the network.
//
// WHAT ACTUALLY SCALES
// --------------------
//   1 unit    portal upload. Hold BOOT, join the setup AP, choose a file.
//   1-5 units USB cable from a laptop. esptool can reset the C6 into download
//             mode over USB-Serial-JTAG on its own, so no button holding -- but
//             it is still one cable and one crouch behind a machine per unit.
//   60 units  THIS FILE. One MQTT publish, every unit updates on its next wake.
//             No physical access, no cable, nobody moving machines.
//
// THE SECURITY MODEL, WHICH IS THE WHOLE POINT
// --------------------------------------------
// Authenticity comes from a SIGNATURE checked by the ESP-IDF OTA layer, not from
// trusting the transport. Enable signed app verification (see OTA.md) and
// esp_ota_write() itself rejects any image not signed with your private key.
//
// That decoupling is what makes fleet updating practical: because the signature
// is what protects you, the image can be served from a plain HTTP server on a
// technician's laptop over the laundromat's own WiFi. No TLS to configure, no
// certificate to maintain, no cloud service to keep alive, and nothing an
// attacker on that network can do with it.
//
// The MD5 below is NOT a security control. It catches truncated downloads and
// the wrong file being served. Do not confuse it with the signature.

#pragma once

#include <Arduino.h>
#include <HTTPClient.h>
#include <Update.h>
#include <WiFi.h>
#include <esp_ota_ops.h>

#include "core/config.h"
#include "core/settings.h"

// NOTE ON THE :: PREFIX BELOW
// --------------------------
// detector.h already declares `struct Update` inside namespace laundry (the
// per-window detector result). Everything in this file is also inside namespace
// laundry, so an unqualified `Update` resolves to that struct rather than to
// Arduino's global Update object, and the code fails to compile with a confusing
// "expected primary-expression" error. `::Update` is therefore required, not
// stylistic.

namespace laundry {

// Refuse to update below this charge. A brownout part-way through writing the
// inactive slot is survivable thanks to rollback, but repeatedly half-writing a
// slot on a dying battery is how a fleet update turns into 60 site visits.
static const int OTA_MIN_BATTERY_PCT = 40;

struct OtaRequest {
  char url[192];
  char md5[33];
  char version[16];
  bool valid = false;
};

// Parse the OTA command payload. Deliberately hand-rolled and strict rather
// than pulling in a JSON parser: this is the one message that can replace all
// the running code, so its parser should be as small as possible.
//
// Expected: {"url":"http://10.0.0.5:8000/fw.bin","md5":"...","version":"1.2.0"}
inline OtaRequest parseOtaCommand(const char* payload, size_t len) {
  OtaRequest r;
  if (!payload || len == 0 || len > 512) return r;

  auto field = [&](const char* key, char* dst, size_t dstLen) -> bool {
    char pat[24];
    snprintf(pat, sizeof(pat), "\"%s\"", key);
    const char* p = strstr(payload, pat);
    if (!p) return false;
    p = strchr(p + strlen(pat), ':');
    if (!p) return false;
    p = strchr(p, '"');
    if (!p) return false;
    ++p;
    const char* end = strchr(p, '"');
    if (!end) return false;
    const size_t n = (size_t)(end - p);
    if (n == 0 || n >= dstLen) return false;
    memcpy(dst, p, n);
    dst[n] = 0;
    return true;
  };

  if (!field("url", r.url, sizeof(r.url))) return r;
  if (!field("md5", r.md5, sizeof(r.md5))) return r;
  field("version", r.version, sizeof(r.version));

  // Only plain HTTP or HTTPS, and reject anything with whitespace or control
  // characters that a malformed publish could smuggle in.
  const bool schemeOk = (strncmp(r.url, "http://", 7) == 0) ||
                        (strncmp(r.url, "https://", 8) == 0);
  if (!schemeOk) return r;
  for (const char* c = r.url; *c; ++c) {
    if ((unsigned char)*c <= 0x20 || (unsigned char)*c == 0x7f) return r;
  }
  if (strlen(r.md5) != 32) return r;

  r.valid = true;
  return r;
}

// Has this exact version already been applied? Stops a retained MQTT command
// from causing every unit to re-flash itself on every single boot, forever.
inline bool otaAlreadyApplied(Preferences& prefs, const char* version) {
  if (!version || !version[0]) return false;
  char seen[16] = {0};
  prefs.getBytes("otaver", seen, sizeof(seen) - 1);
  return strncmp(seen, version, sizeof(seen) - 1) == 0;
}

inline void otaRecordApplied(Preferences& prefs, const char* version) {
  if (version && version[0]) {
    prefs.putBytes("otaver", version, strnlen(version, 15) + 1);
  }
}

// Download and install. Returns false and leaves the running firmware untouched
// on any failure. On success it reboots and does not return.
inline bool otaApply(const OtaRequest& req, int batteryPct) {
  if (!req.valid) {
    Serial.println("[ota] malformed command, ignored");
    return false;
  }
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("[ota] no network");
    return false;
  }
  if (batteryPct >= 0 && batteryPct < OTA_MIN_BATTERY_PCT) {
    Serial.printf("[ota] refusing at %d%% battery (need %d%%)\n", batteryPct,
                  OTA_MIN_BATTERY_PCT);
    return false;
  }

  Serial.printf("[ota] fetching %s (version %s)\n", req.url,
                req.version[0] ? req.version : "?");

  WiFiClient client;
  HTTPClient http;
  if (!http.begin(client, req.url)) {
    Serial.println("[ota] bad URL");
    return false;
  }
  const int code = http.GET();
  if (code != 200) {
    Serial.printf("[ota] HTTP %d\n", code);
    http.end();
    return false;
  }

  const int total = http.getSize();
  if (total <= 0) {
    Serial.println("[ota] server did not give a content length");
    http.end();
    return false;
  }

  // U_FLASH writes to the inactive OTA slot; the running image is not touched
  // until the bootloader is repointed at the end.
  if (!::Update.begin((size_t)total, U_FLASH)) {
    Serial.printf("[ota] cannot begin: %s\n", ::Update.errorString());
    http.end();
    return false;
  }
  // Integrity only -- authenticity is the signature checked by the OTA layer.
  ::Update.setMD5(req.md5);

  const size_t written = ::Update.writeStream(*http.getStreamPtr());
  http.end();

  if (written != (size_t)total) {
    Serial.printf("[ota] short write %u/%d\n", (unsigned)written, total);
    ::Update.abort();
    return false;
  }
  if (!::Update.end(true)) {
    // Reaches here on MD5 mismatch and on signature rejection.
    Serial.printf("[ota] rejected: %s\n", ::Update.errorString());
    return false;
  }

  Serial.println("[ota] installed, rebooting into the new slot");
  Serial.flush();
  delay(200);
  ESP.restart();
  return true;  // not reached
}

// ---------------------------------------------------------------------------
// Rollback confirmation
// ---------------------------------------------------------------------------
// With rollback enabled the bootloader starts a freshly written image in a
// PENDING_VERIFY state. If nothing marks it valid, the NEXT boot reverts to the
// previous slot automatically.
//
// So this must be called only after the new firmware has proved it actually
// works -- for this device, that it can talk to the accelerometer and reach the
// network. Calling it unconditionally at the top of setup() is a common mistake
// that turns rollback into decoration.
// Is the running image still on probation?
//
// THIS HAS TO DRIVE THE DECISION TO USE THE RADIO, not just report on it.
//
// otaConfirmHealthy() below requires WiFi to be up, which is correct -- a build
// that cannot reach the network is not healthy. But in POWER_MODE 1 the radio
// is only brought up when there is something to report, so a freshly OTA'd
// image can wake, find a quiet machine, sleep without ever trying, and be
// reverted on the next wake despite being perfectly good.
//
// "Nothing to report" and "cannot reach the network" are different conditions,
// and conflating them is what made OTA unsafe for battery units. So a pending
// image is itself a reason to bring the radio up -- see mustReport in main.cpp.
inline bool otaPendingVerify() {
  const esp_partition_t* running = esp_ota_get_running_partition();
  esp_ota_img_states_t state;
  if (esp_ota_get_state_partition(running, &state) != ESP_OK) return false;
  return state == ESP_OTA_IMG_PENDING_VERIFY;
}

inline void otaConfirmHealthy() {
  const esp_partition_t* running = esp_ota_get_running_partition();
  esp_ota_img_states_t state;
  if (esp_ota_get_state_partition(running, &state) != ESP_OK) return;
  if (state != ESP_OTA_IMG_PENDING_VERIFY) return;

  if (esp_ota_mark_app_valid_cancel_rollback() == ESP_OK) {
    Serial.println("[ota] new firmware confirmed healthy, rollback cancelled");
  } else {
    Serial.println("[ota] WARNING: could not confirm image");
  }
}

// Call when the new firmware has failed its own checks, to go back deliberately
// rather than waiting for a watchdog.
inline void otaRollbackNow() {
  Serial.println("[ota] rolling back to previous firmware");
  Serial.flush();
  esp_ota_mark_app_invalid_rollback_and_reboot();
}

inline const char* otaRunningSlot() {
  const esp_partition_t* p = esp_ota_get_running_partition();
  return p ? p->label : "?";
}

}  // namespace laundry
