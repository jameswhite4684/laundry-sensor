// netserver.h - HTTPS maintenance server on the customer's own network.
//
// which is exactly the manual labour the tool exists to remove.
//
// It also fixes iOS. An iPhone joining a network with no internet opens the
// Captive Network Assistant, a stripped WebView where file uploads are unreliable
// and downloads generally do not work at all. That breaks firmware upload and CSV
// download on half the phones in existence. Once the device is on the customer's
// real network, they use a real browser and both work.
//
// WHY THIS IS TLS AND THE PORTAL IS NOT
// -------------------------------------
// Not an inconsistency. The setup AP is WPA2, so that link is already encrypted,
// and captive-portal detection REQUIRES plain HTTP -- iOS and Android probe
// http:// URLs and a TLS listener would simply never trigger the pop-up.
//
// The customer's LAN is different: shared with guests, other IoT devices, and in
// a laundromat possibly with the public. That is where TLS earns its place.
//
// WHY IT IS NOT ALWAYS RUNNING ON BATTERY
// ---------------------------------------
// A listening socket needs an awake radio, and a battery unit is asleep almost
// all of its life -- that is the entire power budget in PARTS.md. So:
//
//   external power  -> server runs continuously
//   battery         -> server runs during a maintenance window only
//
// When enabled, MQTT is the always-available path on battery, which is what
// DATA.md route 2 is for. This server is route 3, the "site you can reach" case.

#pragma once

#include <stdarg.h>  // the chunked page renderer in hIndex is variadic
#include <time.h>    // gmtime_r/strftime for the health-baseline card
#include <stdint.h>

namespace laundry {

// How long the server stays up on battery after boot or a button press. Long
// enough to fetch a 500 KB CSV over TLS on a slow link, short enough that leaving
// a unit in maintenance does not flatten it overnight.
static const uint32_t NETSERVER_WINDOW_MS = 10UL * 60UL * 1000UL;

// Decide whether the server should be listening right now. Pulled out as a pure
// function so the policy is testable without a radio -- getting this wrong in the
// direction of "always on" silently destroys battery life, which is the failure
// mode PARTS.md documents for the floating wake pin and is just as hard to spot.
inline bool netServerShouldRun(bool onExternalPower, bool windowOpen,
                               uint32_t nowMs, uint32_t windowOpenedMs) {
  if (onExternalPower) return true;
  if (!windowOpen) return false;
  return (uint32_t)(nowMs - windowOpenedMs) < NETSERVER_WINDOW_MS;
}

// WHY NOT A LOCKOUT
// ----------------------
// A lockout hands an attacker a denial-of-service: three deliberate guesses
// can block the owner from the LAN page. When lockout is disabled, progressive
// delays still slow guesses, starting at 500 ms after the third failure and
// capping at five seconds. The failure count expires after one quiet minute.
// Lockout is enabled by default because it is an explicit user choice, but its
// state is runtime-only and a restart clears it.
static const uint32_t AUTH_LOCKOUT_THRESHOLD = 3;
static const uint32_t AUTH_THROTTLE_STEP_MS = 500;
static const uint32_t AUTH_THROTTLE_MAX_MS = 5000;
static const uint32_t AUTH_DECAY_MS = 60000;
static const uint8_t SECURITY_TIMEOUT_DEFAULT_MINUTES = 5;
static const uint8_t SECURITY_TIMEOUT_MIN_MINUTES = 1;
static const uint8_t SECURITY_TIMEOUT_MAX_MINUTES = 60;

inline uint32_t securityTimeoutMs(uint32_t minutes) {
  return minutes * 60000UL;
}

inline bool parseSecurityTimeoutMinutes(const char* text, uint8_t& minutes) {
  if (!text || !*text) return false;
  uint32_t value = 0;
  for (const char* p = text; *p; ++p) {
    if (*p < '0' || *p > '9') return false;
    value = value * 10 + (uint32_t)(*p - '0');
    if (value > SECURITY_TIMEOUT_MAX_MINUTES) return false;
  }
  if (value < SECURITY_TIMEOUT_MIN_MINUTES) return false;
  minutes = (uint8_t)value;
  return true;
}

inline uint32_t authThrottleMs(uint32_t consecutiveFailures) {
  if (consecutiveFailures < AUTH_LOCKOUT_THRESHOLD) return 0;
  const uint32_t over = consecutiveFailures - AUTH_LOCKOUT_THRESHOLD + 1;
  if (over >= AUTH_THROTTLE_MAX_MS / AUTH_THROTTLE_STEP_MS)
    return AUTH_THROTTLE_MAX_MS;
  return over * AUTH_THROTTLE_STEP_MS;
}

inline bool authLockoutShouldStart(bool enabled,
                                   uint32_t consecutiveFailures) {
  return enabled && consecutiveFailures >= AUTH_LOCKOUT_THRESHOLD;
}

inline bool authLockoutActive(bool locked, uint32_t startedMs, uint32_t nowMs,
                              uint32_t timeoutMs) {
  return locked && (uint32_t)(nowMs - startedMs) < timeoutMs;
}

// Forget stale failures with unsigned subtraction across millis() rollover.
inline uint32_t authDecayFailures(uint32_t failures, uint32_t nowMs,
                                  uint32_t lastFailMs,
                                  uint32_t timeoutMs = AUTH_DECAY_MS) {
  if (failures == 0) return 0;
  return (uint32_t)(nowMs - lastFailMs) > timeoutMs ? 0 : failures;
}

}  // namespace laundry

#ifdef ARDUINO

#include <Arduino.h>
#include <WiFi.h>
// Arduino's WebServer (portal.h) and ESP-IDF's esp_http_server.h both define
// HTTP_ANY, with different values. IDF's header only mentions it in comments,
// so hide Arduino's definition for the include and restore it afterwards:
// silences the redefinition warning and keeps HTTP_ANY meaning the Arduino
// value for every WebServer route in the rest of the translation unit.
#pragma push_macro("HTTP_ANY")
#undef HTTP_ANY
#include <esp_https_server.h>
#undef HTTP_ANY
#pragma pop_macro("HTTP_ANY")
#include <esp_random.h>
#include <mbedtls/ssl_ciphersuites.h>
#include <atomic>
#include <string.h>

#include "core/config.h"
// detector.h for State and stateName(): the live vibration readout in
// /api/status reports both. netserver.h did not include it before, because
// nothing here had ever needed to know what the machine was doing.
#include "sensing/detector.h"
#include "core/diag.h"
#include "security/digest.h"
#include "web/font_subset.h"
#include "web/logo.h"
#include "update/ota.h"
#include "web/settings_api.h"
#include "web/status.h"
#include "core/settings.h"
#include "security/webcert.h"
#if POWER_MODE == 0
#include "sensing/burst.h"
#include "web/burst_dump.h"
#endif
#if DATALOG_ENABLED
#include "health/datalog.h"
#include "health/feedback.h"
#endif
#if OTA_ENABLED
#include <Update.h>
#endif

namespace laundry {

static const int NETSERVER_TLS13_CIPHERSUITES[] = {
    MBEDTLS_TLS1_3_AES_128_GCM_SHA256,
    MBEDTLS_TLS1_3_AES_256_GCM_SHA384,
    0,
};

inline void configureNetServerTls(httpd_ssl_config_t& conf) {
  conf.tls_version = ESP_TLS_VER_TLS_1_3;
  conf.ciphersuites_list = NETSERVER_TLS13_CIPHERSUITES;
}

class NetServer {
#if POWER_MODE == 0
  enum class BurstDumpState : uint8_t {
    Idle,
    Starting,
    Requested,
    Capturing,
    Ready,
    Failed
  };
#endif

 public:
  void setCert(WebCert* c) { cert_ = c; }
#if DATALOG_ENABLED
  void setDataLog(DataLog* dl) { log_ = dl; }
#endif
  void setPrefs(Preferences* p) {
    prefs_ = p;
    if (!prefs_) return;
    const uint32_t stored = prefs_->getUInt(
        "sec_min", SECURITY_TIMEOUT_DEFAULT_MINUTES);
    authTimeoutMinutes_ =
        stored >= SECURITY_TIMEOUT_MIN_MINUTES &&
                stored <= SECURITY_TIMEOUT_MAX_MINUTES
            ? (uint8_t)stored
            : SECURITY_TIMEOUT_DEFAULT_MINUTES;
  }
  void setBatteryPct(int pct) { batteryPct_ = pct; }
  void setPowerStatus(bool externalPower, bool gaugeOk) {
    externalPower_ = externalPower;
    gaugeOk_ = gaugeOk;
  }
  // Pushed from main.cpp (which owns the health monitor) so the web layer
  // never needs the HealthMonitor type. clearedEpoch is 0 when unknown.
  void setHealthBaseline(uint32_t cycles, uint32_t target, bool warmed,
                         uint32_t clearedEpoch) {
    healthCycles_ = cycles;
    healthTarget_ = target;
    healthWarmed_ = warmed;
    healthClearedEpoch_ = clearedEpoch;
  }

  // Polled and cleared by loop(). Public for the same reason portal.h's
  // equivalent is: the send has to happen outside the request handler.
  volatile bool testRequested_ = false;

#if POWER_MODE == 0
  // The HTTP task requests capture; only loop() services it. The atomic state
  // publishes the completed buffer and metadata to the queued response work.
  void serviceBurstDump(BurstCapture& capture) {
    BurstDumpState expected = BurstDumpState::Requested;
    if (!burstDumpState_.compare_exchange_strong(
            expected, BurstDumpState::Capturing, std::memory_order_acq_rel)) {
      return;
    }

    burstDumpLiveRms_ = rms_;
    burstDumpThreshold_ = thr_;
    burstDumpLiveState_ = state_;
    burstDumpCount_ =
        capture.capture(burstDumpSamples_, BURST_DUMP_SAMPLE_COUNT);

    burstDumpState_.store(
        burstDumpCount_ == BURST_DUMP_SAMPLE_COUNT ? BurstDumpState::Ready
                                                   : BurstDumpState::Failed,
        std::memory_order_release);
    if (httpd_queue_work(handle_, sendBurstCsvWork, this) != ESP_OK) {
      Serial.println("[net] could not queue burst CSV response");
      finishBurstDumpRequest();
    }
  }
#endif

