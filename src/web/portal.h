// portal.h - Captive-portal setup mode.
//
// The device becomes a WiFi access point named "drumwise-setup-xxxxxx". The
// customer joins it with any phone; the setup page opens by itself.
//
// WHY A CAPTIVE PORTAL AND NOT BLUETOOTH OR AN APP
// -----------------------------------------------
// It is the only method that works on every phone and laptop ever made, with no
// app to install, no cable, and no dependency on which browser they happen to
// use. Improv-over-BLE is slicker but is desktop-Chrome-only in practice, which
// silently excludes any customer whose only computer is an iPhone.
//
// HOW THE AUTO-OPEN WORKS
// -----------------------
// Phones test for internet access on joining a network by fetching a known URL
// and checking for an exact response. iOS asks for /hotspot-detect.html and
// wants the literal word "Success"; Android fetches /generate_204 and wants a
// 204. Answering those with a redirect instead is what makes the OS conclude
// "this network wants me to log in" and pop the page up unprompted. Handling
// them is the difference between setup Just Working and a support call telling
// people to type an IP address.
//
// The DNS server answers every query with our own address, so whatever URL the
// phone tries, it lands here.

#pragma once

#include <Arduino.h>
#include <DNSServer.h>
#include <WebServer.h>
#include <WiFi.h>
#if OTA_ENABLED
#include <Update.h>
#endif

#include "core/config.h"
#if DATALOG_ENABLED
#include "health/datalog.h"
#include "health/feedback.h"
#include "core/diag.h"
#endif
#include "sensing/detector.h"
#include "web/font_subset.h"
#include "web/portal_page.h"
#include "web/settings_api.h"
#include "web/status.h"
#include "core/settings.h"

namespace laundry {

class Portal {
 public:
  Portal(Preferences& prefs, Detector*& det) : prefs_(prefs), det_(det) {}

  // Live values the calibration readout displays, pushed in from the sample loop.
  void updateLive(float rms, float threshold, State state, uint32_t quietSec) {
    rms_ = rms;
    thr_ = threshold;
    state_ = state;
    quiet_ = quietSec;
  }
  void updateAmbient(int16_t tempCentiC, uint16_t humidityCentiPct,
                     bool valid) {
    ambientTempCentiC_ = tempCentiC;
    humidityCentiPct_ = humidityCentiPct;
    ambientValid_ = valid;
  }

  bool saved() const { return saved_; }

  // Maintenance mode means the device is already set up and the customer is here
  // to change something or install firmware. The page hides the "first-time
  // setup" framing and shows the update section.
  void setMaintenance(bool on) { maintenance_ = on; }

  // -1 when there is no fuel gauge. Used to apply the same battery guard to a
  // portal upload as to a network update.
  void setBatteryPct(int pct) { batteryPct_ = pct; }
  void setPowerStatus(bool externalPower, bool gaugeOk) {
    externalPower_ = externalPower;
    gaugeOk_ = gaugeOk;
  }

  // Unattested hardware is refused updates, same as over the network. Set from
  // main.cpp so the rule lives in exactly one place.
  void setAttested(bool ok) { attested_ = ok; }

  // The on-network server's TLS fingerprint, shown on this page.
  //
  // This is the ONLY place a customer can obtain it over a channel that is
  // already authenticated -- the setup AP is WPA2 with a per-device password.
  // Displaying it here is what converts the later browser warning from a blind
  // click-through into an actual verification, and it is why SETUP.md can tell
  // them that seeing that warning a second time means something is wrong.
  void setCertFingerprint(const char* fp) { certFp_ = fp; }

#if DATALOG_ENABLED
  void setDataLog(DataLog* dl) { log_ = dl; }
#endif