  // LIVE VIBRATION, mirrored from the sample loop exactly as portal.h does.
  // measurement that distinguishes "threshold too high" from "not coupling" from
  // "not waking" lived on the one interface you cannot use in the field.
  void updateLive(float rms, float threshold, laundry::State state,
                  uint32_t quietSec) {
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
  void setAttested(bool ok) { attested_ = ok; }

  bool running() const { return handle_ != nullptr; }

  // Opens the battery-mode maintenance window. On external power the server is
  // already up and this is a no-op.
  void openWindow(uint32_t nowMs) {
    windowOpen_ = true;
    windowOpenedMs_ = nowMs;
  }

  bool start() {
    if (handle_) return true;
    if (!cert_ || !cert_->ready()) {
      // Deliberately refuse rather than fall back to plaintext. A silent
      // downgrade to HTTP would serve the log and accept firmware uploads with no
      // encryption at all, and nothing in the UI would say so.
      Serial.println("[net] no certificate, refusing to start (no HTTP fallback)");
      return false;
    }

    newNonce();
    // The only text the customer reads inside the browser's sign-in dialog,
    // shown as: The site says: "<realm>". Must identify who is asking.
    snprintf(realm_, sizeof(realm_), "drumwise %s", deviceId());

    httpd_ssl_config_t conf = HTTPD_SSL_CONFIG_DEFAULT();
    configureNetServerTls(conf);
    const char* pem = cert_->certPem();
    const char* key = cert_->keyPem();
    conf.servercert = (const uint8_t*)pem;
    conf.servercert_len = strlen(pem) + 1;
    conf.prvtkey_pem = (const uint8_t*)key;
    conf.prvtkey_len = strlen(key) + 1;
    // Feature-enabled builds register up to 16 endpoints. Keep this at the
    // actual route count; esp_http_server otherwise silently drops the last one.
    conf.httpd.max_uri_handlers = 16;
    conf.httpd.stack_size = 10240;  // TLS handshake needs the room
    conf.httpd.lru_purge_enable = true;

    const esp_err_t r = httpd_ssl_start(&handle_, &conf);
    if (r != ESP_OK) {
      Serial.printf("[net] httpd_ssl_start failed: %d\n", (int)r);
      handle_ = nullptr;
      return false;
    }

    reg("/", HTTP_GET, hIndex);
    reg("/logo.svg", HTTP_GET, hLogo);
    reg("/f.woff", HTTP_GET, hFont);
    reg("/favicon.ico", HTTP_GET, hFavicon);
    reg("/api/status", HTTP_GET, hStatus);
    reg("/api/csr", HTTP_GET, hCsr);
    reg("/api/cert", HTTP_POST, hCertificate);
    reg("/api/security", HTTP_POST, hSecurityTimeout);
    // Settings WRITES over the LAN. Same writer as the portal; see settings_api.h.
    reg("/api/save", HTTP_POST, hSave);
    reg("/api/diag.txt", HTTP_GET, hDiag);
    reg("/api/test", HTTP_POST, hTest);
#if HEALTH_PERSIST
    reg("/api/health/reset", HTTP_POST, hHealthReset);
#endif
#if DATALOG_ENABLED
    reg("/api/log.csv", HTTP_GET, hLogCsv);
    reg("/api/feedback", HTTP_POST, hFeedback);
#endif
#if OTA_ENABLED
    reg("/api/update", HTTP_POST, hUpdate);
#endif
#if POWER_MODE == 0
    reg("/api/burst.csv", HTTP_GET, hBurstCsv);
#endif

    Serial.printf("[net] https://%s/  (fingerprint %s)\n",
                  WiFi.localIP().toString().c_str(), cert_->fingerprint());
    return true;
  }

  void stop() {
    if (!handle_) return;
    httpd_ssl_stop(handle_);
    handle_ = nullptr;
    Serial.println("[net] maintenance window closed, server stopped");
  }

  // Call from loop(). Starts and stops according to the policy above.
  void tick(bool onExternalPower, uint32_t nowMs) {
    const bool want =
        netServerShouldRun(onExternalPower, windowOpen_, nowMs, windowOpenedMs_);
    if (want && !handle_) {
      start();
    } else if (!want && handle_) {
      windowOpen_ = false;
      stop();
    }
  }

 private:
  // The return value is checked, and that is not defensive boilerplate.
  //
  // httpd_register_uri_handler fails with ESP_ERR_HTTPD_HANDLERS_FULL once
  // conf.httpd.max_uri_handlers is reached, and the failure is otherwise
  // completely silent: the server starts, every earlier endpoint works, and the
  // last one registered simply 404s. Adding /f.woff took this to 7 of 8, so the
  // next endpoint added without raising the cap is the one that vanishes -- and
  // it would look like a browser or routing problem, not a config limit.
  void reg(const char* uri, httpd_method_t m, esp_err_t (*fn)(httpd_req_t*)) {
    httpd_uri_t u = {};
    u.uri = uri;
    u.method = m;
    u.handler = fn;
    u.user_ctx = this;
    const esp_err_t r = httpd_register_uri_handler(handle_, &u);
    if (r != ESP_OK) {
      Serial.printf("[net] FAILED to register %s (%s) -- raise "
                    "conf.httpd.max_uri_handlers\n", uri, esp_err_to_name(r));
    }
  }

  void newNonce() {
    static const char* hex = "0123456789abcdef";
    for (int i = 0; i < 32; ++i) nonce_[i] = hex[esp_random() & 0x0F];
    nonce_[32] = '\0';
    nonceMs_ = millis();
  }

  // ---- authentication ----------------------------------------------------

  // Returns true if the request carried valid credentials. Otherwise it has
  // already sent its authentication response and the caller must return.
  static bool authOk(httpd_req_t* req) {
    NetServer* self = (NetServer*)req->user_ctx;
    char hdr[512];
    const uint32_t now = millis();
    const uint32_t challengeTimeoutMs =
        securityTimeoutMs(self->authTimeoutMinutes_);
    const uint32_t lockoutTimeoutMs =
        securityTimeoutMs(settings.lockoutMinutes);
    if ((uint32_t)(now - self->nonceMs_) >= challengeTimeoutMs)
      self->newNonce();
    const esp_err_t got =
        httpd_req_get_hdr_value_str(req, "Authorization", hdr, sizeof(hdr));
    if (authLockoutActive(settings.lockoutEnabled && self->authLocked_,
                          self->authLockoutStartedMs_, now,
                          lockoutTimeoutMs)) {
      const uint32_t remainingMs =
          lockoutTimeoutMs - (uint32_t)(now - self->authLockoutStartedMs_);
      char retryAfter[12];
      snprintf(retryAfter, sizeof(retryAfter), "%lu",
               (unsigned long)((remainingMs + 999UL) / 1000UL));
      httpd_resp_set_status(req, "429 Too Many Requests");
      httpd_resp_set_hdr(req, "Retry-After", retryAfter);
      httpd_resp_set_type(req, "text/plain");
      httpd_resp_sendstr(req, "sign-in locked after three failed attempts");
      return false;
    }
    if (self->authLocked_ &&
        !authLockoutActive(settings.lockoutEnabled,
                           self->authLockoutStartedMs_, now,
                           lockoutTimeoutMs)) {
      self->authLocked_ = false;
      self->authFails_ = 0;
    }
    self->authFails_ =
        authDecayFailures(self->authFails_, now, self->lastAuthFailMs_,
                          AUTH_DECAY_MS);

    if (got == ESP_OK) {
      const char* method = (req->method == HTTP_POST) ? "POST" : "GET";
      if (digestVerify(hdr, method, NETSERVER_USER, self->realm_, apPassword(),
                       self->nonce_)) {
        self->authFails_ = 0;
        return true;
      }
      char suppliedNonce[48];
      if (authParam(hdr, "nonce", suppliedNonce, sizeof(suppliedNonce)) &&
          strcmp(suppliedNonce, self->nonce_) != 0) {
        self->challenge(req, true);
        return false;
      }
      ++self->authFails_;
      self->lastAuthFailMs_ = now;
      const uint32_t wait = authThrottleMs(self->authFails_);
      Serial.printf("[net] auth FAILED (%lu consecutive)\n",
                    (unsigned long)self->authFails_);
      if (wait) delay(wait);
      if (authLockoutShouldStart(settings.lockoutEnabled, self->authFails_)) {
        self->authLocked_ = true;
        self->authLockoutStartedMs_ = millis();
        Serial.printf("[net] sign-in locked for %u minutes\n",
                      settings.lockoutMinutes);
        char retryAfter[12];
        snprintf(retryAfter, sizeof(retryAfter), "%lu",
                 (unsigned long)settings.lockoutMinutes * 60UL);
        httpd_resp_set_status(req, "429 Too Many Requests");
        httpd_resp_set_hdr(req, "Retry-After", retryAfter);
        httpd_resp_set_type(req, "text/plain");
        httpd_resp_sendstr(req, "sign-in locked after three failed attempts");
        return false;
      }
    }
    self->challenge(req);
    return false;
  }

#if POWER_MODE == 0
  static esp_err_t hBurstCsv(httpd_req_t* req) {
    if (!authOk(req)) return ESP_OK;
    NetServer* self = (NetServer*)req->user_ctx;
    if (!self->reserveBurstDump()) {
      httpd_resp_set_status(req, "503 Service Unavailable");
      return httpd_resp_sendstr(req, "burst capture already pending");
    }

    httpd_req_t* asyncReq = nullptr;
    if (httpd_req_async_handler_begin(req, &asyncReq) != ESP_OK) {
      self->burstDumpState_.store(BurstDumpState::Idle,
                                  std::memory_order_release);
      return httpd_resp_send_500(req);
    }
    self->burstDumpRequest_ = asyncReq;
    self->burstDumpState_.store(BurstDumpState::Requested,
                                std::memory_order_release);
    return ESP_OK;
  }

  static void sendBurstCsvWork(void* context) {
    NetServer* self = (NetServer*)context;
    httpd_req_t* req = self->burstDumpRequest_;
    if (req) self->sendBurstCsvResponse(req);
    self->finishBurstDumpRequest();
  }

  bool reserveBurstDump() {
    BurstDumpState expected = BurstDumpState::Idle;
    return burstDumpState_.compare_exchange_strong(
        expected, BurstDumpState::Starting, std::memory_order_acq_rel);
  }

  void sendBurstCsvResponse(httpd_req_t* req) {
    if (burstDumpState_.load(std::memory_order_acquire) ==
        BurstDumpState::Failed) {
      httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR,
                          "incomplete burst capture");
      return;
    }

    const BurstDumpCsvMetadata metadata = {
        deviceId(), FIRMWARE_VERSION, stateName(burstDumpLiveState_),
        burstDumpLiveRms_, burstDumpThreshold_, burstDumpCount_};
    char header[192];
    const int headerLength =
        formatBurstDumpCsvHeader(header, sizeof(header), metadata);
    if (headerLength < 0) {
      httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR,
                          "could not format burst header");
      return;
    }

    char filename[64];
    snprintf(filename, sizeof(filename),
             "attachment; filename=\"burst-%s.csv\"", deviceId());
    httpd_resp_set_type(req, "text/csv");
    httpd_resp_set_hdr(req, "Content-Disposition", filename);
    if (httpd_resp_send_chunk(req, header, headerLength) != ESP_OK) return;

    char chunk[512];
    size_t used = 0;
    char line[64];
    for (uint16_t i = 0; i < burstDumpCount_; ++i) {
      const int lineLength =
          formatBurstDumpCsvSample(line, sizeof(line), i, burstDumpSamples_[i]);
      if (lineLength < 0) {
        Serial.println("[net] could not format burst CSV sample");
        return;
      }
      if (used + (size_t)lineLength > sizeof(chunk)) {
        if (httpd_resp_send_chunk(req, chunk, used) != ESP_OK) return;
        used = 0;
      }
      memcpy(chunk + used, line, (size_t)lineLength);
      used += (size_t)lineLength;
    }
    if (used && httpd_resp_send_chunk(req, chunk, used) != ESP_OK) return;
    httpd_resp_send_chunk(req, nullptr, 0);
  }