  void begin() {
    // apName() is the single source of truth -- main.cpp prints the same call
    // onto the unit label. Do not rebuild this string here.
    const char* ap = apName();

    WiFi.mode(WIFI_AP_STA);  // STA too, so we can scan while hosting the AP
    WiFi.softAPConfig(IPAddress(192, 168, 4, 1), IPAddress(192, 168, 4, 1),
                      IPAddress(255, 255, 255, 0));
    // WPA2, not open. An open setup AP means anyone in radio range during the
    // setup window can configure the device, and worse, can read back settings.
    // The password is per-device, survives factory reset, and is printed at
    // flash time so it can go on the label.
    const char* pw = apPassword();
    if (strlen(pw) >= 8) {
      WiFi.softAP(ap, pw);
    } else {
      WiFi.softAP(ap);  // should not happen; fail open rather than unbootable
      Serial.println("[portal] WARNING: no AP password, setup network is OPEN");
    }
    delay(300);

    dns_.setErrorReplyCode(DNSReplyCode::NoError);
    dns_.start(53, "*", IPAddress(192, 168, 4, 1));

    server_.on("/", HTTP_GET, [this] { sendPage(); });
    server_.on("/f.woff", HTTP_GET, [this] { sendFont(); });
    server_.on("/api/scan", HTTP_GET, [this] { apiScan(); });
    server_.on("/api/status", HTTP_GET, [this] { apiStatus(); });
    // /api/diag is NOT /api/status, and the split is deliberate.
    //
    // /api/status feeds the live setup page -- rms, state, maint -- and
    // portal_page.h's JavaScript parses those keys by name. Its shape is a UI
    // contract and cannot absorb diagnostic fields.
    //
    // /api/diag is the fleet payload, identical to what netserver.h serves, and
    // THIS is the copy that works on a battery unit: netserver only runs when
    // loop() runs, which a POWER_MODE 1 device never reaches. On battery the
    // route in is the button and this portal.
    server_.on("/api/diag", HTTP_GET, [this] { apiDiag(); });
    // THE BANNER. On a bonded battery unit this portal is the only surface that
    // exists, so it is the only place the boot log can be read at all -- see
    // diag.h. Same path as the LAN server's, so the field procedure is one URL
    // regardless of how you reached the device.
    server_.on("/api/diag.txt", HTTP_GET, [this] {
      char* buf = (char*)malloc(laundry::DIAG_SIZE + 1);
      if (!buf) { server_.send(500, "text/plain", "oom"); return; }
      laundry::diagRead(buf, laundry::DIAG_SIZE + 1);
      server_.send(200, "text/plain", buf);
      free(buf);
    });
    server_.on("/api/settings", HTTP_GET, [this] { apiSettings(); });
    server_.on("/api/topic", HTTP_GET, [this] { apiTopic(); });
    server_.on("/api/test", HTTP_GET, [this] { apiTest(); });
    server_.on("/api/save", HTTP_POST, [this] { apiSave(); });
#if DATALOG_ENABLED
    // Deliberately a plain file download rather than JSON. The customer taps a
    // link and gets a CSV they can email; you open it in anything. No app, no
    // account, no upload endpoint of yours to run.
    server_.on("/api/log.csv", HTTP_GET, [this] { apiLogCsv(); });
    server_.on("/api/feedback", HTTP_POST, [this] { apiFeedback(); });
#endif
#if OTA_ENABLED
    // Firmware upload. WebServer needs two handlers: the second receives the
    // body in chunks as it arrives, the first replies once it is finished.
    server_.on("/api/update", HTTP_POST, [this] { apiUpdateDone(); },
               [this] { apiUpdateChunk(); });
#endif

    // OS connectivity probes. Answering with a redirect is what triggers the
    // automatic pop-up of the setup page.
    server_.on("/generate_204", HTTP_GET, [this] { redirect(); });        // Android
    server_.on("/gen_204", HTTP_GET, [this] { redirect(); });             // Android
    server_.on("/hotspot-detect.html", HTTP_GET, [this] { redirect(); }); // iOS
    server_.on("/library/test/success.html", HTTP_GET, [this] { redirect(); });
    server_.on("/ncsi.txt", HTTP_GET, [this] { redirect(); });            // Windows
    server_.on("/connecttest.txt", HTTP_GET, [this] { redirect(); });     // Windows
    server_.on("/canonical.html", HTTP_GET, [this] { redirect(); });      // Firefox
    server_.onNotFound([this] { redirect(); });

    server_.begin();

    Serial.println();
    Serial.printf("=== %s MODE ===\n",
                  maintenance_ ? "MAINTENANCE" : "SETUP");
    Serial.printf("  Join WiFi network : %s\n", ap);
    Serial.printf("  Then open         : http://192.168.4.1\n");
    Serial.println("  (the page should open on its own)");
    Serial.println();
  }