  void finishBurstDumpRequest() {
    httpd_req_t* req = burstDumpRequest_;
    if (req && httpd_req_async_handler_complete(req) != ESP_OK) {
      Serial.println("[net] could not complete async burst request");
    }
    burstDumpRequest_ = nullptr;
    burstDumpState_.store(BurstDumpState::Idle, std::memory_order_release);
  }
#endif

  // The sign-in dialog itself is browser chrome and cannot be styled -- that is
  // deliberate on the browsers' part, so a page cannot forge a credential
  // prompt. Two things around it ARE ours, and both were unbranded:
  //
  //   1. The REALM string. It is the only text the customer reads inside the
  //      dialog, rendered as: The site says: "<realm>". It said "laundry-a4b3c2",
  //      which tells them nothing about who is asking for their password.
  //
  //   2. The 401 BODY. Browsers render it if the customer dismisses the dialog,
  //      so it is the "you did not sign in" screen. It was the bare string
  //      "Authentication required", which reads like a server error rather than
  //      a recoverable step.
  void challenge(httpd_req_t* req, bool stale = false) {
    char wa[192];
    snprintf(wa, sizeof(wa),
             "Digest realm=\"%s\", qop=\"auth\", nonce=\"%s\", opaque=\"%s\"%s",
             realm_, nonce_, deviceId(), stale ? ", stale=true" : "");
    httpd_resp_set_status(req, "401 Unauthorized");
    httpd_resp_set_hdr(req, "WWW-Authenticate", wa);
    httpd_resp_set_type(req, "text/html");

    char* body = (char*)malloc(3072);
    if (!body) {
      httpd_resp_sendstr(req, "Authentication required");
      return;
    }
    char sub[64];
    snprintf(sub, sizeof(sub), "Device %s &middot; sign in", deviceId());
    snprintf(body, 3072,
      "<!doctype html><meta name=viewport content=\"width=device-width,"
      "initial-scale=1\"><title>Sign in &middot; drumwise</title><style>"
      BRAND_CSS
      "fieldset{border:1px solid var(--l);border-radius:12px;background:var(--c);"
      "margin:0 0 14px;padding:12px 15px 15px}"
      "legend{font-size:12px;color:var(--m);padding:0 6px}"
      "p{margin:0 0 9px}.h{font-size:13px;color:var(--m);margin:6px 0 0}"
      "a.btn{display:block;width:100%%;text-align:center;text-decoration:none;"
      "font-size:15px;padding:12px;border-radius:8px;background:#284561;"
      "color:#fff;font-weight:500;margin:10px 0 0}"
      "code{font-size:13px;background:var(--bg);padding:2px 5px;"
      "border-radius:4px}</style>"
      "<div class=w>" BRAND_HEADER
      "<fieldset><legend>Sign in required</legend>"
      "<p>Your browser asked for a username and password. Enter them to reach "
      "this sensor.</p>"
      "<p>Username is <code>admin</code>. The password is printed on the "
      "device label &mdash; the same one you used to join its setup network.</p>"
      "<a class=btn href=\"/\">Try again</a>"
      "<p class=h>Nothing was sent. Your password is never transmitted, even "
      "when you do sign in.</p></fieldset>" BRAND_FOOTER "</div>", sub);
    httpd_resp_sendstr(req, body);
    free(body);
  }

  // ---- handlers ----------------------------------------------------------

  // THE UPLOAD FORM IS THE POINT OF THIS PAGE.
  //
  // /api/update is POST-only and takes the firmware as a RAW body. Without a
  // form here, no browser could reach it -- which would have left the whole
  // server failing at the one job it was added to do, since the justification
  // was that an iPhone's captive-portal browser cannot upload files.
  //
  // The upload is driven by XHR rather than a plain <form>. A form would send
  // multipart/form-data, and the handler would take the MIME boundary and
  // headers to be the start of the firmware image. The signature check would
  // catch it, so this is a usability bug rather than a security one -- but it
  // would present as "every update I try is corrupt".
  static esp_err_t hIndex(httpd_req_t* req) {
    if (!authOk(req)) return ESP_OK;
    NetServer* self = (NetServer*)req->user_ctx;
    char powerSource[48];
    laundry::formatPowerSource(powerSource, sizeof(powerSource),
                               self->batteryPct_, self->externalPower_,
                               self->gaugeOk_);
    char liveRms[20], liveThreshold[20];
    if (self->rms_ < 0.0f) snprintf(liveRms, sizeof(liveRms), "n/a");
    else snprintf(liveRms, sizeof(liveRms), "%.3f", self->rms_);
    snprintf(liveThreshold, sizeof(liveThreshold), "%.3f", self->thr_);

    // Device name FIRST in the title, brand second. Tabs truncate from the right,
    // and the customer's problem is telling two drumwise tabs apart -- so "Dryer
    // - drumwise" is useful where "drumwise Laundry Sensor - Dryer" truncates to
    // exactly the part they already knew.
    const char* nm =
        settings.nodeName[0] ? settings.nodeName : "drumwise sensor";

    // HTML-ESCAPE THE NAME. It is customer-supplied text and it is now rendered
    // in four places on this page: the <title>, the header subtitle, a text node
    // and an input's value attribute.
    //
    // applySettings() strips " \ and control characters, because those would
    // break the JSON status payload it also lands in -- but NOT < > &, which are
    // harmless in JSON and are not harmless here. A machine named `Tom & Jo's`
    // was already rendering wrong before the input existed; `<b` would have
    // broken the layout outright. Escaping here rather than in applySettings
    // keeps the stored value the one the customer typed.
    //
    // Six bytes out per byte in, worst case.
    char nmEsc[160], ntEsc[160], mhEsc[160], muEsc[160];
    htmlEsc(nm, nmEsc, sizeof(nmEsc));
    // The ntfy topic, broker address and username are customer-supplied too, and
    // they are now rendered into value="" attributes on this page. The name was
    // escaped from the day it went in; these three were added later and went
    // straight in raw, which is how the second instance of a bug outlives the
    // fix for the first.
    htmlEsc(settings.ntfyTopic, ntEsc, sizeof(ntEsc));
    htmlEsc(settings.mqttHost, mhEsc, sizeof(mhEsc));
    htmlEsc(settings.mqttUser, muEsc, sizeof(muEsc));

    // The brand is the h1 on every surface; the machine name lives here and in
    // the <title>, which is where a customer with two tabs open distinguishes
    // them. Device name in one h1 and the brand in another made the three pages
    // look like three separate products.
    char sub[208];
    snprintf(sub, sizeof(sub), "%s &middot; device %s &middot; firmware %s",
             nmEsc, deviceId(), FIRMWARE_VERSION);

    // The effective quiet window, so the select opens on what the unit is
    // actually using rather than on a hard-coded default -- which is how the
    // portal came to show 360 to every machine.
    const unsigned quietNow =
        settings.quietSeconds > 0
            ? (unsigned)settings.quietSeconds
            : (unsigned)laundry::defaultQuietSeconds(settings.machineType);

    // Streamed in bounded chunks rather than rendered into one page buffer.
    //
    // Chunking removes the ceiling as well as the spike: there is no total size
    // to exceed, so a truncation check is no longer needed. /api/log.csv has streamed for the same reason since it was
    // written -- 500 KB of CSV was never going to fit in RAM either.
    char buf[4096];
    auto put = [&](const char* fmt, ...) -> bool {
      va_list ap;
      va_start(ap, fmt);
      const int n = vsnprintf(buf, sizeof(buf), fmt, ap);
      va_end(ap);
      // A chunk that does not fit is a bug in the split above, not a runtime
      // condition to absorb quietly. Say so; the page will be visibly short.
      if (n >= (int)sizeof(buf)) {
        Serial.printf("[net] page chunk truncated: %d >= %u\n", n,
                      (unsigned)sizeof(buf));
      }
      return httpd_resp_send_chunk(req, buf, HTTPD_RESP_USE_STRLEN) == ESP_OK;
    };

    httpd_resp_set_type(req, "text/html");

    put(
      "<!doctype html><meta name=viewport content=\"width=device-width,initial-scale=1\">"
      "<title>%s &middot; drumwise</title><style>"
      // Shared with the setup page and the 401, from logo.h. Duplicating it here
      // is how two surfaces drift apart without anyone noticing.
      BRAND_CSS
      "fieldset{border:1px solid var(--l);border-radius:12px;background:var(--c);"
      "margin:0 0 14px;padding:12px 15px 15px}"
      "legend{font-size:12px;color:var(--m);padding:0 6px}"
      ".g{display:grid;grid-template-columns:1fr 1fr;gap:9px}"
      ".k{background:var(--bg);border-radius:8px;padding:8px 10px}"
      ".k b{display:block;font-size:11px;color:var(--m);font-weight:400}"
      ".k span{font-size:17px;font-variant-numeric:tabular-nums}"
      "a.btn,button{display:block;width:100%%;text-align:center;text-decoration:none;"
      "font:inherit;font-size:14px;padding:11px;border-radius:8px;border:1px solid var(--l);"
      "background:var(--c);color:var(--fg);cursor:pointer;margin:9px 0 0}"
      // No hover or focus states existed. This page is reached from a desktop
      // browser, where a control that never responds reads as broken.
      "a.btn:hover,button:hover{background:var(--bg);border-color:var(--m)}"
      "a.btn:focus-visible,button:focus-visible{outline:3px solid #284561;"
      "outline-offset:2px}"
      "@media(prefers-color-scheme:dark){a.btn:focus-visible,"
      "button:focus-visible{outline-color:#00d2d3}}"
      // Same reasoning as the portal's primary button: navy would be the
      // identical colour to the header band above it. cyan-700 border because
      // cyan fill against the page is only 1.7:1 and needs a visible edge.
      "#g{background:#00d2d3;border:1px solid #0b7a87;color:#16283a;font-weight:600}"
      "#g:hover{background:#00b3b4}"
      "@media(prefers-color-scheme:dark){#g{border-color:#00d2d3}}"
      "input[type=file]{width:100%%;font-size:13px;margin:4px 0 0}"
      // Settings controls. The page had none until 27 Sep 2026 -- see the
      // fieldset below for why that was wrong.
      "label{display:block;font-size:12px;color:var(--m);margin:10px 0 3px}"
      "input[type=text],input[type=number],select{width:100%%;font:inherit;font-size:14px;"
      "padding:9px 10px;border:1px solid var(--l);border-radius:8px;"
      "background:var(--bg);color:var(--fg);box-sizing:border-box}"
      "input[type=text]:focus-visible,input[type=number]:focus-visible,"
      "select:focus-visible{outline:3px solid "
      "#284561;outline-offset:1px}"
      "@media(prefers-color-scheme:dark){input[type=text]:focus-visible,"
      "input[type=number]:focus-visible,"
      "select:focus-visible{outline-color:#00d2d3}}"
      // Checkbox rows read as content, not as field labels, so they override the
      // muted small-caps styling the plain label rule applies.
      "label.ck{display:flex;align-items:center;gap:9px;font-size:14px;"
      "color:var(--fg);margin:7px 0 0;cursor:pointer}"
      "label.ck input{width:auto;margin:0;flex:0 0 auto}",
      nmEsc);
    put(
      ".bar{height:8px;background:var(--bg);border:1px solid var(--l);border-radius:4px;"
      "overflow:hidden;margin:9px 0 0}.bar i{display:block;height:100%%;background:var(--a);width:0}"
      ".h{font-size:12px;color:var(--m);margin:6px 0 0}"
      "code{font-size:10px;word-break:break-all;background:var(--bg);padding:7px;"
      "border-radius:6px;display:block;border:1px solid var(--l)}"
      ".k img{width:17px;height:17px;vertical-align:-3px;margin-right:5px}"
      ".tabs{display:flex;gap:5px;flex-wrap:wrap;margin:0 0 16px}"
      ".tabs button{flex:1 1 auto;width:auto;margin:0;padding:9px 8px;"
      "font:inherit;font-size:13px;color:var(--m)}"
      ".tabs button:hover{border-color:var(--m)}"
      ".tabs button[aria-selected=true]{background:var(--a);color:#16283a;"
      "border-color:#0b7a87;font-weight:600}"
      ".tabs button:focus-visible{outline:3px solid #284561;outline-offset:2px}"
      ".live{display:grid;grid-template-columns:1fr 1fr;gap:9px;margin:0 0 4px}"
      ".stat{background:var(--bg);border:1px solid var(--l);border-radius:8px;"
      "padding:10px 12px}.stat b{display:block;font-size:11px;color:var(--m);"
      "font-weight:400}.stat span{font-size:20px;font-variant-numeric:tabular-nums}"
      ".pill{display:inline-block;font-size:13px;padding:3px 11px;border-radius:20px;"
      "background:var(--bg);border:1px solid var(--l);color:var(--m)}"
      ".pill.run{background:#e1f5ee;color:#1f8a5c;border-color:#9fe1cb}"
      "@media(prefers-color-scheme:dark){.pill.run{background:#123f34;"
      "color:#6fd9b4;border-color:#2f7f66}}"
      "pre#raw{font-size:11px;white-space:pre-wrap;word-break:break-all;"
      "background:var(--bg);border:1px solid var(--l);border-radius:6px;"
      "padding:9px;margin:9px 0 0}.ft{color:var(--m);font-size:11px;"
      "text-align:center;margin:20px 0 0}</style>");
    put(
      "<div class=w>" BRAND_HEADER
      "<div class=tabs role=tablist aria-label=\"Device sections\">"
      "<button type=button role=tab aria-selected=true data-tab=status>Status</button>"
      "<button type=button role=tab aria-selected=false data-tab=notif>Notifications</button>"
      "<button type=button role=tab aria-selected=false data-tab=settings>Settings</button>"
      "<button type=button role=tab aria-selected=false data-tab=history>History</button>"
      "<button type=button role=tab aria-selected=false data-tab=security>Security</button>"
      "<button type=button role=tab aria-selected=false data-tab=upgrade>Upgrade</button>"
      "</div><section id=status>"
      "<fieldset><legend>Live</legend><div class=live>"
      "<div class=stat><b>Vibration now</b><span id=rms>%s</span></div>"
      "<div class=stat><b>Trigger level</b><span id=thr>%s</span></div>"
      "<div class=stat><b>Temperature (&deg;<span id=ambientunit>C</span>)</b>"
      "<span id=ambtemp>Unavailable</span></div>"
      "<div class=stat><b>Humidity (%%RH)</b><span id=ambhum>Unavailable</span></div></div>"
      "<label for=tempunit>Temperature unit</label>"
      "<select id=tempunit><option value=C>Celsius</option>"
      "<option value=F>Fahrenheit</option></select>"
      "<p class=h>Ambient values are from the SHT40; unavailable means no valid reading has been captured.</p>"
      "<div class=bar><i id=barfill></i></div>"
      "<p class=h>Status: <span class=pill id=state>%s</span> "
      "<span id=quiet></span></p></fieldset>"
      "<fieldset><legend>Device</legend><div class=g>"
      "<div class=k><b>Machine</b><span><img src=\"/logo.svg\" alt=\"\">%s</span></div>"
      "<div class=k><b>Mode</b><span>%s</span></div>"
      "<div class=k style=\"grid-column:1/-1\"><b>Power source</b><span id=pwr>%s</span></div>"
      "<div class=k><b>Signal</b><span id=sig>%d dBm</span></div>"
      "<div class=k><b>Cycles logged</b><span id=rec>%lu</span></div></div>"
      "<a class=btn id=rawbtn href=\"#\">Raw status (JSON)</a>"
      "<pre id=raw hidden></pre></fieldset>",
      sub, liveRms, liveThreshold, laundry::stateName(self->state_),
      isDryer() ? "Dryer" : "Washer", laundry::powerModeName(),
      powerSource, (int)WiFi.RSSI(),
#if DATALOG_ENABLED
      self->log_ ? (unsigned long)self->log_->writtenCount() : 0UL);
#else
      0UL);
#endif

#if DATALOG_ENABLED
    put(
      "<fieldset><legend>Cycle feedback</legend>"
      "<p class=h>Label the latest logged cycle (<span id=fseq>none</span>).</p>"
      "<button type=button data-feedback=false_alarm>False alarm</button>"
      "<button type=button data-feedback=confirmed>Looks right</button>"
      "<button type=button data-feedback=fault_found>Fault found</button>"
      "<button type=button data-feedback=missed>Missed load</button>"
      "<p class=h id=fbmsg>Feedback improves the detector; it does not change settings.</p>"
      "</fieldset>");
#endif

    char cleared[40];
    if (self->healthClearedEpoch_ > 0) {
      time_t t = (time_t)self->healthClearedEpoch_;
      struct tm tmv;
      gmtime_r(&t, &tmv);
      strftime(cleared, sizeof(cleared), "%Y-%m-%d %H:%M UTC", &tmv);
    } else {
      snprintf(cleared, sizeof(cleared), "not since boot");
    }
    put(
      "<fieldset><legend>Health baseline</legend><div class=g>"
      "<div class=k><b>State</b><span>%s</span></div>"
      "<div class=k><b>Warm-up</b><span>%u / %u cycles</span></div>"
      "<div class=k><b>Last cleared</b><span>%s</span></div></div>"
      "<p class=h>%s</p>"
      "<button id=hr>Reset health baselines</button>"
      "<p class=h id=hrm>Wipes learned baselines and restarts warm-up; the unit reboots.</p>"
      "</fieldset></section>",
      self->healthWarmed_ ? "Established" : "Learning",
      (unsigned)self->healthCycles_, (unsigned)self->healthTarget_,
      cleared,
      self->healthWarmed_
        ? "Reference locked; new loads are checked against it."
        : "Still learning this machine -- faults are not flagged until "
          "warm-up completes.");

    put(
      "<section id=security hidden><fieldset><legend>HTTPS certificate</legend>"
      "<fieldset><legend>Access protection</legend>"
      "<label for=sectimeout>Digest challenge renewal interval (minutes)</label>"
      "<input type=number id=sectimeout min=1 max=60 step=1 value=%u>"
      "<button type=button id=secSave>Save challenge interval</button>"
      "<p class=h>Browsers may prompt again when a challenge expires.</p>"
      "<p class=h id=secmsg></p>"
      "<fieldset><legend>Failed-login lockout</legend>"
      "<label class=ck><input type=checkbox id=lockoutEnabled%s> "
      "Lock access after three failed sign-ins</label>"
      "<label for=lockoutMinutes>Lockout duration (minutes)</label>"
      "<input type=number id=lockoutMinutes min=1 max=60 step=1 value=%u>"
      "<button type=button id=lockoutSave>Save lockout settings</button>"
      "<p class=h>When disabled, progressive delays still apply and grow to "
      "five seconds. Lockout state clears when the device restarts.</p>"
      "<p class=h id=lockoutMsg></p></fieldset></fieldset>"
      "<p class=h>This device uses its own self-signed certificate for HTTPS. "
      "On your first visit, compare the full SHA-256 fingerprint below with "
      "the certificate shown by your browser before continuing.</p>"
      "<code>%s</code>"
      "<p class=h>It should stay the same between visits. If it changes "
      "unexpectedly, do not accept the new certificate.</p>"
      "<p class=h>A factory reset creates a new certificate. Custom certificate "
      "installation is optional; automatic renewal is not supported.</p>"
      "<fieldset><legend>Company certificate (optional)</legend>"
      "<p class=h>Enter the DNS name used in your browser, download the CSR, "
      "and have your CA sign it. The private key is generated and kept on this "
      "device. The name must appear in the signed certificate's DNS SAN.</p>"
      "<label for=fqdn>Device DNS name (FQDN)</label>"
      "<input type=text id=fqdn maxlength=253 placeholder=\"sensor.example.com\" "
      "autocomplete=off>"
      "<button id=cr>Create and download CSR</button>"
      "<p class=h id=crm>Public CAs require a publicly verifiable domain; a "
      "private CA can issue names for an internal network.</p>"
      "</fieldset>"
      "<fieldset><legend>Install CA-signed certificate</legend>"
      "<p class=h>Upload a PEM file containing the leaf certificate first, "
      "followed by any intermediate certificates. The current certificate stays "
      "active unless the upload matches the pending CSR and saves successfully.</p>"
      "<input type=file id=certfile accept=\".pem,.crt,.cer\">"
      "<button id=ci>Install certificate</button>"
      "<p class=h id=cim>The device restarts after a successful install.</p>"
      "</fieldset>"
      "</fieldset></section>",
      (unsigned)self->authTimeoutMinutes_,
      settings.lockoutEnabled ? " checked" : "",
      (unsigned)settings.lockoutMinutes,
      self->cert_ ? self->cert_->fingerprint() : "?");