  void handle() {
    dns_.processNextRequest();
    server_.handleClient();
#if OTA_ENABLED
    if (rebootAfterUpdate_ != 0 && millis() > rebootAfterUpdate_) {
      Serial.println("[portal] rebooting into new firmware");
      Serial.flush();
      delay(100);
      ESP.restart();
    }
#endif
  }

  void end() {
    server_.stop();
    dns_.stop();
    WiFi.softAPdisconnect(true);
  }

 private:
  // SSIDs are chosen by whoever is broadcasting them, i.e. by an attacker if
  // they want to be. Escaping only quotes and backslashes is not enough: a raw
  // newline or control byte in an SSID breaks out of the JSON string and can
  // inject arbitrary structure into a document the setup page then parses.
  // Control characters are escaped, and anything non-ASCII is dropped rather
  // than risking a malformed UTF-8 sequence.
  static String jsonEscape(const String& in) {
    String out;
    for (size_t i = 0; i < in.length(); ++i) {
      const unsigned char c = (unsigned char)in[i];
      if (c == '"' || c == '\\') {
        out += '\\';
        out += (char)c;
      } else if (c < 0x20 || c == 0x7f) {
        char esc[7];
        snprintf(esc, sizeof(esc), "\\u%04x", c);
        out += esc;
      } else if (c < 0x80) {
        out += (char)c;
      }
    }
    return out;
  }

  void redirect() {
    server_.sendHeader("Location", "http://192.168.4.1/", true);
    server_.send(302, "text/plain", "");
  }

  // The wordmark's typeface. The setup AP has no internet, so this is the only
  // way the first screen a customer ever sees renders in the brand face rather
  // than the system one -- which is the whole reason the font ships in flash.
  //
  // Cached for a year, unlike the page above: the page must not be stale after a
  // firmware update, but eight letter shapes are safe to keep. On the captive
  // portal it will usually be fetched exactly once anyway.
  void sendFont() {
    server_.sendHeader("Cache-Control", "public, max-age=31536000, immutable");
    server_.send_P(200, "font/woff", (const char*)FONT_SUBSET_WOFF,
                   FONT_SUBSET_WOFF_LEN);
  }

  void sendPage() {
    // Tell the browser not to cache: a stale setup page after a firmware update
    // is a confusing failure to debug remotely.
    server_.sendHeader("Cache-Control", "no-store");
    server_.send_P(200, "text/html", PORTAL_HTML);
  }

#if DATALOG_ENABLED
  // Streamed in chunks. 5120 records is around 500 KB of CSV, far more than
  // will fit in RAM, so it is sent as it is read.
  void apiDiag() {
    char body[1024];
    char latestSeq[16] = "null";
    uint32_t seq = 0;
    if (log_ && log_->latestSequence(seq))
      snprintf(latestSeq, sizeof(latestSeq), "%u", (unsigned)seq);
    laundry::buildStatusJson(body, sizeof(body), batteryPct_, externalPower_,
                             gaugeOk_,
#if DATALOG_ENABLED
                             log_ ? (unsigned long)log_->writtenCount() : 0UL,
#else
                             0UL,
#endif
                             certFp_, -1.0f, "", 0, ambientValid_,
                             ambientTempCentiC_, humidityCentiPct_, latestSeq);
    server_.send(200, "application/json", body);
  }

  void apiLogCsv() {
    if (!log_ || !log_->ready()) {
      server_.send(503, "text/plain", "logging unavailable");
      return;
    }
    char name[64];
    snprintf(name, sizeof(name), "attachment; filename=laundry-%s.csv",
             deviceId());
    server_.sendHeader("Content-Disposition", name);
    server_.setContentLength(CONTENT_LENGTH_UNKNOWN);
    server_.send(200, "text/csv", "");
    server_.sendContent(DataLog::csvHeader());

    const uint32_t start = log_->oldestIndex();
    const uint32_t n = log_->availableCount();
    String chunk;
    chunk.reserve(2048);
    char line[224];
    uint32_t emitted = 0;
    for (uint32_t i = 0; i < n; ++i) {
      CycleRecord r;
      if (!log_->read(start + i, r)) continue;
      DataLog::csvLine(r, line, sizeof(line));
      chunk += line;
      ++emitted;
      if (chunk.length() > 1536) {
        server_.sendContent(chunk);
        chunk = "";
      }
    }
    if (chunk.length()) server_.sendContent(chunk);
    server_.sendContent("");
    Serial.printf("[log] exported %u records over HTTP\n", (unsigned)emitted);
  }

  void apiFeedback() {
    if (!log_ || !log_->ready()) {
      server_.send(503, "text/plain", "logging unavailable");
      return;
    }
    const String seq = server_.arg("seq");
    const String tag = server_.arg("tag");
    char payload[64];
    const int n = snprintf(payload, sizeof(payload), "%s:%s",
                           seq.c_str(), tag.c_str());
    uint32_t target = 0;
    uint16_t flags = 0;
    if (n < 0 || (size_t)n >= sizeof(payload) ||
        !laundry::parseFeedbackPayload(payload, (size_t)n, target, flags)) {
      server_.send(400, "application/json",
                   "{\"ok\":false,\"err\":\"invalid feedback\"}");
      return;
    }
    if (!log_->markBySeq(target, flags)) {
      server_.send(409, "application/json",
                   "{\"ok\":false,\"err\":\"cycle not available\"}");
      return;
    }
    server_.send(200, "application/json", "{\"ok\":true}");
  }
#endif

  // SCANNING IS ASYNCHRONOUS, AND IT HAS TO BE.
  //
  //
  // It is slow for a structural reason, not a fixable one: the portal runs
  // WIFI_AP_STA deliberately, so the radio must keep beaconing the setup AP on
  // its own channel while hopping channels to scan. That time-slicing stretches
  // a 2-4 second standalone scan out by an order of magnitude, and the phone's
  // link to the AP stutters while it happens, adding its own retries.
  //
  // So: start the scan, answer immediately, let the page poll. The scan is no
  // faster, but nothing is blocked while it runs.
  void apiScan() {
    const int16_t st = WiFi.scanComplete();

    if (st == WIFI_SCAN_RUNNING) {
      server_.send(200, "application/json", "{\"scanning\":true}");
      return;
    }
    if (st == WIFI_SCAN_FAILED) {   // also the idle state: nothing started yet
      // 150 ms per channel, not the 300 ms default. APs beacon about every
      // 102 ms, so 150 still catches one, and this is an active scan sending
      // probe requests anyway. Halves the time spent per channel.
      WiFi.scanNetworks(/*async=*/true, /*show_hidden=*/false,
                        /*passive=*/false, /*max_ms_per_chan=*/150);
      server_.send(200, "application/json", "{\"scanning\":true}");
      return;
    }

    const int n = st;
    String j = "{\"nets\":[";
    // Cap the list: a block of flats can return 40 networks, which makes the
    // dropdown unusable and the JSON large enough to matter on a small heap.
    const int lim = n > 20 ? 20 : n;
    for (int i = 0; i < lim; ++i) {
      if (i) j += ',';
      j += "{\"s\":\"" + jsonEscape(WiFi.SSID(i)) +
           "\",\"r\":" + String(WiFi.RSSI(i)) +
           ",\"e\":" + String(WiFi.encryptionType(i) == WIFI_AUTH_OPEN ? 0 : 1) +
           "}";
    }
    j += "]}";
    WiFi.scanDelete();
    server_.send(200, "application/json", j);
  }