    put(
      //
      // /api/save was added on 26 Sep and this page was not, which meant the
      // only way to rename a unit or switch it between washer and dryer was to
      // hand-type a URL with a digest password in it. That is a developer
      // affordance, not a product one -- and it is worse than it sounds, because
      // the alternative was the AP portal: a first-run WIZARD whose save button
      // says "Save and connect" and refuses to submit without a Wi-Fi network
      // chosen. Renaming a sensor there means re-entering the Wi-Fi password.
      //
      // Separate panels keep machine settings independent from delivery options.
      "<section id=settings hidden><fieldset><legend>Machine</legend>"
      "<label for=n>Name</label>"
      "<input type=text id=n maxlength=20 value=\"%s\" autocomplete=off>"
      "<p class=h>Used in your alerts: \"%s is done\".</p>"
      "<label for=t>Type</label>"
      "<select id=t><option value=2%s>Dryer</option>"
      "<option value=1%s>Washer</option></select>"
      "<label for=q>Wait this long after the machine stops</label>"
      "<select id=q>"
      "<option value=180>3 minutes</option><option value=300>5 minutes</option>"
      "<option value=360>6 minutes</option><option value=480>8 minutes</option>"
      "</select>"
      "<p class=h>Too short and a mid-cycle pause reads as a finished load. "
      "Washers pause more, so they want longer.</p>"
      // THE HOME/COMMERCIAL SWITCH BELONGS ON THIS PAGE ABOVE ALL OTHERS.
      //
      // It was portal-only, and the portal needs the BOOT button -- which a
      // commercial unit, bonded and mounted on a machine that is not yours, does
      // not offer. A mains unit on a LAN is the commercial deployment, so this
      // page is the one surface a site operator can actually reach.
      //
      // It is not cosmetic: the profile drives the sleep intervals and the
      // sample burst through effective*() in settings.h, and it ALSO flips the
      // alert defaults via applyDutyProfileDefaults() -- sixty "load is done"
      // pushes a day is noise, so commercial silences per-load alerts and keeps
      // health ones. Silent side effects in a settings form are how people
      // conclude the product is broken, so the hint says so out loud.
      "<label for=d>Usage</label>"
      "<select id=d><option value=0%s>Home &mdash; a few loads a week</option>"
      "<option value=1%s>Commercial &mdash; many loads a day</option></select>"
      "<p class=h>Commercial polls less often while a machine runs, which is "
      "what makes a battery last on a busy site. It also switches per-load "
      "alerts off and keeps the \"needs attention\" ones.</p>"
      "</fieldset><button id=sv2>Save settings</button>"
      "<p class=h id=sm2>Takes effect on the next cycle. Nothing restarts.</p>"
      "</section><section id=notif hidden>"
      "<fieldset><legend>Tell me when</legend>"
      // Alert toggles. Previously set once during first-run setup and then
      // frozen for the life of the unit -- the nag reminder in particular is
      // the sort of thing someone wants off in week two, not in week one when
      // they have never seen it fire.
      "<label class=ck><input type=checkbox id=a1%s> a load finishes</label>"
      "<label class=ck><input type=checkbox id=a2%s> laundry is left sitting "
      "in the machine</label>"
      "<label class=ck><input type=checkbox id=a3%s> the machine may need "
      "attention</label>"
      "<p class=h>All three off silences the unit; it keeps detecting and "
      "logging cycles either way.</p></fieldset>"
      // DELIVERY, EDITABLE HERE, reversing an earlier decision of mine.
      //
      // ntfy and MQTT were left portal-only on the grounds that they belong to
      // first-run setup. That was wrong for the same reason the alert toggles
      // were: the portal needs a button sealed inside a bonded case, so
      // "configure it in the portal" means "never change it again".
      //
      // Delivery is not setup. It is the entire output of the product, and on
      // 27 Sep 2026 DW-01 sat on a dryer with a topic nobody could read and no
      // way to correct it short of pulling the unit off the machine.
      //
      // The topic is shown in full. It is an address, not a password -- a field
      // you cannot read is a field you cannot act on -- and this page is already
      // behind digest auth over TLS.
      "<fieldset><legend>Phone notifications</legend>"
      "<label for=nt>ntfy topic</label>"
      "<input type=text id=nt maxlength=40 value=\"%s\" autocomplete=off>"
      // Blank means "leave alone" here, as it does for every other field --
      // see settings_api.h. Saying "blank disables" would be a lie that costs
      // someone a silent unit.
      "<p class=h>Subscribe the ntfy app to this exact topic. Leaving it blank "
      "keeps the current one; clearing it needs the setup portal.</p>"
      "<button id=tst>Send a test notification</button>"
      "<p class=h id=tm>Proves the whole path: this unit, your network, and the "
      "app on your phone. A topic nothing is listening to looks identical to a "
      "working one from here.</p></fieldset>"
      "<fieldset><legend>Home Assistant / MQTT</legend>"
      "<label class=ck><input type=checkbox id=me%s> Enable MQTT</label>"
      "<p class=h>Off by default. Turn it on and enter a broker address to publish "
      "Home Assistant entities. Turning it off keeps the saved broker details.</p>"
      "<label for=mh>Broker address</label>"
      "<input type=text id=mh maxlength=47 value=\"%s\" autocomplete=off>"
      "<label for=mp>Port</label>"
      "<input type=text id=mp maxlength=5 value=\"%u\" autocomplete=off>"
      "<label for=mu>Username</label>"
      "<input type=text id=mu maxlength=31 value=\"%s\" autocomplete=off>"
      "<label for=mw>Password</label>"
      "<input type=text id=mw maxlength=47 autocomplete=off>"
      // Not echoed. It is a credential for someone else's broker and nobody
      // needs to read it back -- unlike the ntfy topic, which is useless unless
      // you can copy it into a phone.
      "<p class=h>Password is not shown. Leave blank to keep the stored one.</p>"
      "</fieldset>"
      "<button id=sv1>Save</button>"
      "<p class=h id=sm1>Notification changes take effect on the next cycle; "
      "MQTT applies immediately. Nothing restarts.</p></section>",
      nmEsc, nmEsc, isDryer() ? " selected" : "", isDryer() ? "" : " selected",
      settings.dutyProfile == 1 ? "" : " selected",
      settings.dutyProfile == 1 ? " selected" : "",
      settings.alertCycleDone ? " checked" : "",
      settings.alertReminders ? " checked" : "",
      settings.alertHealth ? " checked" : "",
      ntEsc, settings.mqttEnabled ? " checked" : "", mhEsc,
      (unsigned)settings.mqttPort, muEsc);
    put(
      "<section id=history hidden><fieldset><legend>Cycle history</legend>"
      "<a class=btn href=\"/api/log.csv\" download>Download CSV</a>"
      "<a class=btn href=\"/api/diag.txt\">Boot log</a>"
      "<p class=h>Every load this sensor has seen. Email it over if you want it looked at.</p>"
      "</fieldset></section>"
      "<section id=upgrade hidden>"
      "<fieldset><legend>Firmware update</legend>"
      "<input type=file id=f accept=\".bin\">"
      "<button id=g>Install update</button><div class=bar><i id=b></i></div>"
      "<p class=h id=o>Settings are kept. An update that fails its signature check is "
      "discarded and the sensor carries on unchanged.</p></fieldset></section>"
      );
    put(
      "</div><script>"
      "function E(i){return document.getElementById(i)}"
      "var statusData=null,tempUnit='C';"
      "try{tempUnit=localStorage.getItem('laundryTempUnit')==='F'?'F':'C'}catch(e){}"
      "function formatTemp(c){var n=Number(c);"
      "if(tempUnit==='F')n=n*9/5+32;return n.toFixed(2)}"
      "document.querySelectorAll('[data-tab]').forEach(function(t){"
      "t.onclick=function(){var id=this.getAttribute('data-tab');"
      "document.querySelectorAll('[role=tab]').forEach(function(x){"
      "x.setAttribute('aria-selected',x===t?'true':'false')});"
      "['status','notif','settings','history','security','upgrade'].forEach(function(x){"
      "E(x).hidden=x!==id})}});"
      "function poll(){fetch('/api/status',{cache:'no-store'}).then(function(r){"
      "if(!r.ok)throw new Error('status request failed');return r.json()})"
      ".then(function(d){statusData=d;"
      "E('rms').textContent=d.rms===null?'n/a':Number(d.rms).toFixed(3);"
      "E('thr').textContent=Number(d.threshold).toFixed(3);"
      "var ambientValid=d.ambient_valid&&d.ambient_temp_c!==null&&d.humidity_pct!==null;"
      "E('ambtemp').textContent=ambientValid?formatTemp(d.ambient_temp_c):'Unavailable';"
      "E('ambhum').textContent=ambientValid?Number(d.humidity_pct).toFixed(2):'Unavailable';"
      "var p=d.rms!==null&&d.threshold>0?"
      "Math.min(100,Number(d.rms)/(Number(d.threshold)*3)*100):0;"
      "E('barfill').style.width=p.toFixed(0)+'%%';"
      "var st=E('state');st.textContent=d.state||'unknown';"
      "st.className='pill'+(d.state=='running'?' run':'');"
      "E('quiet').textContent=d.state=='running'&&d.quiet_for>0?"
      "'· still for '+d.quiet_for+'s':'';"
      "E('pwr').textContent=d.power_source||'Unknown';"
      "E('sig').textContent=d.rssi+' dBm';E('rec').textContent=d.records;"
      "if(E('fseq')){E('fseq').textContent=d.latest_seq===null?'none':d.latest_seq;"
      "document.querySelectorAll('[data-feedback]').forEach(function(b){"
      "b.disabled=d.latest_seq===null})}"
      "}).catch(function(){E('state').textContent='Unavailable';"
      "E('ambtemp').textContent='Unavailable';E('ambhum').textContent='Unavailable';"
      "E('quiet').textContent='Could not refresh live status'})}"
      "poll();setInterval(poll,3000);"
      "E('tempunit').value=tempUnit;E('ambientunit').textContent=tempUnit;"
      "E('tempunit').onchange=function(){tempUnit=this.value;"
      "E('ambientunit').textContent=tempUnit;"
      "try{localStorage.setItem('laundryTempUnit',tempUnit)}catch(e){}"
      "if(statusData&&statusData.ambient_valid)"
      "E('ambtemp').textContent=formatTemp(statusData.ambient_temp_c);};"
      "E('rawbtn').onclick=function(e){e.preventDefault();var r=E('raw');"
      "r.hidden=!r.hidden;if(!r.hidden)r.textContent=statusData?"
      "JSON.stringify(statusData,null,2):'Loading status…'};");
#if DATALOG_ENABLED
    put(
      "document.querySelectorAll('[data-feedback]').forEach(function(b){"
      "b.onclick=function(){if(!statusData||statusData.latest_seq===null)return;"
      "var seq=statusData.latest_seq,tag=b.getAttribute('data-feedback'),"
      "msg=E('fbmsg');document.querySelectorAll('[data-feedback]').forEach(function(x){x.disabled=true});"
      "msg.textContent='Saving feedback…';"
      "fetch('/api/feedback?seq='+encodeURIComponent(seq)+'&tag='+encodeURIComponent(tag),"
      "{method:'POST'}).then(function(r){if(!r.ok)throw Error('save failed');return r.json()})"
      ".then(function(){msg.textContent='Feedback saved for cycle '+seq+'.'})"
      ".catch(function(){msg.textContent='Could not save feedback; refresh and retry.'})"
      ".finally(function(){document.querySelectorAll('[data-feedback]').forEach(function(x){"
      "x.disabled=!statusData||statusData.latest_seq===null})})}});");
#endif
    put(
      "E('cr').onclick=function(){var h=E('fqdn').value.trim(),m=E('crm'),s=this;"
      "if(!h){m.textContent='Enter the DNS name used to open this device.';return}"
      "s.disabled=true;m.textContent='Generating CSR…';"
      "fetch('/api/csr?fqdn='+encodeURIComponent(h)).then(function(r){"
      "if(!r.ok)return r.text().then(function(t){throw Error(t||'CSR failed')});"
      "return r.blob()}).then(function(b){var a=document.createElement('a'),"
      "u=URL.createObjectURL(b);a.href=u;a.download='drumwise.csr';a.click();"
      "setTimeout(function(){URL.revokeObjectURL(u)},1000);"
      "m.textContent='CSR downloaded. The private key remains on the device.';"
      "s.disabled=false}).catch(function(e){m.textContent='CSR failed: '+e.message;"
      "s.disabled=false})};"
      "E('ci').onclick=function(){var f=E('certfile').files[0],m=E('cim'),s=this;"
      "if(!f){m.textContent='Choose the CA-signed PEM chain first.';return}"
      "s.disabled=true;m.textContent='Validating and installing…';"
      "fetch('/api/cert',{method:'POST',body:f}).then(function(r){"
      "return r.text().then(function(t){if(!r.ok)throw Error(t||'install failed');"
      "return t})}).then(function(t){m.textContent=t})"
      ".catch(function(e){m.textContent='Connection closed during install. If the "
      "device restarted, reload in 10 seconds; otherwise: '+e.message})};"
      "E('secSave').onclick=function(){var n=E('sectimeout'),m=E('secmsg'),s=this,"
      "v=Number(n.value);if(v<1||v>60||v%%1){m.textContent='Enter a whole number from 1 to 60.';return}"
      "s.disabled=true;m.textContent='Saving…';"
      "fetch('/api/security?minutes='+encodeURIComponent(n.value),{method:'POST'})"
      ".then(function(r){return r.json().then(function(d){if(!r.ok||!d.ok)"
      "throw Error(d.err||'save failed');return d})})"
      ".then(function(d){m.textContent='Digest challenge interval saved: '+d.minutes+' minutes.'})"
      ".catch(function(e){m.textContent='Could not save timeout: '+e.message})"
      ".finally(function(){s.disabled=false})};"
      "E('lockoutSave').onclick=function(){var n=E('lockoutMinutes'),"
      "m=E('lockoutMsg'),s=this,v=Number(n.value),enabled=E('lockoutEnabled').checked?'1':'0';"
      "if(v<1||v>60||v%%1){m.textContent='Enter a whole number from 1 to 60.';return}"
      "s.disabled=true;m.textContent='Saving…';"
      "fetch('/api/security?lockoutEnabled='+enabled+'&lockoutMinutes='+"
      "encodeURIComponent(n.value),{method:'POST'})"
      ".then(function(r){return r.json().then(function(d){if(!r.ok||!d.ok)"
      "throw Error(d.err||'save failed');return d})})"
      ".then(function(d){m.textContent=d.lockoutEnabled?"
      "'Lockout enabled for '+d.lockoutMinutes+' minutes.':"
      "'Lockout disabled; progressive delays remain active.'})"
      ".catch(function(e){m.textContent='Could not save lockout settings: '+e.message})"
      ".finally(function(){s.disabled=false})};");
    put(
      // The stored quiet window may not be one of the four offered -- the API
      // accepts anything from 60 to 1200 -- and select.value on a missing option
      // silently selects NOTHING, which would then save that blank as a change.
      // So an out-of-list value gets its own option rather than disappearing.
      "var qv=%u,q=E('q');q.value=qv;"
      "if(q.selectedIndex<0)q.add(new Option((qv/60).toFixed(0)+"
      "' minutes (custom)',qv,true,true));"
      // MOVING THE QUIET WINDOW WITH THE TYPE IS THE POINT, NOT A CONVENIENCE.
      // A dryer left on the washer's 360 s is exactly the defect DW-01 shipped
      // with: it delays the one alert the device exists to send by three minutes
      // and both numbers look plausible on their own. Switching type here without
      // touching quiet would let anyone re-create it in two clicks.
      "E('t').onchange=function(){q.value=this.value=='1'?360:180};"
      // Same principle as Type moving the quiet window: switching Usage moves
      // the alert toggles to that profile's defaults, IN VIEW, before anything
      // is saved. applyDutyProfileDefaults() on the device does this too, but
      // this form always submits alerts= explicitly, which would otherwise
      // override the device's own adjustment and quietly contradict the hint
      // above. Showing the change is also how the operator learns that
      // Commercial means "no per-load pushes" before they commit to it.
      "E('d').onchange=function(){var h=this.value=='0';"
      "E('a1').checked=h;E('a2').checked=h;E('a3').checked=true};"
      // The test fires from loop(), not from the request handler: pushing a
      // notification means an outbound HTTPS call, and doing that inside an
      // esp_http_server handler blocks the server's own socket task. Same
      // pattern the portal uses.
      "E('tst').onclick=function(){var m=E('tm'),s=this;s.disabled=true;"
      "m.textContent='Sending\\u2026';"
      "fetch('/api/test',{method:'POST'}).then(function(r){return r.json()})"
      ".then(function(d){s.disabled=false;m.textContent=d.ok?"
      "'Sent. If nothing arrives, the phone is not subscribed to this topic.':"
      "'Failed: '+(d.err||'unknown')})"
      ".catch(function(){s.disabled=false;m.textContent='Could not reach the sensor.'})};"
      // Two-step confirm rather than a native confirm() dialog: a dialog blocks
      // the page, and this action reboots the unit, so make the second click
      // deliberate without a modal.
      "E('hr').onclick=function(){var s=this,m=E('hrm');"
      "if(s.dataset.armed!='1'){s.dataset.armed='1';"
      "s.textContent='Click again to confirm - this reboots the unit';"
      "setTimeout(function(){s.dataset.armed='';"
      "s.textContent='Reset health baselines'},4000);return}"
      "s.dataset.armed='';s.disabled=true;s.textContent='Reset health baselines';"
      "m.textContent='Clearing baselines, rebooting...';"
      "fetch('/api/health/reset',{method:'POST'}).then(function(r){return r.json()})"
      ".then(function(d){m.textContent=(d&&d.ok)?"
      "'Cleared. Rebooting - reload the page in ~10s.':'Reset failed.'})"
      ".catch(function(){m.textContent='Rebooting - reload the page in ~10s.'})};"
      "function alerts(){var a=[];if(E('a1').checked)a.push('done');"
      "if(E('a2').checked)a.push('remind');if(E('a3').checked)a.push('health');"
      "return a.length?a.join(','):'none'}"
      "function save(id,mid,query){E(id).onclick=function(){var m=E(mid),u=query(m);"
      "if(!u)return;var s=this;s.disabled=true;m.textContent='Saving\\u2026';"
      "fetch(u,{method:'POST'}).then(function(r){return r.json()}).then("
      "function(d){s.disabled=false;if(d.ok){m.textContent='Saved.';location.reload()}"
      "else m.textContent='Not saved: '+(d.err||'unknown')})"
      ".catch(function(){s.disabled=false;m.textContent='Could not reach the sensor.'})}}"
      "save('sv2','sm2',function(m){var n=E('n').value.trim();"
      "if(!n){m.textContent='Give it a name.';return}"
      "return '/api/save?name='+encodeURIComponent(n)+'&mtype='+E('t').value+"
      "'&quiet='+q.value+'&duty='+E('d').value+'&alerts='+alerts()});"
      "save('sv1','sm1',function(m){if(E('me').checked&&!E('mh').value.trim()){"
      "m.textContent='Enter a broker address or turn MQTT off.';return}"
      "return '/api/save?alerts='+alerts()+'&ntfy='+"
      "encodeURIComponent(E('nt').value.trim())+'&mqtt='+(E('me').checked?'1':'0')+"
      "'&mhost='+encodeURIComponent(E('mh').value.trim())+'&mport='+E('mp').value+"
      "'&muser='+encodeURIComponent(E('mu').value.trim())+"
      "(E('mw').value?'&mpass='+encodeURIComponent(E('mw').value):'')});"
      "var g=document.getElementById('g'),f=document.getElementById('f'),"
      "b=document.getElementById('b'),o=document.getElementById('o');"
      "g.onclick=function(){var x=f.files[0];if(!x){o.textContent='Choose a .bin file first.';return}"
      "g.disabled=true;o.textContent='Uploading '+Math.round(x.size/1024)+' KB\\u2026';"
      "var r=new XMLHttpRequest();r.open('POST','/api/update');"
      "r.upload.onprogress=function(e){if(e.lengthComputable)"
      "b.style.width=(e.loaded/e.total*100).toFixed(0)+'%%'};"
      "r.onload=function(){o.textContent=r.status==200?"
      "'Installed. The sensor is restarting.':'Rejected: '+r.responseText;"
      "if(r.status!=200)g.disabled=false};"
      "r.onerror=function(){o.textContent='Upload failed.';g.disabled=false};"
      "r.send(x)};</script>" BRAND_FOOTER,
      quietNow);