  void apiStatus() {
    char buf[512];
    char ambientTemp[16], humidity[16];
    char latestSeq[16] = "null";
#if DATALOG_ENABLED
    uint32_t latest = 0;
    if (log_ && log_->latestSequence(latest))
      snprintf(latestSeq, sizeof(latestSeq), "%u", (unsigned)latest);
#endif
    if (ambientValid_) {
      snprintf(ambientTemp, sizeof(ambientTemp), "%.2f",
               ambientTempCentiC_ / 100.0);
      snprintf(humidity, sizeof(humidity), "%.2f",
               humidityCentiPct_ / 100.0);
    } else {
      snprintf(ambientTemp, sizeof(ambientTemp), "null");
      snprintf(humidity, sizeof(humidity), "null");
    }
    snprintf(buf, sizeof(buf),
             "{\"id\":\"%s\",\"rms\":%.4f,\"thr\":%.4f,\"state\":\"%s\","
             "\"quiet\":%u,\"name\":\"%s\",\"maint\":%s,\"fw\":\"%s\","
             "\"fp\":\"%s\",\"logged\":%u,\"ambient_valid\":%s,"
             "\"ambient_temp_c\":%s,\"humidity_pct\":%s,"
             "\"latest_seq\":%s}",
             deviceId(), rms_, thr_, stateName(state_), (unsigned)quiet_,
             settings.nodeName, maintenance_ ? "true" : "false",
             FIRMWARE_VERSION, certFp_ ? certFp_ : "",
#if DATALOG_ENABLED
             log_ ? (unsigned)log_->availableCount() : 0u,
#else
             0u,
#endif
             ambientValid_ ? "true" : "false", ambientTemp, humidity,
             latestSeq);
    server_.send(200, "application/json", buf);
  }

  // Deliberately returns NO secrets. Passwords were never included, and the
  // ntfy topic is now excluded too: on the public ntfy.sh server the topic name
  // IS the credential -- anyone holding it can read every alert and post fake
  // ones. Echoing it back to the setup page meant a single visit to the portal
  // leaked it permanently. "hasNtfy" tells the page whether one is configured
  // without disclosing what it is.
  // THE NTFY TOPIC IS RETURNED IN FULL, and that is a deliberate reversal.
  // The exposure is small and already accepted elsewhere: this endpoint is
  // behind the setup AP's WPA2 password, which the firmware prints in clear text
  // in the boot banner and tells you to put on a label. The Wi-Fi and MQTT
  // passwords stay hidden, because those are credentials for someone else's
  // system and nobody needs to read them back.
  void apiSettings() {
    char buf[512];
    snprintf(buf, sizeof(buf),
             "{\"ssid\":\"%s\",\"name\":\"%s\",\"mtype\":%u,\"duty\":%u,"
             "\"ntfy\":\"%s\",\"hasNtfy\":%s,"
             "\"mhost\":\"%s\",\"mqttEnabled\":%s,\"mport\":%u,\"muser\":\"%s\","
             "\"thr\":%.3f,\"quiet\":%u,\"aDone\":%s,\"aRemind\":%s,"
             "\"aHealth\":%s,\"lockoutEnabled\":%s,\"lockoutMinutes\":%u}",
             settings.wifiSsid, settings.nodeName, settings.machineType,
             settings.dutyProfile, settings.ntfyTopic,
             settings.ntfyTopic[0] ? "true" : "false",
             settings.mqttHost, settings.mqttEnabled ? "true" : "false",
             settings.mqttPort, settings.mqttUser,
             settings.runThreshold, settings.quietSeconds,
             settings.alertCycleDone ? "true" : "false",
             settings.alertReminders ? "true" : "false",
             settings.alertHealth ? "true" : "false",
             settings.lockoutEnabled ? "true" : "false",
             settings.lockoutMinutes);
    server_.send(200, "application/json", buf);
  }

  void apiTopic() {
    char t[48];
    randomNtfyTopic(t, sizeof(t));
    char buf[80];
    snprintf(buf, sizeof(buf), "{\"topic\":\"%s\"}", t);
    server_.send(200, "application/json", buf);
  }