    return httpd_resp_send_chunk(req, nullptr, 0);
  }

  // Served from its own endpoint rather than inlined into hIndex. hIndex streams,
  // so a separately-cached asset is not re-sent on
  // every page render. Cached for a year: it only
  // changes when the firmware does, and a re-render of the page should not refetch
  // it over a TLS connection on a weak signal.
  //
  // NOT behind authOk(). It is a static decorative asset containing nothing about
  // the device, and requiring credentials for it means the browser cannot render
  // the page it is already authenticated for without a second challenge round.
  static esp_err_t hLogo(httpd_req_t* req) {
    httpd_resp_set_type(req, "image/svg+xml");
    httpd_resp_set_hdr(req, "Cache-Control", "public, max-age=31536000, immutable");
    return httpd_resp_sendstr(req, isDryer() ? LOGO_DRYER_SVG : LOGO_WASHER_SVG);
  }

  // The wordmark's typeface: Archivo, subset to the eight letters of "drumwise".
  //
  // MUST NOT be behind authOk(). The 401 sign-in page sets the wordmark in this
  // face, and that page is by definition served to a client with no credentials.
  // Gate the font and the one screen a customer sees before signing in is the one
  // screen that renders in the wrong typeface.
  //
  // Nothing here is sensitive -- it is eight letter shapes -- and /logo.svg is
  // already served on the same terms, so this adds no disclosure. It does confirm
  // the device is a drumwise sensor, but so does every page and the SSID.
  //
  // font/woff2 is the correct type for WOFF2; plain WOFF is font/woff.
  static esp_err_t hFont(httpd_req_t* req) {
    httpd_resp_set_type(req, "font/woff");
    httpd_resp_set_hdr(req, "Cache-Control", "public, max-age=31536000, immutable");
    return httpd_resp_send(req, (const char*)FONT_SUBSET_WOFF,
                           FONT_SUBSET_WOFF_LEN);
  }

  // Browsers request /favicon.ico unprompted whether or not the page asks for one,
  // so without this every page load logs a 404 and the tab shows a blank sheet.
  // Serving the machine-typed icon means two tabs -- washer and dryer -- are
  // distinguishable at a glance in the tab strip, which is the whole reason there
  // are two marks rather than one.
  static esp_err_t hFavicon(httpd_req_t* req) {
    httpd_resp_set_type(req, "image/svg+xml");
    httpd_resp_set_hdr(req, "Cache-Control", "public, max-age=31536000, immutable");
    return httpd_resp_sendstr(req,
        isDryer() ? LOGO_FAVICON_DRYER : LOGO_FAVICON_WASHER);
  }

  // Escape a customer-supplied string for an HTML attribute or text node.
  //
  // applySettings() strips " \ and control characters because those break the
  // JSON status payload, but not < > &, which are harmless in JSON and are not
  // harmless here. Anything rendered into this page goes through here.
  static void htmlEsc(const char* in, char* out, size_t cap) {
    size_t w = 0;
    for (const char* p = in; *p && w + 7 < cap; ++p) {
      switch (*p) {
        case '&':  memcpy(out + w, "&amp;",  5); w += 5; break;
        case '<':  memcpy(out + w, "&lt;",   4); w += 4; break;
        case '>':  memcpy(out + w, "&gt;",   4); w += 4; break;
        case '"':  memcpy(out + w, "&quot;", 6); w += 6; break;
        case '\'': memcpy(out + w, "&#39;",  5); w += 5; break;
        default:   out[w++] = *p;
      }
    }
    out[w] = 0;
  }

  // portal_page.h uses 2 = dryer, 1 = washer.
  static bool isDryer() { return settings.machineType == 2; }

  static esp_err_t hCsr(httpd_req_t* req) {
    if (!authOk(req)) return ESP_OK;
    NetServer* self = (NetServer*)req->user_ctx;
    if (!self->cert_) return httpd_resp_send_500(req);

    char query[320] = {0};
    char hostname[254] = {0};
    const size_t queryLength = httpd_req_get_url_query_len(req);
    if (queryLength == 0 || queryLength >= sizeof(query) ||
        httpd_req_get_url_query_str(req, query, sizeof(query)) != ESP_OK ||
        httpd_query_key_value(query, "fqdn", hostname, sizeof(hostname)) != ESP_OK) {
      return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST,
                                 "provide a DNS FQDN");
    }

    char* csr = (char*)malloc(WebCert::MAX_CSR_BYTES);
    if (!csr) return httpd_resp_send_500(req);
    const WebCert::CsrResult result =
        self->cert_->createCsr(hostname, csr, WebCert::MAX_CSR_BYTES);
    if (result != WebCert::CsrResult::Ok) {
      free(csr);
      if (result == WebCert::CsrResult::InvalidFqdn)
        return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST,
                                   "invalid DNS FQDN");
      if (result == WebCert::CsrResult::StorageError)
        return httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR,
                                   "could not store the private key");
      return httpd_resp_send_500(req);
    }

    httpd_resp_set_type(req, "application/pkcs10");
    httpd_resp_set_hdr(req, "Content-Disposition",
                       "attachment; filename=\"drumwise.csr\"");
    const esp_err_t sent =
        httpd_resp_send(req, csr, HTTPD_RESP_USE_STRLEN);
    free(csr);
    return sent;
  }

  static esp_err_t hCertificate(httpd_req_t* req) {
    if (!authOk(req)) return ESP_OK;
    NetServer* self = (NetServer*)req->user_ctx;
    if (!self->cert_) return httpd_resp_send_500(req);
    if (req->content_len <= 0 ||
        (size_t)req->content_len > WebCert::MAX_CERTIFICATE_CHAIN_BYTES) {
      return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST,
                                 "certificate chain is empty or too large");
    }

    char* pem = (char*)malloc((size_t)req->content_len + 1);
    if (!pem) return httpd_resp_send_500(req);
    int remaining = req->content_len;
    size_t received = 0;
    while (remaining > 0) {
      const int capacity = remaining < 1024 ? remaining : 1024;
      const int count = httpd_req_recv(req, pem + received, capacity);
      if (count <= 0) {
        free(pem);
        return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST,
                                   "certificate upload was incomplete");
      }
      received += (size_t)count;
      remaining -= count;
    }
    pem[received] = '\0';

    const WebCert::InstallResult result =
        self->cert_->installCertificate(pem, received);
    free(pem);
    if (result == WebCert::InstallResult::NoPendingCsr) {
      httpd_resp_set_status(req, "409 Conflict");
      return httpd_resp_sendstr(req, "create a CSR on this device first");
    }
    if (result == WebCert::InstallResult::InvalidCertificate)
      return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST,
                                 "invalid PEM chain or DNS SAN mismatch");
    if (result == WebCert::InstallResult::KeyMismatch)
      return httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST,
                                 "certificate does not match the device key");
    if (result == WebCert::InstallResult::StorageError)
      return httpd_resp_send_500(req);

    httpd_resp_set_type(req, "text/plain");
    httpd_resp_sendstr(req, "Certificate installed; the sensor is restarting.");
    delay(400);
    ESP.restart();
    return ESP_OK;
  }

  // The boot banner, oldest first. text/plain deliberately -- this gets pasted
  // into a message to whoever can read it, and any markup would be in the way.
  // Sets a flag; loop() does the sending. An ntfy push is an outbound HTTPS
  // request, and making one from inside an esp_http_server handler ties up the
  // socket task that is currently serving this page.
  static esp_err_t hTest(httpd_req_t* req) {
    if (!authOk(req)) return ESP_OK;
    NetServer* self = (NetServer*)req->user_ctx;
    if (!(settings.ntfyEnabled && settings.ntfyTopic[0]) &&
        !(settings.mqttEnabled && settings.mqttHost[0])) {
      httpd_resp_set_type(req, "application/json");
      return httpd_resp_sendstr(
          req, "{\"ok\":false,\"err\":\"no delivery channel configured\"}");
    }
    self->testRequested_ = true;
    httpd_resp_set_type(req, "application/json");
    return httpd_resp_sendstr(req, "{\"ok\":true}");
  }

#if HEALTH_PERSIST
  // Wipe ONLY the persisted health baselines, then reboot. On restart
  // healthLoad() finds no blob and starts a clean warm-up -- a true reset,
  // unlike the MQTT health_ack path, which re-opens the reference in place and
  // keeps the learned cycle count. The reboot is deliberate: it stops the
  // in-memory monitor from re-persisting the old baselines on the next
  // healthSave(). Protected by reg()'s digest auth, so no broker-style rate
  // limit is needed.
  static esp_err_t hHealthReset(httpd_req_t* req) {
    if (!authOk(req)) return ESP_OK;
    NetServer* self = (NetServer*)req->user_ctx;
    if (!self->prefs_) return httpd_resp_send_500(req);
    // Record WHEN the baseline was cleared so the portal can show it. Only a
    // synced clock is meaningful (> 2020); otherwise leave the old value.
    time_t clrNow = 0;
    time(&clrNow);
    if (clrNow > 1577836800)
      self->prefs_->putUInt("hlth_clr", (uint32_t)clrNow);
    const bool removed = self->prefs_->remove("health");
    Serial.printf("[health] baselines cleared via LAN (%s), rebooting\n",
                  removed ? "removed" : "no blob");
    httpd_resp_set_type(req, "application/json");
    httpd_resp_sendstr(req,
        "{\"ok\":true,\"msg\":\"baselines cleared, rebooting\"}");
    delay(200);     // let the response flush before the reset
    ESP.restart();
    return ESP_OK;  // not reached
  }