  // Test notifications need real internet, which the device does not have while
  // it is only an access point. Report that honestly rather than appearing to
  // succeed -- a "sent" message for something that never left the device is
  // worse than no button at all.
  void apiTest() {
    if (WiFi.status() != WL_CONNECTED) {
      server_.send(200, "application/json",
                   "{\"ok\":false,\"err\":\"not on your WiFi yet\"}");
      return;
    }
    server_.send(200, "application/json", "{\"ok\":true}");
    testTopic_ = server_.arg("topic");
    testRequested_ = true;
  }

#if OTA_ENABLED
  // Receives the uploaded firmware in chunks straight into the inactive OTA
  // slot. The running image is untouched until Update.end() succeeds, and if the
  // upload is abandoned half way the device simply carries on as before.
  //
  // The image still has to carry a valid signature, so an uploaded file is no
  // more trusted than one fetched over the network -- a customer cannot be
  // tricked into installing something hostile by being sent a file.
  void apiUpdateChunk() {
    HTTPUpload& up = server_.upload();
    if (up.status == UPLOAD_FILE_START) {
      uploadOk_ = false;
      uploadBytes_ = 0;
      uploadRefused_ = nullptr;

      // AUDIT FIX: an unconfigured unit has no business accepting firmware. It
      // may be sitting on a shelf broadcasting its setup AP, and accepting
      // uploads there widens the window for no benefit.
      if (!maintenance_) {
        uploadRefused_ = "device is not set up yet";
        Serial.println("[portal] upload refused: not in maintenance mode");
        return;
      }

      if (!attested_) {
        uploadRefused_ = "this hardware is not a registered unit";
        Serial.println("[portal] upload refused: device not attested");
        return;
      }

      // AUDIT FIX: the MQTT update path refuses below 40% battery but this one
      // did not, so the portal was a way around the guard. Same rule both ways.
      if (batteryPct_ >= 0 && batteryPct_ < 40) {
        uploadRefused_ = "battery too low, charge it first";
        Serial.printf("[portal] upload refused at %d%% battery\n", batteryPct_);
        return;
      }

      Serial.printf("[portal] firmware upload starting: %s\n",
                    up.filename.c_str());
      if (!::Update.begin(UPDATE_SIZE_UNKNOWN, U_FLASH)) {
        Serial.printf("[portal] cannot begin update: %s\n",
                      ::Update.errorString());
      }
    } else if (uploadRefused_) {
      return;  // swallow the rest of a refused upload
    } else if (up.status == UPLOAD_FILE_WRITE) {
      if (::Update.write(up.buf, up.currentSize) != up.currentSize) {
        Serial.printf("[portal] write failed: %s\n", ::Update.errorString());
      }
      uploadBytes_ += up.currentSize;
    } else if (up.status == UPLOAD_FILE_END) {
      uploadOk_ = ::Update.end(true);
      Serial.printf("[portal] upload %s after %u bytes%s%s\n",
                    uploadOk_ ? "accepted" : "REJECTED",
                    (unsigned)uploadBytes_, uploadOk_ ? "" : ": ",
                    uploadOk_ ? "" : ::Update.errorString());
    } else if (up.status == UPLOAD_FILE_ABORTED) {
      ::Update.abort();
      Serial.println("[portal] upload aborted, firmware unchanged");
    }
  }

  void apiUpdateDone() {
    if (uploadRefused_) {
      char buf[160];
      snprintf(buf, sizeof(buf), "{\"ok\":false,\"err\":\"%s\"}",
               uploadRefused_);
      server_.send(200, "application/json", buf);
      return;
    }
    if (uploadOk_) {
      server_.send(200, "application/json", "{\"ok\":true}");
      rebootAfterUpdate_ = millis() + 800;  // let the reply reach the browser
    } else {
      char buf[160];
      snprintf(buf, sizeof(buf),
               "{\"ok\":false,\"err\":\"%s\"}", ::Update.errorString());
      server_.send(200, "application/json", buf);
    }
  }
#endif

  void apiSave() {
    String ssid = server_.arg("ssid");
    if (ssid.length() == 0) ssid = settings.wifiSsid;
    String pass = server_.arg("pass");
    if (pass.length() == 0 && ssid == settings.wifiSsid) {
      pass = settings.wifiPass;
    }

    if (ssid.length() == 0) {
      server_.send(200, "application/json",
                   "{\"ok\":false,\"err\":\"choose a Wi-Fi network\"}");
      return;
    }
    if (ssid.length() >= sizeof(settings.wifiSsid) ||
        pass.length() >= sizeof(settings.wifiPass)) {
      server_.send(200, "application/json",
                   "{\"ok\":false,\"err\":\"network name or password is too long\"}");
      return;
    }

    // Keep the setup AP available while testing the proposed station
    // credentials. Do not commit any settings until the network accepts them.
    WiFi.persistent(false);
    WiFi.mode(WIFI_AP_STA);
    WiFi.disconnect(false, false);
    const uint32_t disconnectStart = millis();
    while (WiFi.status() == WL_CONNECTED &&
           millis() - disconnectStart < 2000) {
      delay(50);
    }
    if (WiFi.status() == WL_CONNECTED) {
      Serial.println("[portal] Wi-Fi did not disconnect for credential test");
      server_.send(
          200, "application/json",
          "{\"ok\":false,\"err\":\"Could not start a fresh Wi-Fi test; "
          "settings were not saved. Try again.\"}");
      return;
    }
    WiFi.begin(ssid.c_str(), pass.c_str());

    const uint32_t start = millis();
    while (WiFi.status() != WL_CONNECTED && millis() - start < 15000) {
      delay(100);
    }
    if (WiFi.status() != WL_CONNECTED) {
      const int status = (int)WiFi.status();
      WiFi.disconnect(false, false);
      Serial.printf("[portal] Wi-Fi validation failed (status %d); settings unchanged\n",
                    status);
      server_.send(
          200, "application/json",
          "{\"ok\":false,\"err\":\"Could not connect. Check the password, "
          "2.4 GHz network, and signal; settings were not saved.\"}");
      return;
    }

    // Body lives in settings_api.h so the LAN server writes settings the same
    // way this does. Only the argument lookup and the HTTP reply differ.
    const auto r = laundry::applySettings(
        [&](const char* k) { return server_.arg(k); }, prefs_);

    if (r == laundry::SaveResult::NoSsid) {
      server_.send(200, "application/json",
                   "{\"ok\":false,\"err\":\"no network chosen\"}");
      return;
    }
    if (r == laundry::SaveResult::NoMqttHost) {
      server_.send(200, "application/json",
                   "{\"ok\":false,\"err\":\"enter a broker address to enable MQTT\"}");
      return;
    }
    if (r == laundry::SaveResult::InvalidMqttState) {
      server_.send(200, "application/json",
                   "{\"ok\":false,\"err\":\"invalid MQTT setting\"}");
      return;
    }
    if (r == laundry::SaveResult::InvalidSecuritySettings) {
      server_.send(200, "application/json",
                   "{\"ok\":false,\"err\":\"invalid lockout setting\"}");
      return;
    }
    if (r == laundry::SaveResult::StorageError) {
      server_.send(500, "application/json",
                   "{\"ok\":false,\"err\":\"Could not save settings to the "
                   "device; settings were not changed.\"}");
      return;
    }
    Serial.println("[portal] Wi-Fi validated; settings saved");
    server_.send(200, "application/json", "{\"ok\":true}");
    saved_ = true;
  }

 public:
  bool testRequested_ = false;
  String testTopic_;

 private:
  Preferences& prefs_;
  Detector*& det_;
  WebServer server_{80};
  DNSServer dns_;
  bool maintenance_ = false;
  int batteryPct_ = -1;
  bool externalPower_ = false;
  bool gaugeOk_ = false;
  const char* certFp_ = nullptr;
#if DATALOG_ENABLED
  DataLog* log_ = nullptr;
#endif
  bool attested_ = true;
#if OTA_ENABLED
  bool uploadOk_ = false;
  const char* uploadRefused_ = nullptr;
  size_t uploadBytes_ = 0;
  uint32_t rebootAfterUpdate_ = 0;
#endif
  float rms_ = 0.0f, thr_ = 0.0f;
  State state_ = State::Settling;
  uint32_t quiet_ = 0;
  int16_t ambientTempCentiC_ = 0;
  uint16_t humidityCentiPct_ = 0;
  bool ambientValid_ = false;
  bool saved_ = false;
};

}  // namespace laundry