#endif

  static esp_err_t hDiag(httpd_req_t* req) {
    if (!authOk(req)) return ESP_OK;
    char* buf = (char*)malloc(laundry::DIAG_SIZE + 1);
    if (!buf) return httpd_resp_send_500(req);
    laundry::diagRead(buf, laundry::DIAG_SIZE + 1);
    httpd_resp_set_type(req, "text/plain");
    const esp_err_t r = httpd_resp_sendstr(req, buf);
    free(buf);
    return r;
  }

  static esp_err_t hStatus(httpd_req_t* req) {
    if (!authOk(req)) return ESP_OK;
    NetServer* self = (NetServer*)req->user_ctx;
    // Built by laundry::buildStatusJson so this and the AP portal cannot drift.
    // See status.h for why each field is in there.
    char body[1024];
    char latestSeq[16] = "null";
#if DATALOG_ENABLED
    uint32_t seq = 0;
    if (self->log_ && self->log_->latestSequence(seq))
      snprintf(latestSeq, sizeof(latestSeq), "%u", (unsigned)seq);
#endif
    laundry::buildStatusJson(
        body, sizeof(body), self->batteryPct_, self->externalPower_,
        self->gaugeOk_,
#if DATALOG_ENABLED
        self->log_ ? (unsigned long)self->log_->writtenCount() : 0UL,
#else
        0UL,
#endif
        self->cert_ ? self->cert_->fingerprint() : "",
        self->rms_, laundry::stateName(self->state_),
        (unsigned)self->quiet_, self->ambientValid_,
        self->ambientTempCentiC_, self->humidityCentiPct_, latestSeq);
    httpd_resp_set_type(req, "application/json");
    return httpd_resp_sendstr(req, body);
  }


  // Reads one key out of the request's query string. WebServer::arg() has no
  // equivalent here, so this is the piece that lets the shared writer in
  // settings_api.h work against esp_http_server too.
  //
  // Returns an Arduino String because that is what applySettings() expects of
  // its lookup -- .length(), .c_str(), .toInt(), .toFloat(), .indexOf().
  static String queryArg(httpd_req_t* req, const char* key, const char* qs) {
    char val[128];
    if (!qs) return String();
    if (httpd_query_key_value(qs, key, val, sizeof(val)) != ESP_OK) return String();
    // Percent-decoding, because a WiFi password or ntfy topic may legitimately
    // contain characters the browser escaped on the way in.
    String out;
    for (const char* p = val; *p; ++p) {
      if (*p == '%' && p[1] && p[2]) {
        auto hex = [](char c) -> int {
          if (c >= '0' && c <= '9') return c - '0';
          if (c >= 'a' && c <= 'f') return c - 'a' + 10;
          if (c >= 'A' && c <= 'F') return c - 'A' + 10;
          return -1;
        };
        const int hi = hex(p[1]), lo = hex(p[2]);
        if (hi >= 0 && lo >= 0) { out += (char)(hi * 16 + lo); p += 2; continue; }
      }
      out += (*p == '+') ? ' ' : *p;
    }
    return out;
  }

  static esp_err_t hSecurityTimeout(httpd_req_t* req) {
    if (!authOk(req)) return ESP_OK;
    NetServer* self = (NetServer*)req->user_ctx;
    if (!self->prefs_) {
      httpd_resp_set_status(req, "500 Internal Server Error");
      return httpd_resp_sendstr(req, "{\"ok\":false,\"err\":\"no store\"}");
    }

    char query[64];
    const size_t queryLen = httpd_req_get_url_query_len(req);
    if (req->content_len != 0 || queryLen == 0 ||
        queryLen >= sizeof(query) ||
        httpd_req_get_url_query_str(req, query, sizeof(query)) != ESP_OK) {
      httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST,
                          "expected minutes query parameter");
      return ESP_OK;
    }

    const String challengeValue = queryArg(req, "minutes", query);
    const String lockoutEnabledValue = queryArg(req, "lockoutEnabled", query);
    const String lockoutMinutesValue = queryArg(req, "lockoutMinutes", query);
    if (challengeValue.length() > 0 && lockoutEnabledValue.length() == 0 &&
        lockoutMinutesValue.length() == 0) {
      uint8_t minutes = 0;
      if (!parseSecurityTimeoutMinutes(challengeValue.c_str(), minutes)) {
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST,
                            "minutes must be between 1 and 60");
        return ESP_OK;
      }
      if (self->prefs_->putUInt("sec_min", minutes) != sizeof(uint32_t)) {
        httpd_resp_set_status(req, "500 Internal Server Error");
        return httpd_resp_sendstr(req,
                                  "{\"ok\":false,\"err\":\"save failed\"}");
      }

      self->authTimeoutMinutes_ = minutes;
      self->nonceMs_ = millis();
      char body[48];
      snprintf(body, sizeof(body), "{\"ok\":true,\"minutes\":%u}",
               (unsigned)minutes);
      httpd_resp_set_type(req, "application/json");
      return httpd_resp_sendstr(req, body);
    }

    if (challengeValue.length() == 0 && lockoutEnabledValue.length() > 0 &&
        lockoutMinutesValue.length() > 0) {
      uint8_t lockoutMinutes = 0;
      if ((lockoutEnabledValue != "0" && lockoutEnabledValue != "1") ||
          !parseLockoutMinutes(lockoutMinutesValue.c_str(), lockoutMinutes)) {
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST,
                            "invalid lockout setting");
        return ESP_OK;
      }
      const Settings previous = settings;
      settings.lockoutEnabled = lockoutEnabledValue == "1";
      settings.lockoutMinutes = lockoutMinutes;
      if (!settingsSave(*self->prefs_)) {
        settings = previous;
        httpd_resp_set_status(req, "500 Internal Server Error");
        return httpd_resp_sendstr(req,
                                  "{\"ok\":false,\"err\":\"save failed\"}");
      }
      char body[72];
      snprintf(body, sizeof(body),
               "{\"ok\":true,\"lockoutEnabled\":%s,\"lockoutMinutes\":%u}",
               settings.lockoutEnabled ? "true" : "false",
               (unsigned)settings.lockoutMinutes);
      httpd_resp_set_type(req, "application/json");
      return httpd_resp_sendstr(req, body);
    }

    httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST,
                        "expected challenge or lockout settings");
    return ESP_OK;
  }

  static esp_err_t hSave(httpd_req_t* req) {
    if (!authOk(req)) return ESP_OK;
    NetServer* self = (NetServer*)req->user_ctx;
    if (!self->prefs_) {
      httpd_resp_set_status(req, "500 Internal Server Error");
      return httpd_resp_sendstr(req, "{\"ok\":false,\"err\":\"no store\"}");
    }

    const size_t qlen = httpd_req_get_url_query_len(req) + 1;
    char* qs = (char*)malloc(qlen);
    if (!qs) return httpd_resp_sendstr(req, "{\"ok\":false,\"err\":\"oom\"}");
    if (httpd_req_get_url_query_str(req, qs, qlen) != ESP_OK) qs[0] = 0;

    const auto r = laundry::applySettings(
        [&](const char* k) { return queryArg(req, k, qs); }, *self->prefs_);
    free(qs);

    httpd_resp_set_type(req, "application/json");
    if (r == laundry::SaveResult::NoSsid) {
      return httpd_resp_sendstr(req,
          "{\"ok\":false,\"err\":\"no network chosen\"}");
    }
    if (r == laundry::SaveResult::NoMqttHost) {
      return httpd_resp_sendstr(
          req, "{\"ok\":false,\"err\":\"enter a broker address to enable MQTT\"}");
    }
    if (r == laundry::SaveResult::InvalidMqttState) {
      return httpd_resp_sendstr(req,
          "{\"ok\":false,\"err\":\"invalid MQTT setting\"}");
    }
    if (r == laundry::SaveResult::InvalidSecuritySettings) {
      httpd_resp_set_status(req, "400 Bad Request");
      return httpd_resp_sendstr(
          req, "{\"ok\":false,\"err\":\"invalid lockout setting\"}");
    }
    if (r == laundry::SaveResult::StorageError) {
      httpd_resp_set_status(req, "500 Internal Server Error");
      return httpd_resp_sendstr(
          req, "{\"ok\":false,\"err\":\"could not save settings\"}");
    }
    return httpd_resp_sendstr(req, "{\"ok\":true}");
  }

#if DATALOG_ENABLED
  static esp_err_t hFeedback(httpd_req_t* req) {
    if (!authOk(req)) return ESP_OK;
    NetServer* self = (NetServer*)req->user_ctx;
    if (!self->log_ || !self->log_->ready()) {
      httpd_resp_set_status(req, "503 Service Unavailable");
      httpd_resp_sendstr(req, "logging unavailable");
      return ESP_OK;
    }

    char query[128];
    if (req->content_len != 0 ||
        httpd_req_get_url_query_str(req, query, sizeof(query)) != ESP_OK) {
      httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "expected seq and tag query");
      return ESP_OK;
    }
    const String seq = queryArg(req, "seq", query);
    const String tag = queryArg(req, "tag", query);
    char payload[64];
    const int n = snprintf(payload, sizeof(payload), "%s:%s",
                           seq.c_str(), tag.c_str());
    uint32_t target = 0;
    uint16_t flags = 0;
    if (n < 0 || (size_t)n >= sizeof(payload) ||
        !parseFeedbackPayload(payload, (size_t)n, target, flags)) {
      httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "invalid feedback");
      return ESP_OK;
    }
    if (!self->log_->markBySeq(target, flags)) {
      httpd_resp_set_status(req, "409 Conflict");
      httpd_resp_sendstr(req, "cycle not available");
      return ESP_OK;
    }
    return httpd_resp_sendstr(req, "{\"ok\":true}");
  }

  static esp_err_t hLogCsv(httpd_req_t* req) {
    if (!authOk(req)) return ESP_OK;
    NetServer* self = (NetServer*)req->user_ctx;
    if (!self->log_ || !self->log_->ready()) {
      httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "no log");
      return ESP_OK;
    }
    char fn[64];
    snprintf(fn, sizeof(fn), "attachment; filename=\"laundry-%s.csv\"",
             deviceId());
    httpd_resp_set_type(req, "text/csv");
    httpd_resp_set_hdr(req, "Content-Disposition", fn);

    // Chunked. 5120 records is roughly 500 KB, far more than RAM, so this must
    // stream -- the same reason portal.h streams it.
    httpd_resp_sendstr_chunk(req, DataLog::csvHeader());
    const uint32_t avail = self->log_->availableCount();
    const uint32_t oldest = self->log_->oldestIndex();
    char line[256];
    for (uint32_t i = 0; i < avail; ++i) {
      CycleRecord rec;
      if (!self->log_->read(oldest + i, rec)) continue;
      if (rec.magic != DATALOG_MAGIC) continue;
      const int n = DataLog::csvLine(rec, line, sizeof(line));
      if (n > 0) httpd_resp_send_chunk(req, line, n);
      if ((i & 0x1F) == 0) delay(1);  // let the TLS stack breathe
    }
    httpd_resp_send_chunk(req, nullptr, 0);
    return ESP_OK;
  }
#endif

#if OTA_ENABLED
  static esp_err_t hUpdate(httpd_req_t* req) {
    if (!authOk(req)) return ESP_OK;
    NetServer* self = (NetServer*)req->user_ctx;

    // The same two gates as every other update path. They live in one place
    // conceptually but have to be re-checked here, because a new entry point is
    // exactly how the portal upload originally slipped past the battery guard.
    if (!self->attested_) {
      httpd_resp_send_err(req, HTTPD_403_FORBIDDEN, "unattested hardware");
      return ESP_OK;
    }
    if (self->batteryPct_ >= 0 && self->batteryPct_ < OTA_MIN_BATTERY_PCT) {
      httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "battery too low");
      return ESP_OK;
    }

    int remaining = req->content_len;
    if (remaining <= 0) {
      httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "empty body");
      return ESP_OK;
    }
    if (!::Update.begin(remaining)) {
      httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "no space");
      return ESP_OK;
    }

    char buf[1024];
    while (remaining > 0) {
      const int n = httpd_req_recv(
          req, buf, remaining < (int)sizeof(buf) ? remaining : (int)sizeof(buf));
      if (n <= 0) {
        ::Update.abort();
        httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "receive failed");
        return ESP_OK;
      }
      if (::Update.write((uint8_t*)buf, n) != (size_t)n) {
        ::Update.abort();
        httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "write failed");
        return ESP_OK;
      }
      remaining -= n;
    }

    // end(true) verifies the signature. An image that fails here is discarded and
    // the running firmware is untouched -- which is why a plaintext upload would
    // still not let an attacker install their own code, and why TLS here buys
    // confidentiality rather than integrity.
    if (!::Update.end(true)) {
      httpd_resp_send_err(req, HTTPD_400_BAD_REQUEST, "signature check failed");
      return ESP_OK;
    }
    httpd_resp_sendstr(req, "ok, rebooting\n");
    delay(400);
    ESP.restart();
    return ESP_OK;
  }
#endif

  httpd_handle_t handle_ = nullptr;
  WebCert* cert_ = nullptr;
#if POWER_MODE == 0
  std::atomic<BurstDumpState> burstDumpState_{BurstDumpState::Idle};
  httpd_req_t* burstDumpRequest_ = nullptr;
  float burstDumpSamples_[BURST_DUMP_SAMPLE_COUNT] = {};
  uint16_t burstDumpCount_ = 0;
  float burstDumpLiveRms_ = 0.0f;
  float burstDumpThreshold_ = 0.0f;
  laundry::State burstDumpLiveState_ = laundry::State::Idle;
#endif
#if DATALOG_ENABLED
  DataLog* log_ = nullptr;
#endif
  Preferences* prefs_ = nullptr;
  int batteryPct_ = -1;
  bool externalPower_ = false;
  bool gaugeOk_ = false;
  uint32_t healthCycles_ = 0;
  uint32_t healthTarget_ = 0;
  bool     healthWarmed_ = false;
  uint32_t healthClearedEpoch_ = 0;  // unix epoch of last baseline clear, 0=unknown
  // -1 means "no window has completed yet", which status.h renders as null. A
  // 0.0 default would claim the machine is perfectly still before anything has
  // been measured.
  float rms_ = -1.0f, thr_ = 0.0f;
  laundry::State state_ = laundry::State::Idle;
  uint32_t quiet_ = 0;
  int16_t ambientTempCentiC_ = 0;
  uint16_t humidityCentiPct_ = 0;
  bool ambientValid_ = false;
  bool attested_ = true;
  bool windowOpen_ = false;
  uint32_t windowOpenedMs_ = 0;
  uint32_t nonceMs_ = 0;
  uint32_t authFails_ = 0;
  uint32_t lastAuthFailMs_ = 0;
  uint32_t authLockoutStartedMs_ = 0;
  uint8_t authTimeoutMinutes_ = SECURITY_TIMEOUT_DEFAULT_MINUTES;
  bool authLocked_ = false;
  char nonce_[33] = {0};
  char realm_[40] = {0};
};

}  // namespace laundry

#endif  // ARDUINO
