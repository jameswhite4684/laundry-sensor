// main.cpp - Universal laundry cycle sensor.
//
// ESP32 + LIS3DH accelerometer, magnet-mounted to any washer or dryer.
// Publishes to MQTT with Home Assistant discovery and pushes a phone
// notification when a cycle finishes. All detection runs on-device; nothing
// depends on a vendor cloud.
//
// Edit config.h, then flash. See README.md.

#include <Arduino.h>
#include <Wire.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <PubSubClient.h>
#include <Adafruit_LIS3DH.h>
#include <Adafruit_Sensor.h>

#include <driver/gpio.h>
#include <esp_log.h>
#include "core/config.h"
#include "sensing/detector.h"
#include "sensing/i2cbus.h"
#include "sensing/sht40.h"
#include "core/diag.h"
#include "sensing/thermal.h"
#include "core/hourly_history.h"
#include "core/settings.h"
#include "web/portal.h"
#if NETSERVER_ENABLED
#include "web/netserver.h"
#include "security/webcert.h"
#endif
#if OTA_ENABLED
#include "update/ota.h"
#endif
#include "security/provision.h"
#if HEALTH_ENABLED || (NETSERVER_ENABLED && POWER_MODE == 0)
#include "sensing/burst.h"
#endif
#if DATALOG_ENABLED
#include "health/datalog.h"
#include "health/feedback.h"
#endif
#include <Preferences.h>

#if HEALTH_ENABLED
#include "health/health.h"
#include "sensing/spectrum.h"
#if HEALTH_PERSIST
#include <Preferences.h>
#endif
#endif

// settings.h declares `extern Settings settings;`. THIS is its one definition.
//
// It was missing, and the failure was a linker error rather than a compile error:
// every translation unit saw the declaration and was happy, and nothing complained
// until ld went looking for the storage. A -fsyntax-only check cannot catch this
// by construction, which is why test/compile_firmware.cpp now links rather than
// merely parsing -- see test/stubs/stubs.cpp.
//
// NOT in RTC memory, unlike `rtc` below. Settings are reloaded from NVS by
// settingsLoad() on every boot, so they do not need to survive deep sleep; and RTC
// memory is a scarce 8 KB that the state machine has a better claim on.
laundry::Settings laundry::settings;

uint8_t lis3dhAddr = LIS3DH_ADDR;

static bool detectLis3dhAddress() {
  const uint8_t alternateAddr =
      static_cast<uint8_t>(LIS3DH_ADDR == 0x18 ? 0x19 : 0x18);
  const uint8_t candidates[] = {
      static_cast<uint8_t>(LIS3DH_ADDR), alternateAddr};
  for (uint8_t address : candidates) {
    if (laundry::readReg(address, 0x0F) == 0x33) {
      lis3dhAddr = address;
      return true;
    }
  }
  lis3dhAddr = LIS3DH_ADDR;
  return false;
}

#if POWER_MODE == 1
#include "power/power.h"
// RTC memory survives deep sleep. Everything the state machine needs to carry
// between wakes lives here.
RTC_DATA_ATTR laundry::RtcState laundry::rtc;
#if BATTERY_MONITOR
#include <Adafruit_MAX1704X.h>
static Adafruit_MAX17048 fuelGauge;
static bool fuelGaugeOk = false;
#endif
#endif

// ---------------------------------------------------------------------------
// Topics
// ---------------------------------------------------------------------------
// Built at boot from the device MAC, so one firmware image can serve every
// unit without topic collisions. See settings.h for why identity is not
// customer-configurable.
static char uniqPrefix[24];
static char T_AVAILABILITY[48], T_RUNNING[48], T_VIBRATION[48], T_STATUS[48];
static char T_DURATION[48], T_ACK[48], T_HEALTH[48], T_HEALTH_JSON[56];
static char T_HEALTH_ACK[56], T_CYCLES[48], T_BATTERY[48], T_OTA[48];
static char T_ATTEST[48], T_RECORD[48], T_FEEDBACK[48];
// Fleet-wide. One publish here updates every unit on the site, which is the
// difference between a 60-machine rollout being one command or 60 crouches.
static const char* T_OTA_ALL = "laundry/all/ota";

static void buildTopics() {
  const char* id = laundry::deviceId();
  snprintf(uniqPrefix, sizeof(uniqPrefix), "laundry_%s", id);
  auto t = [&](char* dst, size_t n, const char* leaf) {
    snprintf(dst, n, "laundry/%s/%s", id, leaf);
  };
  t(T_AVAILABILITY, sizeof(T_AVAILABILITY), "availability");
  t(T_RUNNING,      sizeof(T_RUNNING),      "running");
  t(T_VIBRATION,    sizeof(T_VIBRATION),    "vibration");
  t(T_STATUS,       sizeof(T_STATUS),       "status");
  t(T_DURATION,     sizeof(T_DURATION),     "duration");
  t(T_ACK,          sizeof(T_ACK),          "ack");
  t(T_HEALTH,       sizeof(T_HEALTH),       "health");
  t(T_HEALTH_JSON,  sizeof(T_HEALTH_JSON),  "health_detail");
  t(T_HEALTH_ACK,   sizeof(T_HEALTH_ACK),   "health_ack");
  t(T_CYCLES,       sizeof(T_CYCLES),       "cycles");
  t(T_BATTERY,      sizeof(T_BATTERY),      "battery");
  t(T_OTA,          sizeof(T_OTA),          "ota");
  t(T_ATTEST,       sizeof(T_ATTEST),       "attestation");
  t(T_RECORD,       sizeof(T_RECORD),       "record");
  t(T_FEEDBACK,     sizeof(T_FEEDBACK),     "feedback");
}

// ---------------------------------------------------------------------------
// Globals
// ---------------------------------------------------------------------------
static Adafruit_LIS3DH lis;

// This wake's averaged temperature reading, and the delta derived from it.
// Sampled once in setup(); see the note there. INT16_MIN means the channel did
// not answer, which is why the delta carries its own validity flag rather than
// leaning on a sentinel.
static int16_t thermalCounts = INT16_MIN;
// Mode-1 only: the delta is computed in batteryWake() and copied into the cycle
// record there. Declaring them unconditionally produced two -Wunused-variable
// warnings on every mains build, and warning noise is how a real warning gets
// scrolled past.
#if POWER_MODE == 1
static int thermalDelta = 0;
static bool thermalDeltaValid = false;
#endif
static WiFiClient netClient;
static PubSubClient mqtt(netClient);
static laundry::Detector* detector = nullptr;
static Preferences prefs;
static laundry::Portal portal(prefs, detector);
static laundry::Sht40 sht40;
static laundry::Sht40Reading ambientReading = {};
static bool ambientReadingValid = false;
#if NETSERVER_ENABLED
static laundry::WebCert webCert;
static laundry::NetServer netServer;
#endif
#if OTA_ENABLED
static laundry::OtaRequest otaPending;
#endif
static bool deviceAttested = true;
#if DATALOG_ENABLED
static laundry::DataLog dataLog;
#endif

static uint32_t lastSampleUs = 0;
#if POWER_MODE != 1
static uint32_t lastPublishMs = 0;  // loop()-only; see note at updateLed
#endif
static uint32_t lastMqttAttemptMs = 0;
static uint32_t mqttBackoffMs = 1000;
static laundry::State lastPublishedState = laundry::State::Settling;

// "Laundry is done and still sitting in the machine" tracking.
static bool awaitingPickup = false;
static uint32_t lastNagMs = 0;
static int nagCount = 0;
static uint32_t lastCycleMinutes = 0;

static const uint32_t SAMPLE_INTERVAL_US = 20000;  // 50 Hz

// ---------------------------------------------------------------------------
// Condition monitoring state
// ---------------------------------------------------------------------------
// Worst severity from the most recent health report, for CycleRecord.
//
// OUTSIDE the #if on purpose: logCycle() reads it unconditionally, so putting it
// inside the guard breaks every HEALTH_ENABLED 0 build. It stays 0 when health is
// compiled out, which is exactly what "no finding" should mean in the export.
static uint8_t lastHealthSeverity = 0;

#if HEALTH_ENABLED || (NETSERVER_ENABLED && POWER_MODE == 0)
static laundry::BurstCapture burstCapture(LIS3DH_ADDR);
#endif

#if HEALTH_ENABLED
static laundry::HealthMonitor* health = nullptr;
static float lastHealthMeanRms = 0.0f;
static bool lastHealthSpectralValid = false;
static float lastHealthCrest = 0.0f, lastHealthKurtosis = 0.0f;
static float lastHealthHighBand = 0.0f, lastHealthCentroid = 0.0f;

// Accumulated across the current cycle.
static float cycleRmsSum = 0.0f;
static uint32_t cycleRmsCount = 0;
static float cycleSpinPeak = 0.0f;

// Best burst captured this cycle, and the vibration level at which we took it.
// A washer's most energetic moment is the final spin, which comes last, so we
// allow re-capture whenever we see a substantially louder phase.
static float bestBurstRms = 0.0f;
static int burstsThisCycle = 0;
static bool haveBurstFeatures = false;
static float burstCrest = 0.0f, burstKurtosis = 0.0f;
static float burstHighBand = 0.0f, burstCentroid = 0.0f;
static const int MAX_BURSTS_PER_CYCLE = 3;
#endif

struct CycleAmbientReading {
  bool valid;
  int16_t tempCentiC;
  uint16_t humidityCentiPct;
};

#if POWER_MODE == 0
static int32_t cycleAmbientTempCentiSum = 0;
static int32_t cycleHumidityCentiSum = 0;
static uint32_t cycleAmbientSampleCount = 0;
static uint32_t lastAmbientSampleMs = 0;
static bool ambientAttemptedThisCycle = false;
#endif

static void setAmbientReading(bool valid,
                              const laundry::Sht40Reading& reading) {
  ambientReadingValid = valid;
  if (valid) ambientReading = reading;
  portal.updateAmbient(ambientReading.tempCentiC,
                       ambientReading.humidityCentiPct, valid);
#if NETSERVER_ENABLED
  netServer.updateAmbient(ambientReading.tempCentiC,
                          ambientReading.humidityCentiPct, valid);
#endif
}

static void resetCycleAmbient() {
#if POWER_MODE == 1
  laundry::rtc.ambientTempCentiSum = 0;
  laundry::rtc.humidityCentiSum = 0;
  laundry::rtc.ambientSampleCount = 0;
#else
  cycleAmbientTempCentiSum = 0;
  cycleHumidityCentiSum = 0;
  cycleAmbientSampleCount = 0;
  ambientAttemptedThisCycle = false;
#endif
}

static void addCycleAmbientReading() {
  if (!ambientReadingValid) return;
#if POWER_MODE == 1
  laundry::rtc.ambientTempCentiSum += ambientReading.tempCentiC;
  laundry::rtc.humidityCentiSum += ambientReading.humidityCentiPct;
  ++laundry::rtc.ambientSampleCount;
#else
  cycleAmbientTempCentiSum += ambientReading.tempCentiC;
  cycleHumidityCentiSum += ambientReading.humidityCentiPct;
  ++cycleAmbientSampleCount;
#endif
}

static CycleAmbientReading averageCycleAmbient() {
  CycleAmbientReading average = {false, 0, 0};
#if POWER_MODE == 1
  const uint32_t count = laundry::rtc.ambientSampleCount;
  if (count == 0) return average;
  average.tempCentiC = static_cast<int16_t>(
      laundry::rtc.ambientTempCentiSum / static_cast<int32_t>(count));
  average.humidityCentiPct = static_cast<uint16_t>(
      laundry::rtc.humidityCentiSum / static_cast<int32_t>(count));
#else
  const uint32_t count = cycleAmbientSampleCount;
  if (count == 0) return average;
  average.tempCentiC = static_cast<int16_t>(
      cycleAmbientTempCentiSum / static_cast<int32_t>(count));
  average.humidityCentiPct = static_cast<uint16_t>(
      cycleHumidityCentiSum / static_cast<int32_t>(count));
#endif
  average.valid = true;
  return average;
}

#if POWER_MODE == 0
static void serviceAmbientWhileRunning(laundry::State state) {
  if (state != laundry::State::Running) return;
  const uint32_t now = millis();
  if (ambientAttemptedThisCycle && now - lastAmbientSampleMs < 30000UL)
    return;
  lastAmbientSampleMs = now;
  ambientAttemptedThisCycle = true;
  if (sht40.read()) {
    setAmbientReading(true, sht40.reading());
    addCycleAmbientReading();
  } else {
    setAmbientReading(false, ambientReading);
    laundry::dlogln("[sht40] measurement failed while running");
  }
}
#endif

// Forward declarations (some helpers are used before their definitions).
static void mqttPublish(const char* topic, const char* value, bool retain);
static void pushNotification(const char* title, const char* body,
                             const char* priority, const char* tags,
                             const char* actions = nullptr);
static void onCycleStarted();
static void onCycleFinished(uint32_t durationSec, float peakRms);
#if DATALOG_ENABLED
static void logCycle(uint32_t durationSec, float peakRms, uint32_t seq);
#endif
static int batteryPercent();

// Set when LIS3DH initialization is not confirmed. Mains mode keeps running so
// the unit can be reached and diagnosed; battery mode sleeps and retries.
static bool accelMissing = false;
#if OTA_ENABLED
static void otaRunPendingIfAny();
#endif

// ---------------------------------------------------------------------------
// LED
// ---------------------------------------------------------------------------
static void ledWrite(bool on) {
#if PIN_LED >= 0
#if LED_ACTIVE_LOW
  digitalWrite(PIN_LED, on ? LOW : HIGH);
#else
  digitalWrite(PIN_LED, on ? HIGH : LOW);
#endif
#else
  (void)on;
#endif
}

// Only reachable when loop() runs. In POWER_MODE 1 setup() ends in deep sleep
// and the chip restarts, so loop()'s body is compiled out and this would be
// dead code -- four -Wunused warnings that train you to ignore warnings, which
// is how the real ones get missed. Guarded with the same condition as its use.
#if POWER_MODE != 1
// Slow blink = idle, fast blink = running, solid = no WiFi.
static void updateLed(laundry::State state) {
#if PIN_LED >= 0
  const uint32_t now = millis();
  if (WiFi.status() != WL_CONNECTED) {
    ledWrite(true);
    return;
  }
  const uint32_t period = (state == laundry::State::Running) ? 400 : 3000;
  ledWrite((now % period) < 60);
#else
  (void)state;
#endif
}
#endif

// ---------------------------------------------------------------------------
// Notifications
// ---------------------------------------------------------------------------
static void pushNotification(const char* title, const char* body,
                             const char* priority, const char* tags,
                             const char* actions) {
#if NTFY_ENABLED
  if (WiFi.status() != WL_CONNECTED) return;
  if (!laundry::settings.ntfyEnabled || !laundry::settings.ntfyTopic[0]) return;

  // Note: this blocks for up to a couple of seconds and will drop some
  // accelerometer samples. It only ever runs when the machine is already
  // still, so it cannot affect detection.
  WiFiClientSecure client;
#if NTFY_ROOT_CA_SET
  // Validate the server certificate against a pinned root. If the notification
  // host rotates to a different root CA, notifications FAIL LOUDLY rather than
  // silently downgrading to an unauthenticated connection -- which is the
  // correct failure mode, but does mean this needs maintaining.
  client.setCACert(NTFY_ROOT_CA);
#else
  // No root CA configured: the connection is encrypted but UNAUTHENTICATED, so
  // anyone able to intercept traffic can read alert contents and learn the ntfy
  // topic, which on the public server is the only credential protecting it.
  // See SECURITY.md. Do not ship a product like this.
  client.setInsecure();
#endif
  HTTPClient http;

  const String url = String(laundry::settings.ntfyServer) + "/" +
                     laundry::settings.ntfyTopic;
  if (!http.begin(client, url)) {
    laundry::dlogln("[ntfy] begin failed");
    return;
  }
  http.addHeader("Title", title);
  http.addHeader("Priority", priority);
  http.addHeader("Tags", tags);
  if (actions && actions[0]) http.addHeader("Actions", actions);
  const int code = http.POST((uint8_t*)body, strlen(body));
  laundry::dlogf("[ntfy] POST -> %d\n", code);
  http.end();
#else
  (void)title; (void)body; (void)priority; (void)tags; (void)actions;
#endif
}

#if DATALOG_ENABLED && NTFY_ENABLED
static bool safeNtfyMessageId(const char* id) {
  if (!id || !id[0] || strlen(id) > 32) return false;
  for (const char* p = id; *p; ++p) {
    if (!( (*p >= '0' && *p <= '9') || (*p >= 'a' && *p <= 'z') ||
           (*p >= 'A' && *p <= 'Z') || *p == '_' || *p == '-')) return false;
  }
  return true;
}

static void applyNtfyFeedbackLine(const char* line, size_t length,
                                  char* latestId, size_t idCapacity) {
  char id[33], message[48];
  if (!laundry::parseNtfyFeedbackLine(line, length, id, sizeof(id),
                                      message, sizeof(message)) ||
      !safeNtfyMessageId(id)) return;
  if (strlen(id) >= idCapacity) return;
  memcpy(latestId, id, strlen(id) + 1);

  uint32_t seq = 0;
  uint16_t flags = 0;
  if (!laundry::parseFeedbackPayload(message, strlen(message), seq, flags)) {
    laundry::dlogln("[ntfy] ignored malformed feedback payload");
    return;
  }
  if (!dataLog.markBySeq(seq, flags)) {
    laundry::dlogf("[ntfy] feedback for cycle %u was not in the log\n",
                   (unsigned)seq);
  } else {
    laundry::dlogf("[ntfy] feedback applied to cycle %u\n", (unsigned)seq);
  }
}

// One bounded, best-effort poll per Wi-Fi wake. The response is consumed as
// bounded JSON Lines; neither an unexpectedly large cache response nor a slow
// server can hold the detector or battery radio indefinitely.
static void pollNtfyFeedback() {
  if (WiFi.status() != WL_CONNECTED || !laundry::settings.ntfyEnabled ||
      !laundry::settings.ntfyServer[0] ||
      !laundry::validFeedbackTopic(laundry::settings.ntfyTopic))
    return;

  const String storedId = prefs.getString("fb_last", "");
  char since[33] = {};
  if (safeNtfyMessageId(storedId.c_str())) {
    snprintf(since, sizeof(since), "%s", storedId.c_str());
  }

  char topic[80], url[256];
  const int topicLength = snprintf(topic, sizeof(topic), "%s-fb",
                                   laundry::settings.ntfyTopic);
  if (topicLength < 0 || (size_t)topicLength >= sizeof(topic)) return;
  char server[160];
  const size_t serverLength = strlen(laundry::settings.ntfyServer);
  const int serverLengthOut = snprintf(
      server, sizeof(server), "%s%s", laundry::settings.ntfyServer,
      laundry::settings.ntfyServer[serverLength - 1] == '/' ? "" : "/");
  if (serverLengthOut < 0 || (size_t)serverLengthOut >= sizeof(server)) return;
  const int urlLength = snprintf(url, sizeof(url), "%s%s/json?poll=1%s%s",
                                 server, topic, since[0] ? "&since=" : "",
                                 since);
  if (urlLength < 0 || (size_t)urlLength >= sizeof(url)) {
    laundry::dlogln("[ntfy] feedback poll URL is too long");
    return;
  }

  WiFiClientSecure client;
#if NTFY_ROOT_CA_SET
  client.setCACert(NTFY_ROOT_CA);
#else
  client.setInsecure();
#endif
  HTTPClient http;
  http.setTimeout(2500);
  http.setReuse(false);
  if (!http.begin(client, url)) {
    laundry::dlogln("[ntfy] feedback poll begin failed");
    return;
  }

  const int code = http.GET();
  if (code != 200) {
    laundry::dlogf("[ntfy] feedback poll -> %d\n", code);
    http.end();
    return;
  }

  Stream* stream = http.getStreamPtr();
  char line[256];
  size_t used = 0;
  size_t consumed = 0;
  char latestId[33] = {};
  const uint32_t started = millis();
  uint32_t lastDataMs = started;
  bool oversized = false;
  while (stream && millis() - started < 3000 && consumed < 4096) {
    if (stream->available() <= 0) {
      if (millis() - lastDataMs >= 200) break;
      delay(5);
      continue;
    }
    const int value = stream->read();
    if (value < 0) continue;
    lastDataMs = millis();
    ++consumed;
    if (value == '\n') {
      if (used && !oversized) applyNtfyFeedbackLine(line, used, latestId,
                                                    sizeof(latestId));
      used = 0;
      oversized = false;
    } else if (value != '\r') {
      if (used + 1 < sizeof(line)) line[used++] = (char)value;
      else oversized = true;
    }
  }
  if (used && !oversized && consumed < 4096)
    applyNtfyFeedbackLine(line, used, latestId, sizeof(latestId));
  http.end();

  if (latestId[0] && strcmp(latestId, since) != 0 &&
      prefs.putString("fb_last", latestId) == 0) {
    laundry::dlogln("[ntfy] could not persist feedback cursor");
  }
}
#endif

// ---------------------------------------------------------------------------
// MQTT
// ---------------------------------------------------------------------------
// One entity's worth of Home Assistant MQTT discovery. Collapsing seven
// near-identical blocks into this removed the class of bug where one entity
// silently kept another's unique_id after a copy-paste.
static void discoverEntity(const char* component, const char* key,
                           const char* friendly, const char* extra,
                           const char* stateTopic, bool withAvty) {
#if MQTT_ENABLED && HA_DISCOVERY
  char dev[224], topic[160], payload[820];
  snprintf(dev, sizeof(dev),
           "\"dev\":{\"ids\":[\"%s\"],\"name\":\"%s\",\"mf\":\"DIY\","
           "\"mdl\":\"Laundry Sensor\",\"sw\":\"" FIRMWARE_VERSION "\"}",
           uniqPrefix, laundry::settings.nodeName);
  snprintf(topic, sizeof(topic), "homeassistant/%s/%s/%s/config", component,
           uniqPrefix, key);
  if (withAvty) {
    snprintf(payload, sizeof(payload),
             "{\"name\":\"%s\",\"uniq_id\":\"%s_%s\",\"stat_t\":\"%s\","
             "\"avty_t\":\"%s\",%s,%s}",
             friendly, uniqPrefix, key, stateTopic, T_AVAILABILITY, extra, dev);
  } else {
    snprintf(payload, sizeof(payload),
             "{\"name\":\"%s\",\"uniq_id\":\"%s_%s\",\"stat_t\":\"%s\","
             "%s,%s}",
             friendly, uniqPrefix, key, stateTopic, extra, dev);
  }
  mqtt.publish(topic, payload, true);
#else
  (void)component; (void)key; (void)friendly; (void)extra;
  (void)stateTopic; (void)withAvty;
#endif
}

static void publishDiscovery() {
#if MQTT_ENABLED && HA_DISCOVERY
  if (!laundry::settings.mqttEnabled || !laundry::settings.mqttHost[0]) return;
  // SAY WHAT ACTUALLY HAPPENED.
  if (!mqtt.connected()) {
    laundry::dlogln("[mqtt] discovery skipped -- broker not connected");
    return;
  }

  discoverEntity("binary_sensor", "running", "Running",
                 "\"dev_cla\":\"running\",\"pl_on\":\"ON\",\"pl_off\":\"OFF\"",
                 T_RUNNING, true);
  discoverEntity("sensor", "vibration", "Vibration",
                 "\"unit_of_meas\":\"m/s^2\",\"stat_cla\":\"measurement\","
                 "\"ic\":\"mdi:vibrate\",\"sug_dsp_prc\":3",
                 T_VIBRATION, true);
  discoverEntity("sensor", "status", "Status",
                 "\"ic\":\"mdi:washing-machine\"", T_STATUS, true);
  discoverEntity("sensor", "duration", "Last cycle",
                 "\"unit_of_meas\":\"min\",\"dev_cla\":\"duration\","
                 "\"ic\":\"mdi:timer-outline\"",
                 T_DURATION, true);
#if HEALTH_ENABLED
  {
    char extra[96];
    snprintf(extra, sizeof(extra),
             "\"ic\":\"mdi:stethoscope\",\"json_attr_t\":\"%s\"",
             T_HEALTH_JSON);
    discoverEntity("sensor", "health", "Health", extra, T_HEALTH, true);
  }
  discoverEntity("sensor", "cycles", "Cycles learned",
                 "\"stat_cla\":\"total_increasing\",\"ic\":\"mdi:counter\"",
                 T_CYCLES, true);
#endif
#if POWER_MODE == 1 && BATTERY_MONITOR
  // No availability topic, and an expire_after instead: a sleeping device is not
  // an offline device, so LWT-style availability would show it dead most of the
  // time. expire_after only trips when heartbeats genuinely stop arriving.
  {
    char extra[144];
    snprintf(extra, sizeof(extra),
             "\"dev_cla\":\"battery\",\"unit_of_meas\":\"%%\","
             "\"stat_cla\":\"measurement\",\"exp_aft\":%u",
             (unsigned)(HEARTBEAT_HOURS * 3600u * 5u / 2u));
    discoverEntity("sensor", "battery", "Battery", extra, T_BATTERY, false);
  }
#endif
  laundry::dlogln("[mqtt] discovery published");
#endif
}

static void onMqttMessage(char* topic, byte* payload, unsigned int len) {
#if OTA_ENABLED
  // The ONLY topic whose payload is parsed at all. Everything else switches on
  // topic alone and ignores content. Kept deliberately narrow: bounded copy into
  // a stack buffer, strict field extraction, scheme allow-list, and the image
  // itself still has to carry a valid signature before it can be installed.
  if (strcmp(topic, T_OTA) == 0 || strcmp(topic, T_OTA_ALL) == 0) {
    if (len == 0 || len > 511) return;
    char buf[512];
    memcpy(buf, payload, len);
    buf[len] = 0;
    otaPending = laundry::parseOtaCommand(buf, len);
    if (otaPending.valid) {
      laundry::dlogf("[ota] command queued: version %s\n",
                    otaPending.version[0] ? otaPending.version : "?");
    } else {
      laundry::dlogln("[ota] command rejected as malformed");
    }
    return;
  }
#endif
  (void)payload;
  (void)len;
  if (strcmp(topic, T_ACK) == 0) {
    awaitingPickup = false;
    nagCount = 0;
    laundry::dlogln("[mqtt] pickup acknowledged");
  }
#if DATALOG_ENABLED
  else if (strcmp(topic, T_FEEDBACK) == 0) {
    uint32_t seq = 0;
    uint16_t flags = 0;
    if (laundry::parseFeedbackPayload((const char*)payload, len, seq, flags) &&
        dataLog.markBySeq(seq, flags)) {
      laundry::dlogf("[log] feedback recorded on cycle %u (flags 0x%02x)\n",
                    (unsigned)seq, flags);
    } else {
      laundry::dlogln("[log] rejected or expired feedback payload");
    }
    return;
  }
#endif
#if HEALTH_ENABLED
  else if (strcmp(topic, T_HEALTH_ACK) == 0) {
    // "I cleaned the vent" / "I relevelled it" / "this is normal now".
    // Relearn the reference rather than nagging about a fault that is fixed.
    //
    // Rate-limited because this is the one inbound message that DESTROYS state:
    // it discards learned baselines. Anyone who can publish to the broker could
    // otherwise spam it and permanently prevent health monitoring from ever
    // reaching warm-up, silently turning the feature off.
    static uint32_t lastAckMs = 0;
    const uint32_t nowMs = millis();
    if (lastAckMs != 0 && nowMs - lastAckMs < 600000u) {
      laundry::dlogln("[health] ack ignored, rate limited");
      return;
    }
    lastAckMs = nowMs;
    if (health) {
      health->acknowledgeAll();
      laundry::dlogln("[health] findings acknowledged, relearning baselines");
      mqttPublish(T_HEALTH, "learning", true);
    }
  }
#endif
}

static void ensureMqtt() {
#if MQTT_ENABLED
  if (!laundry::settings.mqttEnabled || !laundry::settings.mqttHost[0]) {
    if (mqtt.connected()) {
      mqtt.publish(T_AVAILABILITY, "offline", true);
      mqtt.disconnect();
      laundry::dlogln("[mqtt] disabled; disconnected");
    }
    return;
  }
  if (mqtt.connected()) return;
  if (WiFi.status() != WL_CONNECTED) return;

  // MQTT_ENABLED compiles in support; the saved per-device setting and broker
  // address above decide whether this unit connects.
  //
  // Measured on DW-01's first battery boot, 27 Sep 2026:
  //
  //     00:19:15.110  [mqtt] connecting...  DNS Failed for '' error -54
  //     00:19:18.120  failed rc=-2
  //
  // Three seconds, out of a six-second wake -- HALF the time the radio was on,
  // spent failing to look up the empty string.
  //
  // SIZE IT HONESTLY. The first version of this comment said "96 wakes a day,
  // five minutes of pointless radio" by multiplying the 900 s idle interval by
  // three seconds. That is wrong, and wrong in the flattering direction: the
  // radio is only raised when mustReport is true (event, heartbeat, nag, fresh
  // boot, pending image). An idle wake never associates, so it never reached
  // this function at all. With HEARTBEAT_HOURS 12 a quiet day is TWO reporting
  // wakes, not 96, and a busy one is a handful more per load.
  //
  // So the real saving is seconds a day, not minutes -- worth taking, and not an
  // explanation for a pack going flat. The thing that drains a battery in a day
  // is running POWER_MODE 0 on it, which never sleeps by design.
  //
  // It was invisible on mains because there the cost is three seconds once.
  //
  // Measured again after the guard, same unit, next boot. Time from "wifi up" to
  // "sleeping", which is the whole of the radio-on window this affects:
  //
  //     before   15.110 -> 18.161   3.05 s
  //     after    41.830 -> 41.869   0.039 s
  //
  // Association is now the entire cost of a wake (3.3 s of a 4.6 s boot), which
  // is the right place for it to be.
  const uint32_t now = millis();
  if (now - lastMqttAttemptMs < mqttBackoffMs) return;
  lastMqttAttemptMs = now;

  mqtt.setServer(laundry::settings.mqttHost, laundry::settings.mqttPort);
  Serial.print("[mqtt] connecting... ");
  const bool ok = mqtt.connect(
      uniqPrefix,
      laundry::settings.mqttUser[0] ? laundry::settings.mqttUser : nullptr,
      laundry::settings.mqttPass[0] ? laundry::settings.mqttPass : nullptr,
      T_AVAILABILITY, 0, true, "offline");
  if (ok) {
    laundry::dlogln("ok");
    mqttBackoffMs = 1000;
    mqtt.publish(T_AVAILABILITY, "online", true);
    mqtt.subscribe(T_ACK);
#if HEALTH_ENABLED
    mqtt.subscribe(T_HEALTH_ACK);
#endif
#if OTA_ENABLED
    mqtt.subscribe(T_OTA);
    mqtt.subscribe(T_OTA_ALL);
#endif
#if DATALOG_ENABLED
    mqtt.subscribe(T_FEEDBACK);
#endif
    publishDiscovery();
    lastPublishedState = laundry::State::Settling;  // force a state republish
  } else {
    laundry::dlogf("failed rc=%d\n", mqtt.state());
    // Avoid Arduino's min() macro, which differs between cores.
    mqttBackoffMs *= 2;
    if (mqttBackoffMs > 60000) mqttBackoffMs = 60000;
  }
#endif
}

static void mqttPublish(const char* topic, const char* value, bool retain) {
#if MQTT_ENABLED
  if (laundry::settings.mqttEnabled && laundry::settings.mqttHost[0] &&
      mqtt.connected()) {
    mqtt.publish(topic, value, retain);
  }
#else
  (void)topic; (void)value; (void)retain;
#endif
}

// ---------------------------------------------------------------------------
// Condition monitoring
// ---------------------------------------------------------------------------
#if HEALTH_ENABLED

#if BURST_SAMPLES > 0
// Kept static rather than heap-allocated so a fragmented heap can never make
// diagnosis fail silently after weeks of uptime. 1024 samples costs 8 KB.
static float burstBuf[BURST_SAMPLES];
static float burstScratch[BURST_SAMPLES];
#endif

static void healthResetCycle() {
  cycleRmsSum = 0.0f;
  cycleRmsCount = 0;
  cycleSpinPeak = 0.0f;
  bestBurstRms = 0.0f;
  burstsThisCycle = 0;
  haveBurstFeatures = false;
}

#if HEALTH_PERSIST
static void healthSave() {
  if (!health) return;
  const laundry::HealthMonitor::Persisted p = health->save();
  prefs.putBytes("health", &p, sizeof(p));
}

static void healthLoad() {
  if (!health) return;
  const size_t storedSize = prefs.getBytesLength("health");
  if (storedSize == sizeof(laundry::HealthMonitor::Persisted)) {
    laundry::HealthMonitor::Persisted p;
    if (prefs.getBytes("health", &p, sizeof(p)) != sizeof(p)) {
      laundry::dlogln("[health] stored baseline read failed");
      return;
    }
    health->restore(p);
    laundry::dlogf("[health] restored baselines, %u cycles learned\n",
                  (unsigned)health->cyclesObserved());
  } else if (storedSize == sizeof(laundry::HealthMonitor::PersistedV1)) {
    laundry::HealthMonitor::PersistedV1 old;
    if (prefs.getBytes("health", &old, sizeof(old)) != sizeof(old)) {
      laundry::dlogln("[health] legacy baseline read failed");
      return;
    }
    health->restore(old);
    laundry::dlogf("[health] migrated v1 baselines, %u cycles learned\n",
                  (unsigned)health->cyclesObserved());
  } else {
    laundry::dlogln("[health] no stored baselines, starting warm-up");
  }
}
#endif

// Grab a high-rate burst if this is the loudest phase we've seen this cycle.
static void healthMaybeCaptureBurst(float windowRms, float threshold) {
#if BURST_SAMPLES > 0
  // Nothing to capture FOR if the monitor was disabled at runtime.
  //
  // This is the expensive thing in the whole feature: a blocking I2C FIFO read of
  // BURST_SAMPLES at 1344 Hz -- 0.76 s each, up to MAX_BURSTS_PER_CYCLE per cycle,
  // so 2.3 s of extra awake time with the accelerometer running flat out. On a
  // battery unit that is charge spent during precisely the wake a customer turned
  // health monitoring off to avoid, and the result was being discarded anyway
  // because healthOnCycleFinished() returns immediately on a null monitor.
  //
  // Guarded here rather than only at the call sites so a future caller inherits
  // it. The call sites check too, to skip the accumulators as well.
  if (!health) return;

  if (burstsThisCycle >= MAX_BURSTS_PER_CYCLE) return;
  // Only sample genuinely energetic phases, and only when clearly louder than
  // any previous burst this cycle.
  if (windowRms < threshold * 2.0f) return;
  if (windowRms < bestBurstRms * 1.25f) return;

  const uint16_t got = burstCapture.capture(burstBuf, BURST_SAMPLES);
  ++burstsThisCycle;
  if (got < BURST_SAMPLES / 2) {
    laundry::dlogf("[health] burst capture short (%u/%u), discarding\n", got,
                  (unsigned)BURST_SAMPLES);
    return;
  }

  bestBurstRms = windowRms;
  burstCrest = laundry::crestFactor(burstBuf, got);
  burstKurtosis = laundry::kurtosis(burstBuf, got);

  // analyseSpectrum windows in place, so this must come after the time-domain
  // statistics or they would be computed on windowed data.
  const laundry::SpectrumResult sp = laundry::analyseSpectrum(
      burstBuf, burstScratch, got, laundry::BURST_SAMPLE_RATE_HZ);
  burstHighBand = sp.highBandEnergy;
  burstCentroid = sp.centroid;
  haveBurstFeatures = true;

  laundry::dlogf("[health] burst %d: crest %.2f kurt %.2f high %.3f centroid %.0fHz "
                "peak %.0fHz\n",
                burstsThisCycle, burstCrest, burstKurtosis, burstHighBand,
                sp.centroid, sp.peakFreq);
#else
  (void)windowRms; (void)threshold;
#endif
}

static void healthPublishFindings(const laundry::HealthMonitor::Report& rep,
                                  uint32_t cycleSeq) {
  char buf[24];
  snprintf(buf, sizeof(buf), "%u", (unsigned)rep.cyclesObserved);
  mqttPublish(T_CYCLES, buf, true);

  if (!rep.warmedUp) {
    laundry::dlogf("[health] warm-up %u/%u cycles\n",
                  (unsigned)rep.cyclesObserved, (unsigned)HEALTH_WARMUP_CYCLES);
    mqttPublish(T_HEALTH, "learning", true);
    return;
  }

  if (rep.findingCount == 0) {
    // Only claim "ok" when nothing has ever been flagged; a previously reported
    // finding stays reported until acknowledged.
    return;
  }

  for (int i = 0; i < rep.findingCount; ++i) {
    const laundry::Finding& f = rep.findings[i];

    laundry::dlogf("[health] %s: %s (%s, baseline %.2f -> %.2f, z %.1f)\n",
                  laundry::severityName(f.severity), f.headline,
                  laundry::featureName(f.feature), f.baseline, f.current, f.z);
    laundry::dlogf("[health]   %s\n", f.likelyCause);

    mqttPublish(T_HEALTH, laundry::severityName(f.severity), true);

    char change[32];
    if (f.pctMeaningful) {
      snprintf(change, sizeof(change), "%+.0f%%", f.pctChange * 100.0f);
    } else {
      snprintf(change, sizeof(change), "%+.2f", f.absChange);
    }

    char json[512];
    snprintf(json, sizeof(json),
             "{\"severity\":\"%s\",\"feature\":\"%s\",\"headline\":\"%s\","
             "\"baseline\":%.3f,\"current\":%.3f,\"change\":\"%s\",\"z\":%.2f,"
             "\"action\":\"%s\",\"cycles\":%u}",
             laundry::severityName(f.severity), laundry::featureName(f.feature),
             f.headline, f.baseline, f.current, change, f.z, f.action,
             (unsigned)rep.cyclesObserved);
    mqttPublish(T_HEALTH_JSON, json, true);

#if HEALTH_PUSH_WARNINGS
    // Advisories deliberately do not push. See config.h.
    if (f.severity == laundry::Severity::Warning &&
        laundry::settings.alertHealth) {
      char body[320];
      // Short body: headline, how much it moved, and one thing to do. The long
      // explanation is already in the MQTT payload above, where there is room
      // for it.
      snprintf(body, sizeof(body), "%s (%s vs normal). %s", f.headline, change,
               f.action);
      {
        char wt[56];
        snprintf(wt, sizeof(wt), "%s needs attention", laundry::settings.nodeName);
#if DATALOG_ENABLED
        char actions[320];
        if (dataLog.ready() &&
            laundry::buildFeedbackActions(laundry::settings.ntfyServer,
                                          laundry::settings.ntfyTopic,
                                          cycleSeq, actions, sizeof(actions))) {
          pushNotification(wt, body, "high", "warning", actions);
        } else {
          pushNotification(wt, body, "high", "warning");
        }
#else
        pushNotification(wt, body, "high", "warning");
#endif
      }
    }
#endif
  }
}

static void healthOnCycleFinished(uint32_t durationSec,
                                  const CycleAmbientReading& ambient,
                                  uint32_t cycleSeq) {
  laundry::CycleFeatures cf;
  cf.durationSec = durationSec;
  cf.spinPeakRms = cycleSpinPeak;
  cf.meanRms = cycleRmsCount ? (cycleRmsSum / cycleRmsCount) : 0.0f;
  cf.ambientTempC = ambient.tempCentiC / 100.0f;
  cf.ambientTempValid = ambient.valid;
  cf.spectralValid = haveBurstFeatures;
  if (haveBurstFeatures) {
    cf.crestFactor = burstCrest;
    cf.kurtosis = burstKurtosis;
    cf.highBandEnergy = burstHighBand;
    cf.spectralCentroid = burstCentroid;
  }

  lastHealthMeanRms = cf.meanRms;
  lastHealthSpectralValid = cf.spectralValid;
  lastHealthCrest = cf.spectralValid ? cf.crestFactor : 0.0f;
  lastHealthKurtosis = cf.spectralValid ? cf.kurtosis : 0.0f;
  lastHealthHighBand = cf.spectralValid ? cf.highBandEnergy : 0.0f;
  lastHealthCentroid = cf.spectralValid ? cf.spectralCentroid : 0.0f;

  if (!health) return;

  const laundry::HealthMonitor::Report rep = health->addCycle(cf);
  healthPublishFindings(rep, cycleSeq);

  // Carry the worst severity into the next logged record.
  //
  // CycleRecord::healthSeverity was declared, written into every exported CSV row
  // and documented in DATA.md as "what health monitoring said at the time" -- and
  // never assigned. The memset in logCycle() left it 0, so every record claimed
  // "no finding" even on the cycle a warning fired. Silent, and it would have
  // quietly poisoned the whole point of the export: correlating findings against
  // the cycles that produced them.
  //
  // The worst of the findings, not the first: a cycle can raise an advisory and a
  // warning together, and the row has one field.
  lastHealthSeverity = 0;
  for (int i = 0; i < rep.findingCount; ++i) {
    const uint8_t s = (uint8_t)rep.findings[i].severity;
    if (s > lastHealthSeverity) lastHealthSeverity = s;
  }

#if HEALTH_PERSIST
  healthSave();
#endif
  healthResetCycle();
}
#endif  // HEALTH_ENABLED

// ---------------------------------------------------------------------------
// WiFi
// ---------------------------------------------------------------------------
// Only reachable when loop() runs. In POWER_MODE 1 setup() ends in deep sleep
// and the chip restarts, so loop()'s body is compiled out and this would be
// dead code -- four -Wunused warnings that train you to ignore warnings, which
// is how the real ones get missed. Guarded with the same condition as its use.
#if POWER_MODE != 1
static void ensureWifi() {
  // Give the initial boot connection time to finish. Restarting it every ten
  // seconds could keep a slower association from ever completing.
  static uint32_t lastAttempt = millis();
  if (WiFi.status() == WL_CONNECTED) return;

  const uint32_t now = millis();
  if (now - lastAttempt < 30000) return;
  lastAttempt = now;

  const int status = static_cast<int>(WiFi.status());
  if (status == WL_STOPPED) {
    const bool modeStarted = WiFi.mode(WIFI_STA);
    const auto beginStatus =
        WiFi.begin(laundry::settings.wifiSsid, laundry::settings.wifiPass);
    laundry::dlogf(
        "[wifi] station restart mode=%s begin=%d status=%d\n",
        modeStarted ? "ok" : "failed", static_cast<int>(beginStatus),
        static_cast<int>(WiFi.status()));
  } else {
    const bool reconnectStarted = WiFi.reconnect();
    laundry::dlogf("[wifi] reconnect status=%d request=%s\n", status,
                   reconnectStarted ? "ok" : "failed");
  }
}
#endif

// ---------------------------------------------------------------------------
// Battery mode
// ---------------------------------------------------------------------------
#if POWER_MODE == 1

// Bring the radio up only when we actually have something to say. Returns
// false on timeout, in which case we sleep and try again next cycle rather
// than burning the battery retrying.
static bool bringUpNetwork(uint32_t timeoutMs) {
  if (WiFi.status() == WL_CONNECTED) return true;

  const uint32_t start = millis();
  WiFi.mode(WIFI_STA);
  WiFi.begin(laundry::settings.wifiSsid, laundry::settings.wifiPass);
  while (WiFi.status() != WL_CONNECTED && millis() - start < timeoutMs) {
    delay(50);
  }
  if (WiFi.status() != WL_CONNECTED) {
    laundry::dlogln("[power] wifi timeout, will retry next wake");
    return false;
  }
  // BSSID AND CHANNEL, NOT JUST RSSI.
  //
  // An RSSI number on its own is not a measurement of anything. There are three
  // APs in this house; on 26 Sep a -53 and a -75 were compared as if they showed
  // the antenna standoff mattering, and they were two different radios. That is
  // why /api/status carries bssid and chan.
  //
  // A BATTERY UNIT CANNOT SERVE /api/status -- the LAN server lives in loop(),
  // which POWER_MODE 1 never reaches -- so this line is the only place the
  // information exists for the hardware the fleet is actually built from.
  // Without it, every future signal comparison on a battery unit is guesswork
  // about which AP answered.
  laundry::dlogf("[power] wifi up in %ums, rssi %d dBm, bssid %s ch %d\n",
                (unsigned)(millis() - start), WiFi.RSSI(),
                WiFi.BSSIDstr().c_str(), WiFi.channel());
#if POWER_MODE == 1
  // STASH IT. The cycle record is written while the radio is still off, so this
  // is the only moment the figures exist on a battery unit. See CycleRecord.
  {
    const int r = WiFi.RSSI();
    laundry::rtc.lastRssi = (int8_t)(r < -128 ? -128 : (r > 127 ? 127 : r));
    laundry::rtc.lastChan = (uint8_t)WiFi.channel();
    const uint8_t* b = WiFi.BSSID();
    if (b) memcpy(laundry::rtc.lastBssid, b, 6);
    laundry::rtc.haveRf = (b != nullptr);
  }
#endif
#if DATALOG_ENABLED
  configTime(0, 0, "pool.ntp.org", "time.nist.gov");
#endif

#if MQTT_ENABLED
  mqtt.setServer(laundry::settings.mqttHost, laundry::settings.mqttPort);
  mqtt.setBufferSize(1024);
  mqtt.setCallback(onMqttMessage);
  ensureMqtt();
  // Give any inbound acknowledgements a moment to arrive.
  for (int i = 0; i < 20 && mqtt.connected(); ++i) {
    mqtt.loop();
    delay(10);
  }
#endif
  return true;
}

static void tearDownNetwork() {
#if MQTT_ENABLED
  if (mqtt.connected()) {
    mqtt.loop();
    mqtt.disconnect();
  }
#endif
  WiFi.disconnect(true);
  WiFi.mode(WIFI_OFF);
}

// Battery AT REST, sampled before the radio comes up.
//
// MEASURE IT WHEN NOTHING IS DRAWING CURRENT. publishBattery() runs inside the
// bringUpNetwork() block, so every reading this project has taken was made with
// WiFi associated and transmitting. A 2000 mAh cell sags under a ~150 mA TX
// burst, the MAX17048 recomputes state-of-charge from that sagging voltage, and
// reports far below the resting charge.
//
// That is the whole history of absurd readings: 103% at 4.14 V, 63% and 103%
// fifteen minutes apart, and on 15 Oct 2026 a LOW BATTERY ALERT at 19% on a
// pack that read 38% / 3.79 V at rest minutes later. The alert logic was
// correct; it was handed a bad number.
//
// -1 means not sampled this wake, in which case publishBattery() falls back to
// reading it live rather than inventing one.
static float restPct = -1.0f;
static float restVolts = -1.0f;

static void sampleBatteryAtRest() {
#if BATTERY_MONITOR
  if (!fuelGaugeOk) return;
  restPct = fuelGauge.cellPercent();
  restVolts = fuelGauge.cellVoltage();
#endif
}

static void publishBattery() {
#if BATTERY_MONITOR
  if (!fuelGaugeOk) return;
  const float pct = (restPct >= 0.0f) ? restPct : fuelGauge.cellPercent();
  const float volts = (restVolts >= 0.0f) ? restVolts : fuelGauge.cellVoltage();
  laundry::dlogf("[power] battery %.0f%% (%.2fV)\n", pct, volts);
  const int clamped = (int)(pct < 0 ? 0.0f : (pct > 100 ? 100.0f : pct));
  char buf[16];
  snprintf(buf, sizeof(buf), "%d", clamped);
  mqttPublish(T_BATTERY, buf, true);

  // A flat battery is the ONLY failure in this firmware that is silent by
  // construction. Everything else announces itself -- WiFi retries and logs, a
  // bad update rolls back, an unsigned image is refused. But a dead sensor and an
  // idle machine produce identical output: nothing. The customer does not
  // experience a fault, they experience their alerts quietly ceasing to exist,
  // and the natural reading of silence is "the load must still be running".
  //
  // MQTT already carried the percentage, and Home Assistant builds a battery
  // entity from it. That serves the minority running a broker. The customer this
  // product is actually for -- ntfy on a phone, no hub -- got nothing.
  const laundry::BattStage stage = laundry::batteryCheck(
      clamped, laundry::rtc.onExternalPower, laundry::rtc.battAlert);
  if (stage != laundry::BattStage::None) {
    // Grouped with health alerts rather than given its own toggle. It is a "this
    // device needs attention" message, and PARTS.md keeps health alerts ON for
    // laundromats precisely because a commercial operator still needs to know
    // about a unit that has stopped working, even with cycle alerts silenced.
    if (laundry::settings.alertHealth) {
      char body[128];
      laundry::batteryBody(stage, laundry::settings.nodeName, clamped, body,
                           sizeof(body));
      const bool urgent = (stage == laundry::BattStage::Urgent);
      pushNotification(laundry::batteryTitle(stage, laundry::settings.nodeName),
                       body, urgent ? "urgent" : "default",
                       urgent ? "rotating_light" : "warning");
    }
    laundry::dlogf("[power] LOW BATTERY alert (%s) at %d%%\n",
                  stage == laundry::BattStage::Urgent ? "urgent" : "warn",
                  clamped);
  }
#endif
}

// One wake: restore state, sample, decide, report if needed, sleep again.
// Never returns.
static void batteryWake() {
  const bool fresh = !laundry::rtcValid();
  if (fresh) {
    // CARRY THE MOTION-WIRE RESULT ACROSS THE WIPE.
    //
    // rtcInit() memsets the whole struct, and it runs AFTER setup() has already
    // detected the INT wire and stored the answer here. So a cold boot detected
    // the wire correctly, printed "motion wake active", and then erased the
    // result before nextSleepSeconds() could read it -- falling back to the
    // 120 s solder-free interval and silently discarding the entire battery
    // saving the wire exists to provide.
    //
    // It self-corrected on the SECOND wake, because rtcInit() no longer runs
    // once the magic is set, which made it look intermittent rather than wrong.
    const bool wireChecked = laundry::rtc.motionWireChecked;
    const bool wirePresent = laundry::rtc.motionWirePresent;
    laundry::rtcInit();
    laundry::rtc.motionWireChecked = wireChecked;
    laundry::rtc.motionWirePresent = wirePresent;
    laundry::dlogln("[power] cold start, RTC state initialised");
  } else {
    detector->restore(laundry::rtc.detector);
  }

  // Settle the virtual clock against the measured wake-to-wake interval, before
  // anything below reads virtualMs or windowSec. Contributes nothing on a cold
  // start, where there is no previous wake to measure against.
  laundry::accountForWake();

  if (sht40.begin()) {
    setAmbientReading(true, sht40.reading());
  } else {
    setAmbientReading(false, ambientReading);
    laundry::dlogln("[sht40] no CRC-valid measurement this wake");
  }

  ++laundry::rtc.wakeCount;

  laundry::dlogf("[power] wake #%u (%s)\n", (unsigned)laundry::rtc.wakeCount,
                laundry::wakeReasonName());

#if BATTERY_MONITOR && USB_AUTODETECT
  // Infer external power from charge direction. Ambiguous readings (a full
  // battery on USB charges at ~0 %/hr) leave the previous verdict standing.
  if (fuelGaugeOk) {
    const float rate = fuelGauge.chargeRate();
    const bool wasExternal = laundry::rtc.onExternalPower;
    if (rate > 0.5f) {
      laundry::rtc.onExternalPower = true;
    } else if (rate < -0.5f) {
      laundry::rtc.onExternalPower = false;
    }
    if (laundry::rtc.onExternalPower != wasExternal) {
      laundry::dlogf("[power] now on %s (charge rate %+.1f %%/hr)\n",
                    laundry::rtc.onExternalPower ? "USB" : "battery", rate);
    }
  }
#endif

  // --- sample a short burst at 50 Hz -------------------------------------
  //
  // WAIT FOR THE FIRST REAL CONVERSION BEFORE THE WINDOW OPENS.
  //
  // setup() calls lis.begin() on every wake, which rewrites the control
  // registers and restarts conversions. At 50 Hz the output registers hold
  // nothing for the first 20 ms, and getEvent() reports zeros. Sampling straight
  // into that window is what produced this, on a unit sitting still:
  //
  //     POWER_MODE 1:  rms 8.0193   thr 32.0771   floor 8.0193
  //     POWER_MODE 0:  rms 0.038    thr  0.166    floor  0.041
  //
  // A factor of two hundred, same sensor, same desk. The dead samples enter the
  // high-pass filter as a step of roughly gravity; the adaptive noise floor then
  // settles on that, the threshold becomes four times it, and a dryer producing
  // tenths of a m/s^2 can never clear the bar. DW-01 ran two complete cycles on
  // 27 Sep 2026 and recorded nothing for exactly this reason.
  //
  // Mode 0 never showed it: setup() there spends seconds on Wi-Fi and MQTT
  // before the first sample, by which time the sensor is long since live.
  // "NOT ZERO" WAS NOT A STRICT ENOUGH TEST. Measured, 27 Sep 2026:
  //
  //     original        rms 8.02   thr 32.08     dead zeros
  //     mag > 1.0f      rms 2.42   thr  9.70     still 60x mode 0
  //     gravity band    (this)
  //
  // Rejecting only zeros left a second phase: readings that are non-zero,
  // plausible, and wrong. Those passed the guard and primed gravity_ away from
  // 9.8, so every real sample afterwards read as a large deviation decaying
  // across the burst. Over ~37 samples in 750 ms that averages to something like
  // 2.4; mode 0's far longer window dilutes the identical transient to nothing,
  // which is why only battery units were ever broken.
  //
  // A sensor epoxied to an appliance reads one g, always. Anything outside a
  // generous band around it is not a measurement of this machine.
  // PUT THE SENSOR INTO MEASURING CONFIGURATION FIRST.
  //
  // setup() runs configureMotionInterrupt() on every wake, which leaves the
  // LIS3DH at 10 Hz, 8-bit, filtered-output -- the settings for a chip watching
  // for movement, not one measuring it. See configureForSampling() in power.h
  // for the two faults that produced and the sample dump that found them.
  //
  // RECOVER THE BUS AND RETRY IF THE SENSOR DID NOT TAKE IT. Not belt-and-
  // braces: from 3 to 10 Oct 2026 this silently left the LIS3DH in the wrong
  // mode with BDU still set, and the unit detected nothing for a week while
  // looking perfectly healthy. The fuel gauge NACKs on this bus at every boot,
  // and a wedged i2c-ng driver accepts writes and delivers none of them.
  if (!laundry::configureForSampling(lis3dhAddr)) {
    // STEP 1: the bus. A wedged i2c-ng driver accepts writes and delivers none.
    laundry::dlogln("[accel] not sampling -- recovering I2C and retrying");
    const laundry::I2cRecovery rec = laundry::i2cBusRecover(PIN_SDA, PIN_SCL);
    Wire.begin(PIN_SDA, PIN_SCL);
    Wire.setClock(400000);

    if (!laundry::configureForSampling(lis3dhAddr)) {
      // STEP 2: the part. It is on always-on power and never resets with the
      // ESP32, so a stuck state outlives every reboot and every reflash. BOOT
      // is the only way to clear it short of unplugging the battery -- and on
      // a bonded unit, unplugging the battery means destroying the case.
      laundry::dlogln("[accel] rebooting the LIS3DH (CTRL_REG5 BOOT)");
      laundry::accelReboot(lis3dhAddr);
      lis.begin(lis3dhAddr);
      lis.setRange(LIS3DH_RANGE_4_G);
      lis.setDataRate(LIS3DH_DATARATE_50_HZ);

      if (!laundry::configureForSampling(lis3dhAddr)) {
        laundry::dlogf("[accel] DEAD after reboot (bus stuck=%d) -- this wake "
                       "cannot detect anything\n", rec.wasStuck ? 1 : 0);
      } else {
        laundry::dlogln("[accel] recovered by reboot");
      }
    }
  }

  {
    const uint32_t settle = millis();
    sensors_event_t good;
    bool haveGood = false;
    while (millis() - settle < 200) {
      sensors_event_t e;
      lis.getEvent(&e);
      const float m = sqrtf(e.acceleration.x * e.acceleration.x +
                            e.acceleration.y * e.acceleration.y +
                            e.acceleration.z * e.acceleration.z);
      if (m > 6.0f && m < 14.0f) { good = e; haveGood = true; break; }
      delay(5);
    }
    // Prime the filter from that sample and throw the result away, so the first
    // sample of the burst proper is already a deviation from a correct gravity
    // estimate rather than the step that establishes it.
    if (haveGood) {
      (void)detector->highPass(good.acceleration.x, good.acceleration.y,
                               good.acceleration.z);
    } else {
      // Print the raw registers the Adafruit library is reading through. If
      // 0x28-0x2D are all zero the part is not converting; if they hold sane
      // values while getEvent() does not, the fault is in the library's
      // scaling, not the sensor. Those need opposite fixes and nothing so far
      // has distinguished them.
      // CTRL_REG2 IS THE ONE TO WATCH. Bit 3 (FDS) puts HIGH-PASS FILTERED data
      // in the output registers, which at rest reads ~0 on every axis -- exactly
      // what DW-01 produced. The interrupt comparator uses that same filtered
      // path, which is why it kept firing correctly on movement while the
      // outputs looked dead, and why "the red LED still responds to motion"
      // disproved the failed-sensor theory.
      //
      // configureForSampling() writes 0x00 here and verifies the read-back, so
      // if this prints 09 the write is being undone after that check.
      laundry::dlogf("[power] WARNING: no plausible accel reading before burst"
                     " [c1=%02X c2=%02X c4=%02X st%02X "
                     "xl%02X xh%02X yl%02X yh%02X zl%02X zh%02X]\n",
                     laundry::readReg(lis3dhAddr, 0x20),
                     laundry::readReg(lis3dhAddr, 0x21),
                     laundry::readReg(lis3dhAddr, 0x23),
                     laundry::readReg(lis3dhAddr, 0x27),
                     laundry::readReg(lis3dhAddr, 0x28),
                     laundry::readReg(lis3dhAddr, 0x29),
                     laundry::readReg(lis3dhAddr, 0x2A),
                     laundry::readReg(lis3dhAddr, 0x2B),
                     laundry::readReg(lis3dhAddr, 0x2C),
                     laundry::readReg(lis3dhAddr, 0x2D));
    }
  }

  const uint32_t burstStart = millis();
  float sumSq = 0.0f;
  uint32_t n = 0;
  uint32_t nextSampleUs = micros();
  const uint32_t burstMs = laundry::effectiveBurstMs();
  while (millis() - burstStart < burstMs) {
    if ((int32_t)(micros() - nextSampleUs) < 0) continue;
    nextSampleUs += SAMPLE_INTERVAL_US;

    sensors_event_t evt;
    lis.getEvent(&evt);
    // Second guard, for a sample that drops out mid-burst. highPass() returns 0
    // for these rather than a gravity-sized deviation, but counting them would
    // still drag the RMS down, so they are not counted at all -- a missing
    // sample is not a quiet one.
    const float mag = sqrtf(evt.acceleration.x * evt.acceleration.x +
                            evt.acceleration.y * evt.acceleration.y +
                            evt.acceleration.z * evt.acceleration.z);
    // DUMP BEFORE THE FILTER, NOT AFTER.
    //
    // The dump used to sit below the plausibility check, so a wake where EVERY
    // sample was rejected printed nothing at all -- and that is exactly the
    // wake worth seeing. On 10 Oct 2026 a unit that had detected nothing for a
    // week produced "no plausible accel reading" and not one sample to explain
    // why. A diagnostic that only works when things are working is not one.
    if (laundry::rtc.wakeCount <= 1 && n < 8) {
      laundry::dlogf("[burst] %u x=%.4f y=%.4f z=%.4f mag=%.4f %s\n",
                     (unsigned)n, evt.acceleration.x, evt.acceleration.y,
                     evt.acceleration.z, mag,
                     (mag < 6.0f || mag > 14.0f) ? "REJECTED" : "ok");
    }

    // Same band as the settle check above. A dropout mid-burst is not a quiet
    // sample and must not be counted as one.
    if (mag < 6.0f || mag > 14.0f) continue;
    const float dev = detector->highPass(
        evt.acceleration.x, evt.acceleration.y, evt.acceleration.z);

    // Accepted-sample detail, cold start only. The rejected-or-not dump above
    // runs first and unconditionally; this adds the filter output for samples
    // that got as far as the detector.
    // RAW SAMPLE DUMP, cold start only.
    //
    // Two builds in a row reported rms 2.4243 -- identical to four decimals. A
    // live sensor does not do that; identical output means identical input, so
    // the burst is not reading fresh conversions. Three rounds of reasoning
    // about WHY have now been wrong (dead zeros, then partially-settled
    // readings), so this prints what is actually arriving instead.
    //
    // Expect: x/y/z drifting in the last decimal, mag near 9.8, dev near zero.
    // If every row is byte-identical the registers are frozen -- which would
    // point at the BDU bit set in thermalBegin(), since a register pair under
    // BDU stays locked until BOTH halves are read.
    if (laundry::rtc.wakeCount <= 1 && n < 8) {
      laundry::dlogf("[burst] %u x=%.4f y=%.4f z=%.4f mag=%.4f dev=%.4f\n",
                     (unsigned)n, evt.acceleration.x, evt.acceleration.y,
                     evt.acceleration.z, mag, dev);
    }

    sumSq += dev * dev;
    ++n;
  }
  if (n == 0) n = 1;
  const float rms = sqrtf(sumSq / (float)n);


  // The window represents elapsed real time since the last wake, not the time we
  // spent sampling. Zero is legitimate on a rapid motion wake -- the fraction of
  // a second is carried, not lost -- but the detector needs at least one second
  // to reason about, and the first window after a cold start has nothing behind
  // it at all.
  const uint32_t windowSec =
      laundry::rtc.windowSec > 0 ? laundry::rtc.windowSec : 1;

  const laundry::Update u =
      detector->processWindow(rms, laundry::rtc.virtualMs, windowSec);

  if (u.event == laundry::Event::CycleStarted) resetCycleAmbient();
  if (u.state == laundry::State::Running) addCycleAmbientReading();

  // HOURLY SUMMARY, so an idle day is not a blank.
  //
  // Accumulate every wake, emit one line an hour, and keep ONLY that line plus
  // real events in the ring. At 4000 wakes a day the per-wake lines wrap a 3 KB
  // buffer every three minutes, which made the ring useless for exactly the
  // question being asked of it: when, across a quiet day, do the motion wakes
  // actually happen?
  if (u.rms > laundry::rtc.sumPeakRms) laundry::rtc.sumPeakRms = u.rms;
  const bool summaryDue =
      (laundry::rtc.virtualMs - laundry::rtc.lastSummaryMs) >= 3600000UL;

  // Routine idle wakes stay out of the ring entirely; Serial still gets
  // everything, so nothing is lost when a cable is attached.
  laundry::diagSetCapture(summaryDue || u.event != laundry::Event::None);

  laundry::dlogf("[power] rms %.4f thr %.4f floor %.4f state %s quiet %us\n",
                u.rms, u.threshold, u.noiseFloor, laundry::stateName(u.state),
                (unsigned)u.quietSec);

  if (summaryDue) {
    laundry::dlogf("[hour] +%lum motion %lu timer %lu peak %.3f batt %d%%\n",
                   (unsigned long)((laundry::rtc.virtualMs -
                                    laundry::rtc.lastSummaryMs) / 60000UL),
                   (unsigned long)laundry::rtc.sumMotion,
                   (unsigned long)laundry::rtc.sumTimer,
                   laundry::rtc.sumPeakRms, batteryPercent());

    // AND INTO FLASH, because RTC memory does not survive what this needs to
    // survive.
    //
    // The 12-15 Oct idle test produced nothing: three days, a 19% battery alert
    // proving the unit was awake and reaching the network, and not one hourly
    // line left in the ring. RTC_NOINIT survives deep sleep and a software
    // reset in theory; across three days of real sleeps on this chip it did
    // not, and the boot that collected the data reported a cold start.
    //
    // 24 writes a day against a flash rated for 100k cycles per sector is
    // nothing, and NVS wear-levels on top of that. A record that survives
    // brownouts, resets and reflashes is worth far more than the write budget.
    //
    // Keep only the newest 32 summaries in one NVS blob. This avoids a separate
    // key per hour, which exhausted the small NVS partition on long-running units.
    {
      laundry::HourlySummary summary = {
          (uint32_t)((laundry::rtc.virtualMs - laundry::rtc.lastSummaryMs) / 60000UL),
          laundry::rtc.sumMotion, laundry::rtc.sumTimer,
          laundry::rtc.sumPeakRms, (int16_t)batteryPercent(),
          (int16_t)(fuelGaugeOk ? (int)(fuelGauge.cellVoltage() * 1000.0f) : -1)};
      laundry::HourlyHistory history = {};
      bool persisted = false;
      if (!laundry::loadHourlyHistory(prefs, history, persisted) ||
          !laundry::saveHourlySummary(prefs, history, summary)) {
        laundry::dlogln("[hour] history save failed; NVS may be full");
      }
    }
    laundry::rtc.lastSummaryMs = laundry::rtc.virtualMs;
    laundry::rtc.sumMotion = 0;
    laundry::rtc.sumTimer = 0;
    laundry::rtc.sumPeakRms = 0.0f;
  }

  // RE-ARM FOR SLEEP. The burst just reconfigured the sensor for measurement;
  // it must go back to 10 Hz low-power with the interrupt routed to INT1 before
  // this wake ends, or the unit sleeps with nothing watching for movement and
  // draws more current doing it.
  //
  // Done here rather than relying on setup()'s call, which already ran on this
  // wake and is what configureForSampling() undid.
  //
  // NOT WHILE THE MACHINE IS ALREADY RUNNING. The interrupt exists to notice a
  // cycle STARTING; once the detector knows one is under way it adds nothing,
  // and the running interval already polls every 15 s.
  //
  // Measured on DW-01, 10-12 Oct 2026: 5042 wakes in 47 hours, one every 33
  // seconds, 82% of them motion -- including an unbroken run of them
  // immediately after [cycle] STARTED. The pack went 4.14 V to 3.85 V in two
  // days, which is a four-day battery against a design figure of years.
  //
  // Unrouting INT1 (CTRL_REG3 = 0) costs no detection: the timer is already
  // sampling four times a minute, which is how the cycle END is found anyway.
  // The next timer wake re-arms it when the state leaves Running.
#if MOTION_WAKE_PIN >= 0
  if (laundry::rtc.motionWirePresent) {
    const bool machineActive = (u.state == laundry::State::Running ||
                                u.state == laundry::State::Starting);
    if (machineActive) {
      Wire.beginTransmission(lis3dhAddr);
      Wire.write(0x22);  // CTRL_REG3
      Wire.write(0x00);  // I1_IA1 off -- nothing routed to the INT1 pin
      Wire.endTransmission();
    } else {
      laundry::configureMotionInterrupt(lis3dhAddr, 5);
    }
  }
#endif

#if HEALTH_ENABLED
  // Restore per-cycle accumulators from RTC into the shared globals.
  cycleRmsSum = laundry::rtc.cycleRmsSum;
  cycleRmsCount = laundry::rtc.cycleRmsCount;
  cycleSpinPeak = laundry::rtc.cycleSpinPeak;
  bestBurstRms = laundry::rtc.bestBurstRms;
  burstsThisCycle = laundry::rtc.burstsThisCycle;
  haveBurstFeatures = laundry::rtc.haveBurstFeatures;
  burstCrest = laundry::rtc.burstCrest;
  burstKurtosis = laundry::rtc.burstKurtosis;
  burstHighBand = laundry::rtc.burstHighBand;
  burstCentroid = laundry::rtc.burstCentroid;

  // `health &&` matters more here than in loop(): this is the battery path, so a
  // needless 0.76 s burst capture is charge drawn on a wake the customer disabled
  // the feature to avoid.
  if (health && u.state == laundry::State::Running) {
    cycleRmsSum += u.rms;
    ++cycleRmsCount;
    if (u.rms > cycleSpinPeak) cycleSpinPeak = u.rms;
    healthMaybeCaptureBurst(u.rms, u.threshold);
  }
#endif

  awaitingPickup = laundry::rtc.awaitingPickup;
  nagCount = laundry::rtc.nagCount;
  lastNagMs = laundry::rtc.lastNagMs;
  lastCycleMinutes = 0;

  // --- decide whether this wake is worth a radio ---------------------------
  const bool heartbeatDue =
      (laundry::rtc.virtualMs - laundry::rtc.lastHeartbeatMs) >=
      (uint32_t)HEARTBEAT_HOURS * 3600u * 1000u;
  const bool nagDue =
      awaitingPickup && laundry::settings.nagIntervalMin > 0 &&
      (laundry::rtc.virtualMs - lastNagMs) >=
          (uint32_t)laundry::settings.nagIntervalMin * 60000u;
  // A freshly OTA'd image must be given the chance to prove itself. Without
  // this it can wake to a quiet machine, never try the radio, and be rolled
  // back on the next wake while being entirely healthy -- see otaPendingVerify().
#if OTA_ENABLED
  const bool proveNewImage = laundry::otaPendingVerify();
#else
  const bool proveNewImage = false;
#endif
  // From here on, the ring records again -- this is the part that differs
  // between wakes. One identity line first, so a ring full of nothing but
  // [power] lines still says which firmware and configuration produced them: a
  // unit that has run for weeks never cold-starts, so the full banner may have
  // scrolled out long ago.
  laundry::diagSetCapture(true);
  {
    const auto wc = esp_sleep_get_wakeup_cause();
    if (wc == ESP_SLEEP_WAKEUP_EXT1 || wc == ESP_SLEEP_WAKEUP_GPIO) {
      ++laundry::rtc.wakesMotion;
      ++laundry::rtc.sumMotion;   // hourly bucket, reset by the [hour] line
    } else if (wc == ESP_SLEEP_WAKEUP_TIMER) {
      ++laundry::rtc.wakesTimer;
      ++laundry::rtc.sumTimer;
    }
  }
  // INT1_SRC AT WAKE. 0x31 bit 6 (IA) says the interrupt generator actually
  // fired, and the low bits say on which axis and direction.
  //
  // Needed because 4101 of 4381 wakes on 3 Oct 2026 were motion wakes, about
  // one every four seconds -- which is close to the minimum possible wake-sleep
  // cycle, and the signature of an interrupt that re-asserts as soon as it is
  // cleared rather than one firing on real events. IA=0 on a motion wake would
  // prove the pin, not the sensor, is driving it.
  //
  // Reading it also RELEASES THE LATCH, which is harmless here: setup() already
  // did that through holdMotionInterrupt() before this point.
#if MOTION_WAKE_PIN >= 0
  const uint8_t int1src = laundry::readReg(lis3dhAddr, 0x31);
#else
  const uint8_t int1src = 0;
#endif
  laundry::dlogf("[wake] #%lu %s src%02X (m%lu/t%lu%s) fw %s mode %d %s thr %.3f quiet %us %s\n",
                 (unsigned long)laundry::rtc.wakeCount,
                 // What woke it. Absent until 28 Sep 2026, which meant a ring
                 // full of wakes could not say whether any of them came from
                 // the INT wire -- the one fact needed to tell a dead motion
                 // path from a working one.
                 laundry::wakeReasonName(), int1src,
                 (unsigned long)laundry::rtc.wakesMotion,
                 (unsigned long)laundry::rtc.wakesTimer,
                 // The flag that holds the sleep interval down at 15 s. If the
                 // timer count is running away, this says whether a stuck
                 // reminder is why.
                 laundry::rtc.awaitingPickup ? " PICKUP" : "",
                 FIRMWARE_VERSION, POWER_MODE,
                 laundry::settings.machineType == 1 ? "washer" : "dryer",
                 detector->effectiveThreshold(),
                 (unsigned)detector->config().quietConfirmSec,
                 (laundry::settings.ntfyEnabled && laundry::settings.ntfyTopic[0])
                     ? "ntfy"
                     : "NO-DELIVERY");

  // CHARGE TEMPERATURE. ENCLOSURE.md open item 1.
  //
  // This is a WARNING, not a guard, and the distinction is load-bearing: the
  // charger-disable on this Feather is a solder jumper with no GPIO, so firmware
  // can see the problem and cannot stop it. It is also a RELATIVE reading in raw
  // counts, because the LIS3DH's temperature channel has no factory trim -- see
  // thermal.h before trusting any number that comes out of here.
  //
  // Only meaningful while charging. A hot panel with the unit on battery is the
  // normal condition of a sensor bonded to a running dryer; a hot panel with USB
  // connected is the hazard. Unplugging clears the latch, which is also the
  // correct remedy.
  bool thermalAlarm = false;
  if (thermalCounts != INT16_MIN) {
    const int delta =
        laundry::thermalUpdate(thermalCounts, laundry::rtc.haveTempRef,
                               laundry::rtc.tempRefCounts);
    thermalDelta = delta;
    thermalDeltaValid = laundry::rtc.haveTempRef;
#if THERMAL_ALARM_ENABLED
    // Use observed charge-rate evidence, not cell voltage. A full unplugged
    // battery can remain above 4.15 V while a washer warms normally. This board
    // has no wired VBUS sense, so a full battery on USB at cold boot is
    // ambiguous until the gauge reports positive charge current.
    const laundry::ThermalAlarmTransition alarm =
        laundry::thermalAlarmTransition(laundry::rtc.onExternalPower,
                                        laundry::rtc.thermalAlarmed, delta);
    laundry::rtc.thermalAlarmed = alarm.alarmed;
    thermalAlarm = alarm.notify;
    if (alarm.notify) {
      laundry::dlogf("[thermal] WARNING: +%d counts over reference while on USB\n",
                    delta);
    } else if (alarm.cleared) {
      laundry::dlogln("[thermal] back within range");
    }
#else
    (void)delta;  // logged into the cycle record; no alarm. See config.h.
#endif
  }

  // A UNIT THAT CANNOT READ ITS OWN BATTERY MUST SAY SO.
  //
  // DW-02 ran flat and died in November without a single warning. The alert
  // logic was fine -- it was never evaluated, because the fuel gauge was
  // reporting 0.00 V, the plausibility check in configure/begin rejected it,
  // and batteryPercent() returned -1 for five days straight. Every hourly
  // record read "batt -1% -1mV" and nothing acted on it.
  //
  // Losing battery telemetry is not a cosmetic fault on a battery-powered
  // device: it removes the one warning that prevents a silent death. So it gets
  // its own alert, once, latched in NVS so a dead gauge cannot nag forever.
  //
  // Latched in NVS rather than RTC deliberately -- an RTC layout change would
  // reset the wake counters, and this needs to survive exactly the reboots that
  // a failing unit produces.
  bool gaugeDown = false;
#if BATTERY_MONITOR
  gaugeDown = !fuelGaugeOk;
#endif
  const bool gaugeWarned = prefs.getUChar("gaugewarn", 0) != 0;
  const bool reportGaugeDown = gaugeDown && !gaugeWarned;
  if (!gaugeDown && gaugeWarned) prefs.putUChar("gaugewarn", 0);  // recovered

  bool feedbackPollDue = false;
#if DATALOG_ENABLED && NTFY_ENABLED
  if (laundry::settings.ntfyEnabled && laundry::settings.ntfyTopic[0] &&
      laundry::settings.ntfyServer[0]) {
    // Bound radio use to one idle feedback poll per 15 minutes. The virtual
    // seconds counter is persisted in NVS as uint32_t; unsigned subtraction
    // remains correct across its 136-year wrap interval.
    const uint32_t nowSeconds =
        static_cast<uint32_t>(laundry::rtc.virtualMs / 1000ULL);
    const uint32_t lastPoll = prefs.getUInt("fb_poll", 0);
    feedbackPollDue = lastPoll == 0 || nowSeconds - lastPoll >= 900;
  }
#endif
  const bool mustReport = (u.event != laundry::Event::None) || heartbeatDue ||
                          nagDue || fresh || proveNewImage || thermalAlarm ||
                          reportGaugeDown || feedbackPollDue;

  // Take the battery reading BEFORE the radio, while the cell is at rest. See
  // sampleBatteryAtRest() for the alert this got wrong.
  sampleBatteryAtRest();

  if (mustReport && bringUpNetwork(15000)) {
#if DATALOG_ENABLED && NTFY_ENABLED
    pollNtfyFeedback();
    uint32_t pollStamp =
        static_cast<uint32_t>(laundry::rtc.virtualMs / 1000ULL);
    if (pollStamp == 0) pollStamp = 1;
    if (prefs.putUInt("fb_poll", pollStamp) == 0)
      laundry::dlogln("[ntfy] could not persist feedback poll time");
#endif
    // Sent before anything else in this block. If the pack is cooking on a
    // charger, that outranks a load being finished.
    if (reportGaugeDown && laundry::settings.alertHealth) {
      pushNotification(
          "Sensor cannot read its battery",
          "The fuel gauge has stopped responding, so this unit can no longer "
          "warn you before it goes flat. Charge it and check it.",
          "default", "warning");
      prefs.putUChar("gaugewarn", 1);
      laundry::dlogln("[power] WARNING: no battery telemetry -- alert sent");
    }

    if (thermalAlarm && laundry::settings.alertHealth) {
      pushNotification(
          "Unplug this sensor",
          "It is much warmer than usual while charging. Charging a battery on a "
          "hot appliance is a fire risk -- unplug it, or charge it away from "
          "the machine.",
          "urgent", "rotating_light");
    }
    // CONFIRM THE IMAGE HERE, NOT IN setup().
    //
    // setup() has a otaConfirmHealthy() call guarded on WiFi being up, and in
    // POWER_MODE 1 IT IS UNREACHABLE: setup() ends by calling batteryWake(),
    // which ends in deep sleep and never returns. So on a battery unit the
    // confirm never ran at all, and every image arriving by OTA would be
    // reverted on its next wake no matter how healthy it was.
    //
    // This is the right place: the radio is up, which is the actual health
    // criterion, and getting here means the accelerometer answered too.
#if OTA_ENABLED
    laundry::otaConfirmHealthy();
#endif

    if (fresh) publishDiscovery();

    if (u.event == laundry::Event::CycleStarted) {
      onCycleStarted();
    } else if (u.event == laundry::Event::CycleFinished) {
      onCycleFinished(u.cycleDurationSec, u.cyclePeakRms);
      ++laundry::rtc.cyclesCompleted;
    }

    if (nagDue) {
      // handleNag uses millis(); feed it the virtual clock instead.
      lastNagMs = laundry::rtc.virtualMs;
      if (++nagCount > laundry::settings.nagMaxRepeats) {
        awaitingPickup = false;
      } else {
        char body[128];
        snprintf(body, sizeof(body),
                 "Laundry has been sitting in the %s for %u minutes.",
                 laundry::settings.nodeName,
                 (unsigned)(nagCount * laundry::settings.nagIntervalMin));
        char nt[48];
        snprintf(nt, sizeof(nt), "Still in the %s", laundry::settings.nodeName);
        pushNotification(nt, body, "low", "bell");
      }
    }

    if (heartbeatDue || fresh) {
      mqttPublish(T_STATUS, laundry::stateName(u.state), true);
      if (!deviceAttested) mqttPublish(T_ATTEST, "unattested", true);
      publishBattery();
      laundry::rtc.lastHeartbeatMs = laundry::rtc.virtualMs;
    }

#if OTA_ENABLED
    // Give a retained OTA command a moment to arrive, then act on it. This is
    // the point in a battery unit's life where the radio is already up, so an
    // update costs almost nothing extra.
    for (int i = 0; i < 40 && mqtt.connected() && !otaPending.valid; ++i) {
      mqtt.loop();
      delay(10);
    }
    otaRunPendingIfAny();  // reboots on success
#endif

    tearDownNetwork();
  }

  // SOMEBODY IS AT THE MACHINE -- STOP NAGGING.
  //
  // Two ways to know, and the second is the one that actually works.
  //
  // The rms test alone almost never fired. Opening a dryer door is an IMPULSE:
  // large, and over in a couple of hundred milliseconds. While nagging, the unit
  // samples 750 ms every 15 seconds, so it catches roughly one twentieth of the
  // timeline and the door is long finished before the burst runs. The reading it
  // takes is of a quiet machine, which is true and useless.
  //
  // But the LIS3DH's interrupt DID see it. That comparator runs continuously in
  // hardware at about 0.16 g, and a door easily clears it -- the impulse is what
  // pulled the chip out of deep sleep in the first place. So the WAKE CAUSE
  // carries the information the sample cannot: waking on EXT1 while the machine
  // is finished and quiet means something happened at it.
  //
  // Note the asymmetry that makes this safe. A false clear costs one missed
  // reminder about laundry the customer probably just collected. A missed clear
  // means being nagged about a machine you are standing in front of, which is
  // the behaviour that makes people switch reminders off entirely.
  //
  // If neighbouring machines turn out to trigger it, the lever is INT1_THS in
  // configureMotionInterrupt() -- currently 5 counts, 32 mg each.
  // A DOOR IS AN IMPULSE THAT HAS ALREADY ENDED. A TUMBLE IS STILL GOING.
  //
  // That distinction is the whole rule, and it exists because of WRINKLE
  // CONTROL: many dryers tumble the drum for a minute every few minutes after a
  // cycle ends, to stop the load creasing. Clearing the reminder on any movement
  // meant those tumbles cancelled it -- on precisely the setting where the
  // reminder matters most, since wrinkle control is running because the laundry
  // is still sitting there.
  //
  // So: woken by the interrupt AND quiet now. The impulse was strong enough to
  // pull the chip out of deep sleep, and by the time the burst runs a second
  // later it is over. A tumble is above threshold when sampled, because it has
  // not finished.
  //
  // The old "u.rms > u.threshold" arm is gone rather than kept alongside: it
  // could only ever fire on sustained vibration, which is the tumble case it now
  // has to exclude. Detecting a door by catching it mid-swing in a 750 ms sample
  // every 15 seconds was never realistic anyway.
  //
  // Cycles themselves are safe from wrinkle control separately -- dryerPreset()
  // sets minCycleSec 300, so a one-to-three-minute tumble is never logged or
  // alerted as a cycle, while a 15-minute touch-up run still is.
  // BOTH WAKE CAUSES. power.h's wakeReasonName() has always mapped
  // ESP_SLEEP_WAKEUP_GPIO and ESP_SLEEP_WAKEUP_EXT1 to the same thing, because
  // which one a C6 reports for an RTC GPIO wake was not certain. Testing only
  // EXT1 here would make this rule silently unreachable on a chip that reports
  // the other, and "silently unreachable" is this project's signature failure.
  const auto cause = esp_sleep_get_wakeup_cause();
  const bool wokeOnMotion = (cause == ESP_SLEEP_WAKEUP_EXT1 ||
                             cause == ESP_SLEEP_WAKEUP_GPIO);

  if (awaitingPickup) {
    if (wokeOnMotion && u.rms <= u.threshold) {
      laundry::dlogln("[nag] cleared: motion wake, machine quiet");
      awaitingPickup = false;
      nagCount = 0;
    } else {
      // WHY IT DID NOT CLEAR. The reminder kept arriving after the laundry had
      // been collected, and with nothing logged there was no way to tell which
      // half of the condition failed:
      //
      //   woke=timer          the door never woke the unit at all -- the INT
      //                       threshold is too high, or the impulse does not
      //                       reach the sensor through the cabinet
      //   woke=motion, loud   it DID wake, but someone unloading registers as
      //                       sustained movement, and the "machine quiet" test
      //                       added to keep wrinkle-control tumbling from
      //                       cancelling the reminder rejects it too
      //
      // Those need opposite fixes, so this prints both numbers rather than
      // guessing. One load's worth of ring log settles it.
      laundry::dlogf("[nag] not cleared: woke=%s rms %.4f thr %.4f\n",
                     laundry::wakeReasonName(), u.rms, u.threshold);
    }
  }

  // --- persist everything back into RTC memory ----------------------------
  laundry::rtc.detector = detector->save();
  laundry::rtc.awaitingPickup = awaitingPickup;
  laundry::rtc.nagCount = nagCount;
  laundry::rtc.lastNagMs = lastNagMs;
#if HEALTH_ENABLED
  laundry::rtc.cycleRmsSum = cycleRmsSum;
  laundry::rtc.cycleRmsCount = cycleRmsCount;
  laundry::rtc.cycleSpinPeak = cycleSpinPeak;
  laundry::rtc.bestBurstRms = bestBurstRms;
  laundry::rtc.burstsThisCycle = burstsThisCycle;
  laundry::rtc.haveBurstFeatures = haveBurstFeatures;
  laundry::rtc.burstCrest = burstCrest;
  laundry::rtc.burstKurtosis = burstKurtosis;
  laundry::rtc.burstHighBand = burstHighBand;
  laundry::rtc.burstCentroid = burstCentroid;
#endif

  const uint32_t sleepSec = laundry::nextSleepSeconds(u.state);
  laundry::rtc.intendedSleepSec = sleepSec;
  laundry::sleepFor(sleepSec);  // does not return
}
#endif  // POWER_MODE == 1

// Returns -1 when there is no fuel gauge, so callers can tell "unknown" from
// "flat" -- refusing an update because we cannot read a battery we do not have
// would make mains-powered units unupdatable.
static int batteryPercent() {
#if POWER_MODE == 1 && BATTERY_MONITOR
  if (!fuelGaugeOk) return -1;
  const float p = fuelGauge.cellPercent();
  if (p < 0.0f) return 0;
  if (p > 100.0f) return 100;
  return (int)p;
#else
  return -1;
#endif
}

static bool externalPowerDetected() {
#if POWER_MODE == 1
  return laundry::rtc.onExternalPower;
#else
  return false;
#endif
}

static bool batteryGaugeReady() {
#if POWER_MODE == 1 && BATTERY_MONITOR
  return fuelGaugeOk;
#else
  return false;
#endif
}

#if OTA_ENABLED
// Applies a queued update. Runs only while the radio is already up and after any
// pending cycle notification has gone out, so an update can never delay or
// swallow the alert the customer actually cares about.
static void otaRunPendingIfAny() {
  if (!otaPending.valid) return;
  if (!deviceAttested) {
    laundry::dlogln("[ota] refusing update: device is not attested");
    otaPending.valid = false;
    return;
  }
  if (laundry::otaAlreadyApplied(prefs, otaPending.version)) {
    // Retained MQTT commands are delivered on every reconnect. Without this a
    // fleet-wide retained message would reflash every unit forever.
    otaPending.valid = false;
    return;
  }
  laundry::otaRecordApplied(prefs, otaPending.version);
  const laundry::OtaRequest req = otaPending;
  otaPending.valid = false;
  laundry::otaApply(req, batteryPercent());  // reboots on success
}
#endif

// ---------------------------------------------------------------------------
// Setup portal
// ---------------------------------------------------------------------------

// Runs the captive portal until the customer saves, or until we give up.
//
// Deliberately keeps sampling at 50 Hz the whole time, because the calibration
// readout on the page is the feature that makes this worth building -- the
// customer can start a load and watch the number move rather than guessing.
static void runPortal() {
  portal.begin();

  const uint32_t start = millis();
  // A hosted AP costs ~120 mA. On battery that is real money, so a portal that
  // nobody came to must not run forever.
  // Someone pressed the button, so they are standing at the machine -- give them
  // room to download a firmware file on their phone. An unconfigured unit that
  // nobody came to gets the shorter window so a warehouse shelf does not drain it.
  const uint32_t timeoutMs =
      laundry::settings.configured ? 20u * 60u * 1000u
                                   : ((POWER_MODE == 1) ? 10u * 60u * 1000u
                                                        : 60u * 60u * 1000u);

  uint32_t lastSample = micros();
  while (!portal.saved()) {
    portal.handle();

    if (micros() - lastSample >= SAMPLE_INTERVAL_US) {
      lastSample += SAMPLE_INTERVAL_US;
      sensors_event_t evt;
      lis.getEvent(&evt);
      const laundry::Update u = detector->addSample(
          evt.acceleration.x, evt.acceleration.y, evt.acceleration.z, millis());
      if (u.windowReady) {
        portal.updateLive(u.rms, u.threshold, u.state, u.quietSec);
      }
    }

    if (portal.testRequested_) {
      portal.testRequested_ = false;
      pushNotification("Laundry Sensor", "Test notification. Setup is working.",
                       "default", "white_check_mark");
    }

#if PIN_LED >= 0
    ledWrite((millis() % 800) < 400);  // fast blink = waiting for setup
#endif
    if (millis() - start > timeoutMs) {
      laundry::dlogln("[portal] timed out with nobody connected");
      break;
    }
    delay(2);
  }

  portal.end();
  if (portal.saved()) {
    laundry::dlogln("[portal] restarting with new settings");
    delay(400);
    ESP.restart();
  }
  // Timed out. If the device was already configured, resume normal operation
  // rather than sitting in a useless state -- a customer who wandered off mid
  // maintenance should come back to a working sensor.
  if (laundry::settings.configured) {
    laundry::dlogln("[portal] maintenance window closed, resuming");
    WiFi.mode(WIFI_STA);
  }
}

// ---------------------------------------------------------------------------
// Setup
// ---------------------------------------------------------------------------
void setup() {
  Serial.begin(115200);

  // The application stores Wi-Fi credentials in its own settings blob. Keep
  // Arduino Wi-Fi from persisting a second copy into the small, shared NVS
  // partition, which can fill with retained history and certificates.
  WiFi.persistent(false);

  // Silence the IDF's own I2C error spam. ESP_LOGE from the "i2c.master" tag
  // fires several times per failed transaction, and with a sensor absent the
  // presence probe produces a continuous stream of it -- which is how the
  // [accel] PRESENT/GONE lines got buried on 1 Nov 2026 while trying to find an
  // intermittent connection.
  //
  // Nothing is lost: every I2C fault this project has actually diagnosed was
  // found by checking return values in our own code, never by reading these.
  esp_log_level_set("i2c.master", ESP_LOG_NONE);

  // THE BANNER IS EASY TO LOSE, AND HOW EASY DEPENDS ON POWER_MODE.
  //
  // This chip has no UART bridge -- Serial is USB CDC on the die, so the host
  // only enumerates it once the firmware is already running. 300 ms is not
  // reliably enough, and anything printed before the host attaches is gone.
  //
  // In POWER_MODE 1 that was invisible: the device reboots every couple of
  // minutes, so a missed banner just means waiting for the next one. In mode 0
  // it boots ONCE and then runs quietly, so losing the banner means losing the
  // only report of whether WiFi joined and whether the web server started --
  // which is exactly what happened on 26 Sep 2026, and cost an evening.
  //
  // So: generous in mode 0, where the device boots once and two seconds costs
  // nothing. Short in mode 1, where two seconds of awake time on EVERY wake
  // would be a real fraction of the power budget.
#if POWER_MODE == 1
  delay(300);
#else
  delay(2000);
#endif

  // SERIAL ONLY UNTIL THE RING IS SET UP. diagBegin() and the capture decision
  // are a few lines below, so anything emitted through dlog* here is written to
  // the ring before anything has decided whether this wake should be recorded.
  Serial.println();
  Serial.println("=== Laundry Sensor " FIRMWARE_VERSION " ===");

#if PIN_LED >= 0
  pinMode(PIN_LED, OUTPUT);
  ledWrite(true);
#endif

  // BOOT button held at power-on = start over. The only recovery path a
  // customer has if they mistype a WiFi password, so it must not depend on
  // serial, MQTT, or anything else already working.
  // Before the first line of the banner, so nothing is lost. Keeps whatever
  // previous wakes left behind -- that history is the point.
  laundry::diagBegin();

  // The banner belongs in the ring on a COLD start -- it records which firmware
  // and configuration the run below was produced by -- just not on every wake.
  // Emitted here, after diagBegin(), so the capture decision a few lines down
  // governs it like everything else.
  if (esp_reset_reason() != ESP_RST_DEEPSLEEP) {
    laundry::diagPut("=== Laundry Sensor " FIRMWARE_VERSION " ===\n");
  }

  // HOURLY STATS OUT OF FLASH. Printed before anything else, because this is
  // the record that actually survives -- see the note at the write site.
  {
    Preferences hp;
    if (hp.begin("laundry", false)) {
      laundry::HourlyHistory history = {};
      bool persisted = false;
      if (laundry::loadHourlyHistory(hp, history, persisted) &&
        history.nextSlot > 0) {
        Serial.println("---- hourly history (oldest first) ----");
        const uint32_t slot = history.nextSlot;
        const uint32_t first =
            (slot > laundry::HOURLY_HISTORY_SLOTS)
                ? slot - laundry::HOURLY_HISTORY_SLOTS
                : 0;
        for (uint32_t i = first; i < slot; ++i) {
          const uint32_t index = i % laundry::HOURLY_HISTORY_SLOTS;
          if (history.validMask & (uint32_t(1) << index)) {
            const laundry::HourlySummary& hs = history.slots[index];
            Serial.printf("[hr %lu] +%lum motion %lu timer %lu peak %.3f "
                          "batt %d%% %dmV\n",
                          (unsigned long)i, (unsigned long)hs.minutes,
                          (unsigned long)hs.motion, (unsigned long)hs.timer,
                          hs.peakRms, hs.battPct, hs.mv);
          }
        }
        Serial.println("---- end of hourly history ----\n");
      }
      hp.end();
    }
  }

  // DUMP THE RETAINED RING TO SERIAL FIRST, BEFORE THIS BOOT OVERWRITES IT.
  //
  // The ring survives a reset, so after a USB flash it still holds the previous
  // wakes -- which is exactly the history worth having, and until now there was
  // no way to read it without the portal, which needs the BOOT button inside a
  // bonded case.
  //
  // Worse, looking cost you the evidence: a USB boot is not a deep-sleep wake,
  // so capture turns on and the 1261-byte banner lands in a 3072-byte buffer.
  // Connecting a cable to find out what happened destroyed a third of what
  // happened. Printed here, before the first banner line, so the cable becomes a
  // read route rather than a destructive one.
  //
  // Serial only, never back into the ring -- echoing it would consume the buffer
  // it is printing.
  if (esp_reset_reason() != ESP_RST_DEEPSLEEP) {
    char* hist = (char*)malloc(laundry::DIAG_SIZE + 1);
    if (hist) {
      const size_t n = laundry::diagRead(hist, laundry::DIAG_SIZE + 1);
      if (n > 0) {
        Serial.println("---- retained log from previous wakes ----");
        Serial.write((const uint8_t*)hist, n);
        Serial.println("---- end of retained log ----\n");
      }
      free(hist);
    }
  }

  // A deep-sleep wake re-runs this whole function and would re-emit the banner
  // verbatim. Suppress it in the ring; batteryWake() re-enables capture and
  // writes one compact summary line instead. A cold start keeps the full banner,
  // because that is the record of how the unit was configured.
  laundry::diagSetCapture(esp_reset_reason() != ESP_RST_DEEPSLEEP);

  pinMode(PIN_FACTORY_RESET, INPUT_PULLUP);
  bool wantPortal = false;
  bool wantFactoryReset = false;
  if (digitalRead(PIN_FACTORY_RESET) == LOW) {
    // Held at power-on. Time how long, because a brief press means "let me in to
    // change something" and a long hold means "throw everything away". Merging
    // those forced customers to destroy their WiFi settings just to install an
    // update, which is the bug this loop fixes.
    wantPortal = true;
    const uint32_t start = millis();
    Serial.print("[cfg] button held, keep holding for factory reset ");
    while (digitalRead(PIN_FACTORY_RESET) == LOW &&
           millis() - start < FACTORY_RESET_HOLD_MS + 500u) {
      if ((millis() - start) % 500 < 20) Serial.print(".");
#if PIN_LED >= 0
      ledWrite(((millis() - start) / 150) % 2 == 0);
#endif
      delay(10);
    }
    const uint32_t heldMs = millis() - start;
    laundry::dlogln();
    if (heldMs >= FACTORY_RESET_HOLD_MS) {
      wantFactoryReset = true;
      laundry::dlogf("[cfg] held %ums -> FACTORY RESET\n", (unsigned)heldMs);
    } else {
      laundry::dlogf("[cfg] held %ums -> maintenance mode, settings kept\n",
                    (unsigned)heldMs);
    }
  }

  prefs.begin("laundry", false);
  const bool had = laundry::settingsLoad(prefs);
  // Generate-on-first-boot and cache. Printed below so it can go on the label.
  laundry::apPassword(&prefs);
  if (wantFactoryReset) {
    laundry::settingsFactoryReset(prefs);
  }
  laundry::dlogf("[cfg] settings %s, configured=%s\n",
                had ? "loaded" : "defaulted",
                laundry::settings.configured ? "yes" : "no");
  buildTopics();
  laundry::dlogf("[cfg] device id %s\n", laundry::deviceId());

#if DATALOG_ENABLED
  dataLog.begin(&prefs);
  portal.setDataLog(&dataLog);
#endif

#if NETSERVER_ENABLED
  // Order matters. A factory reset means the device changed hands, so the old
  // certificate must go BEFORE webCert.begin() would otherwise load it -- the new
  // owner inheriting the previous owner's trusted certificate is exactly the
  // situation the trust-on-first-use model must not allow.
  if (wantFactoryReset) webCert.forget();
  webCert.begin(&prefs);
  netServer.setCert(&webCert);
  netServer.setPrefs(&prefs);
#if DATALOG_ENABLED
  netServer.setDataLog(&dataLog);
#endif
  // A brief button hold already means "let me in to change something". It now
  // also opens the on-network maintenance window, so a battery unit can be
  // reached over the LAN without the customer having to know it was asleep.
  if (wantPortal && !wantFactoryReset) netServer.openWindow(millis());
  portal.setCertFingerprint(webCert.fingerprint());
#endif

  deviceAttested = laundry::attest(prefs);
  laundry::dlogf("[prov] attestation: %s\n",
                deviceAttested ? "ok" : "NOT ATTESTED (updates disabled)");

#if ANTI_DOWNGRADE && OTA_ENABLED
  // If we have booted into an older build than this device has previously run,
  // someone installed a downgrade. Revert rather than keep running it -- the
  // whole point of an old signed image is that its known bugs are back.
  if (!laundry::versionFloorOk(prefs, FIRMWARE_VERSION)) {
    laundry::otaRollbackNow();  // does not return
  }
#endif
  laundry::dlogln();
  laundry::dlogln("  ---- PRINT THIS ON THE UNIT LABEL ----");
  // Same call portal.h uses to create the AP, so the label and the radio cannot
  // disagree. They once did: this printed "Laundry-Setup-" while the AP was
  // "drumwise-setup-".
  laundry::dlogf("   Setup network : %s\n", laundry::apName());
  laundry::dlogf("   Setup password: %s\n", laundry::apPassword(&prefs));
  laundry::dlogln("  --------------------------------------");
  laundry::dlogln();

  // Free the bus before claiming it. The LIS3DH runs on always-on power now, so
  // it does NOT reset when we do -- if the last reset landed mid-byte it is
  // still holding SDA low, and Wire.begin() cannot fix that. See i2cbus.h.
  {
    const laundry::I2cRecovery rec = laundry::i2cBusRecover(PIN_SDA, PIN_SCL);
    if (rec.wasStuck) {
      laundry::dlogf("[i2c] bus was held low; %u clocks, %s\n",
                    (unsigned)rec.pulses, rec.recovered ? "released" : "STILL STUCK");
    }
  }

  // RELEASE ANY PAD HOLDS LEFT BY DEEP SLEEP, FIRST.
  //
  // Deep sleep latches GPIO pad states so they survive with the digital domain
  // powered down -- power.h relies on that for the wake pin. The latch is NOT
  // cleared by a reset: it persists until software releases it, which means a
  // pin held low going into sleep stays low through every subsequent boot, and
  // digitalWrite() on it does nothing at all.
  //
  // That is the only explanation that fits DW-02 on 2 Nov 2026: the sensor was
  // found in mode 0, lost after a mode 1 build slept once, and STILL lost after
  // flashing mode 0 back. A mode-dependent fault would have cleared when the
  // mode did. A latched pad does not.
  //
  // Released per-pin: gpio_deep_sleep_hold_dis() does not exist on the C6, which
  // only offers the single-pin form.
#if defined(PIN_I2C_POWER)
  gpio_hold_dis((gpio_num_t)PIN_I2C_POWER);
#elif defined(NEOPIXEL_I2C_POWER)
  gpio_hold_dis((gpio_num_t)NEOPIXEL_I2C_POWER);
#elif defined(NEOPIXEL_POWER)
  gpio_hold_dis((gpio_num_t)NEOPIXEL_POWER);
#endif

  // POWER UP THE STEMMA QT RAIL BEFORE TOUCHING THE BUS.
  //
  // The Feather's 17 uA deep sleep comes from a second LDO that cuts power to
  // the STEMMA QT port and the NeoPixel (PARTS.md). That LDO is controlled by a
  // GPIO, and nothing in this firmware ever drove it.
  //
  // On a cold boot it comes up enabled, which is why a freshly flashed unit and
  // every POWER_MODE 0 build always worked. After a DEEP SLEEP WAKE nothing
  // re-enables it, so the accelerometer is unpowered: "no LIS3DH found", an I2C
  // scan with nothing on it, and every register reading 0xFF.
  //
  // Proven on 2 Nov 2026 by DW-02, which scanned 0x18 and 0x36 happily in mode
  // 0 and lost the sensor the moment it was flashed with mode 1. Two units, two
  // different suspected wiring faults, one missing line of code.
  //
  // The variant header names this pin differently across Adafruit boards, so
  // all three spellings are handled. If none is defined the rail is not
  // switched on this board and there is nothing to do.
#if defined(PIN_I2C_POWER)
#define QT_RAIL_PIN PIN_I2C_POWER
#elif defined(NEOPIXEL_I2C_POWER)
#define QT_RAIL_PIN NEOPIXEL_I2C_POWER
#elif defined(NEOPIXEL_POWER)
#define QT_RAIL_PIN NEOPIXEL_POWER
#endif

#ifdef QT_RAIL_PIN
  // RAIL OFF FIRST, THEN ON ONLY IF THE SENSOR NEEDS IT.
  //
  // QT_RAIL_ENABLE used to be a per-unit compile flag, and that is a trap: it
  // has to match the board in your hand. Set 0 and flash an UNMODDED unit and
  // its accelerometer is unpowered -- the exact fault that cost October, now
  // self-inflicted and one careless flash away.
  //
  // A unit with the red 3.3 V mod (PARTS.md board mod 2) does not need this
  // rail and should not pay ~1 mA to keep the NeoPixel energised. A unit
  // without it cannot work unless the rail is on. The device can tell which it
  // is: turn the rail off, look for the sensor, turn it on only if missing.
  //
  // Costs one extra I2C probe at boot and removes a whole class of mistake.
  pinMode(QT_RAIL_PIN, OUTPUT);
  digitalWrite(QT_RAIL_PIN, LOW);
  delay(10);
  Wire.begin(PIN_SDA, PIN_SCL);
  Wire.setClock(400000);
  const bool sensorWithoutRail = detectLis3dhAddress();
  if (!sensorWithoutRail) {
    digitalWrite(QT_RAIL_PIN, HIGH);
    delay(10);
  }
  laundry::dlogf("[i2c] QT rail %s on GPIO%d (sensor %s it)\n",
                 sensorWithoutRail ? "OFF" : "ON", QT_RAIL_PIN,
                 sensorWithoutRail ? "does not need" : "REQUIRES");
#else
  laundry::dlogln("[i2c] no QT power-rail pin defined by this variant");
#endif

  Wire.begin(PIN_SDA, PIN_SCL);
  Wire.setClock(400000);

  // I2C BUS SCAN -- is anything on this bus at all?
  //
  // The decisive question when the accelerometer reads 0xFF on every register:
  // is the BUS broken, or just the sensor? The MAX17048 fuel gauge sits at 0x36
  // on the same two wires but ON THE FEATHER ITSELF, not out on the QT cable.
  //
  //   0x36 present, no LIS3DH WHO_AM_I -> bus and pull-ups fine; the fault is
  //                                       the breakout, cable, or 3.3 V feed
  //   nothing at all             ->  SDA/SCL or the pull-ups; a wiring fault on
  //                                  the bus rather than on the device
  //
  // Those need completely different investigations, and until now nothing in
  // the firmware distinguished them.
#if I2C_SCAN_AT_BOOT
  {
    int found = 0;
    Serial.print("[i2c] scan:");
    for (uint8_t a = 0x08; a < 0x78; ++a) {
      Wire.beginTransmission(a);
      if (Wire.endTransmission() == 0) {
        Serial.printf(" 0x%02X", a);
        ++found;
      }
    }
    if (!found) Serial.print(" NOTHING FOUND");
    Serial.printf("   (expect 0x18 or 0x19 accel, 0x36 fuel gauge)\n");
  }
#else
  laundry::dlogln("[i2c] boot scan skipped (I2C_SCAN_AT_BOOT 0)");
#endif

  const bool addressDetected = detectLis3dhAddress();
  if (addressDetected) {
    laundry::dlogf("[accel] WHO_AM_I 0x33 at I2C address 0x%02X\n",
                   lis3dhAddr);
    if (lis3dhAddr != LIS3DH_ADDR) {
      laundry::dlogf(
          "[accel] WARNING: using non-default address 0x%02X "
          "(configured default 0x%02X); check SDO strap, it may be floating\n",
          lis3dhAddr, LIS3DH_ADDR);
    }
  } else {
    laundry::dlogln(
        "[accel] probe found no LIS3DH WHO_AM_I (0x33) at 0x18 or 0x19");
  }
  bool lisStarted = lis.begin(lis3dhAddr);
  if (!lisStarted) {
    const uint8_t other = (lis3dhAddr == 0x18) ? 0x19 : 0x18;
    if (laundry::readReg(other, 0x0F) == 0x33) {
      lis3dhAddr = other;
      laundry::dlogf(
          "[accel] alternate address 0x%02X answered WHO_AM_I after begin "
          "failed; switching to it\n", lis3dhAddr);
      if (lis3dhAddr != LIS3DH_ADDR) {
        laundry::dlogf(
            "[accel] WARNING: using non-default address 0x%02X "
            "(configured default 0x%02X); check SDO strap, it may be floating\n",
            lis3dhAddr, LIS3DH_ADDR);
      }
      lisStarted = lis.begin(lis3dhAddr);
    }
  }
  if (!lisStarted) {
    accelMissing = true;
    laundry::dlogf("FATAL: no LIS3DH found at I2C address 0x%02X\n", lis3dhAddr);
    laundry::dlogln("Check wiring, then try the other address (0x18 / 0x19).");
    // Keep the 1.19.1 secondary-address diagnosis: if the probe and begin saw
    // different bus states, report which address answered instead of hiding it.
    const uint8_t other = (lis3dhAddr == 0x18) ? 0x19 : 0x18;
    if (laundry::readReg(other, 0x0F) == 0x33) {
      laundry::dlogf(
          "[accel] alternate address 0x%02X answers WHO_AM_I 0x33; "
          "check the SDO/address strap for an intermittent connection\n",
          other);
    }

    // SLEEP AND RETRY. DO NOT SPIN.
    //
    // This used to be `while (true) { blink; }` -- an infinite busy-loop with an
    // LED at 50% duty, on a device whose entire design budget is 17 uA. That is
    // 15-25 mA continuous, and it is what flattened DW-01's 2000 mAh pack twice
    // and produced a measured average draw of ~15 mA that was blamed on leaky
    // rails for a fortnight.
    //
    // Worse, it is silent in every channel that matters: no hourly record, no
    // sleep, no report. The gaps in the NVS history (hr 332-369, then the last
    // 20 hours before 1 Nov 2026) are not missing writes -- they are the hours
    // this loop was running.
    //
    // A missing sensor is not fatal. It is usually INTERMITTENT -- on this unit
    // the accelerometer is fed by a hand-soldered conductor from the always-on
    // 3.3 V mod, and it has come and gone. The right response is to say so, let
    // the battery survive, and try again shortly. A unit that recovers by itself
    // after a bad contact settles is worth far more than one that blinks until
    // it dies.
    //
    // Retry interval kept short relative to the idle interval: a sensor that
    // comes back should be noticed in minutes, not a quarter of an hour.
#if POWER_MODE == 1
    laundry::dlogln("[accel] sleeping 60s and retrying -- NOT spinning");
    Serial.flush();
    esp_sleep_enable_timer_wakeup(60ULL * 1000000ULL);
    esp_deep_sleep_start();
#else
    // Mains: no battery to protect, but still do not busy-wait. loop() can run
    // and the LAN server stays reachable, which is how anyone would diagnose it.
    laundry::dlogln("[accel] continuing without the sensor -- no detection "
                    "possible, LAN server still reachable");
#endif
  }
#if HEALTH_ENABLED || (NETSERVER_ENABLED && POWER_MODE == 0)
  burstCapture.setAddr(lis3dhAddr);
#endif
  if (!accelMissing) {
    lis.setRange(LIS3DH_RANGE_4_G);
    lis.setDataRate(LIS3DH_DATARATE_50_HZ);
    // begin() returning true is not proof the part works -- a NACKing bus has
    // passed begin() before (see DEVNOTES). WHO_AM_I == 0x33 is the physical
    // confirmation, so "ready" only prints when the sensor is genuinely there.
    if (laundry::readReg(lis3dhAddr, 0x0F) == 0x33) {
      laundry::dlogln("[accel] LIS3DH ready, +/-4g @ 50Hz (WHO_AM_I 0x33)");
    } else {
      laundry::dlogf("[accel] begin() returned ok but WHO_AM_I != 0x33 at "
                     "0x%02X -- treating the sensor as absent\n", lis3dhAddr);
      accelMissing = true;
#if POWER_MODE == 1
      laundry::dlogln("[accel] sleeping 60s and retrying -- NOT spinning");
      Serial.flush();
      esp_sleep_enable_timer_wakeup(60ULL * 1000000ULL);
      esp_deep_sleep_start();
#endif
    }
  }

  // Temperature channel on. Must come AFTER lis.begin(), which rewrites the
  // control registers, and it costs nothing at runtime -- the ADC is already
  // powered for the accelerometer. The chip is bonded to the mounting wall, so
  // it measures the surface the cell actually sits against, which is the one
  // that matters. Relative counts only; see thermal.h.
  laundry::thermalBegin(lis3dhAddr);

  // PRINT THE RAW COUNT ONCE, AT BOOT.
  //
  // Without this the temperature feature is unfalsifiable. It only ever speaks
  // up when it alarms, so silence means either "all is well" or "the channel
  // returns nothing and always will" -- and the first boot after flashing it
  // proved exactly nothing, which is what prompted this line.
  //
  // What to expect: a small positive number that drifts a few counts between
  // boots and rises when you warm the case with a hand. INT16_MIN means the bus
  // read failed. A dead-constant value across a real temperature change means
  // ADC_EN or TEMP_EN did not stick.
  //
  // READ ONCE PER WAKE AND SHARE IT. The read now costs ~100 ms (four samples
  // spaced over a conversion period each), and more importantly every call to
  // thermalUpdate() is allowed to walk the reference down by a count -- so
  // calling it from the boot line, the alarm check and the cycle record would
  // let the floor fall three times as fast as intended.
  int8_t thermalHi = 0;
  thermalCounts = laundry::thermalReadCounts(lis3dhAddr, &thermalHi);
  if (thermalCounts == INT16_MIN) {
    laundry::dlogln("[thermal] channel NOT responding -- warnings disabled");
  } else {
    // DIAGNOSTIC, while this channel is still unproven.
    //
    // A blow-dryer test on 27 Sep 2026 moved the averaged count by nothing at
    // all, so the question is no longer "what is the temperature" but "is this
    // register connected to anything". Printing the config read-back next to
    // both candidate interpretations answers it in one boot:
    //
    //   cfg   must read C0. Anything else means the enable did not stick, and
    //         every number to its right is stale register content.
    //   ctrl4 bit 7 is BDU. The low bits are the range lis.setRange() wrote --
    //         if those are gone, the read-modify-write clobbered them.
    //   hi    OUT_ADC3_H alone, signed, which is where the datasheet puts the
    //         8-bit temperature. If THIS moves with heat and the averaged count
    //         does not, the >>6 treatment is the bug.
    laundry::dlogf(
        "[thermal] channel ok, %d counts (relative, not degrees)"
        "  [cfg=%02X ctrl4=%02X hi=%d]\n",
        (int)thermalCounts,
        laundry::thermalReadReg(lis3dhAddr, laundry::LIS3DH_TEMP_CFG_REG),
        laundry::thermalReadReg(lis3dhAddr, laundry::LIS3DH_CTRL_REG4),
        (int)thermalHi);
  }

#if POWER_MODE == 0
  if (sht40.begin()) {
    setAmbientReading(true, sht40.reading());
    laundry::dlogf("[sht40] ready: %.2f C, %.2f %%RH\n",
                   ambientReading.tempCentiC / 100.0,
                   ambientReading.humidityCentiPct / 100.0);
  } else {
    setAmbientReading(false, ambientReading);
    laundry::dlogln("[sht40] no CRC-valid measurement at startup");
  }
  lastAmbientSampleMs = millis();
#endif

#if POWER_MODE == 1 && BATTERY_MONITOR
  // BROUGHT UP HERE WITH THE OTHER I2C DEVICE, AND THAT POSITION MATTERS.
  //
  // This used to sit several hundred lines below, after the portal block. But
  // the portal is handed a battery percentage on the way in:
  //
  //     portal.setBatteryPct(batteryPercent());
  //
  // and batteryPercent() opens with `if (!fuelGaugeOk) return -1;`. With the
  // gauge not yet begun, fuelGaugeOk was still false, so the setup page showed
  // battery as unknown on EVERY unit, EVERY time -- and the init it was waiting
  // for could not run, because runPortal() only returns on timeout.
  //
  // Found 18 Sep 2026 on DW-01's bench build: a cell was connected and the
  // banner said nothing about the gauge at all, which is what exposed it.
  //
  // Keep it next to lis.begin(). Both are I2C devices behind the same Wire,
  // and anything that reads either of them must come after both.
  //
  // THE I2C NACK ERRORS PRINTED BY THE NEXT LINE ARE CORRECT. DO NOT CHASE THEM.
  //
  //   E i2c.master: I2C transaction unexpected nack detected
  //   E i2c.master: s_i2c_synchronous_transaction(945): I2C transaction failed
  //   E i2c.master: i2c_master_multi_buffer_transmit(1207): I2C transaction failed
  //   E [esp32-hal-i2c-ng.c:265] i2cWrite(): ESP_ERR_INVALID_STATE
  //
  // begin() calls reset(), which writes the POR command 0x5400. The MAX17048
  // resets before it can ACK, so the transfer is SUPPOSED to NACK -- Adafruit's
  // own reset() returns false if that write succeeds. ESP-IDF logs it at error
  // level regardless, because the driver cannot know the caller wanted it.
  //
  // Four red lines on every boot of every unit, all expected. The line that
  // actually reports the verdict is the printf below.
  // RETRIED, because begin() writes and the first write reliably NACKs.
  //
  // Every boot log on this hardware shows the same three lines between the
  // accelerometer coming up and the gauge reporting ready:
  //
  //     E i2c.master: I2C transaction unexpected nack detected
  //     i2cWrite(): i2c_master_transmit failed: ESP_ERR_INVALID_STATE
  //
  // It has always recovered, and the readings that follow are plausible, so it
  // was written off as noise. That is exactly the reasoning that hid the BDU
  // fault for an evening, and it matters more now: the charge-temperature alarm
  // gates on fuelGauge.cellVoltage(), so a half-initialised gauge is no longer
  // only a cosmetic problem.
  //
  // The MAX17048 NACKs while it finishes its own power-on reset. A short pause
  // and one retry costs 20 ms on a boot and turns "it seems to work anyway" into
  // something the log can actually assert.
  fuelGaugeOk = fuelGauge.begin(&Wire);
  if (!fuelGaugeOk) {
    delay(20);
    fuelGaugeOk = fuelGauge.begin(&Wire);
    if (fuelGaugeOk) laundry::dlogln("[power] fuel gauge needed a retry");
  }
  // Prove it is actually answering rather than merely having returned true.
  // A voltage outside 2.5-4.5 V is not a cell this board can be connected to.
  if (fuelGaugeOk) {
    float v = fuelGauge.cellVoltage();
    if (!(v > 2.5f && v < 4.5f)) {
      laundry::dlogf(
          "[power] fuel gauge VCELL read %.2fV; retrying after 250ms\n", v);
      delay(250);
      v = fuelGauge.cellVoltage();
      if (!(v > 2.5f && v < 4.5f)) {
        laundry::dlogf(
            "[power] fuel gauge VCELL still invalid: %.2fV "
            "(IC version 0x%04X)\n",
            v, (unsigned)fuelGauge.getICversion());
        fuelGaugeOk = false;
      } else {
        laundry::dlogf("[power] fuel gauge voltage recovered: %.2fV\n", v);
      }
    }
  }
  laundry::dlogf("[power] fuel gauge %s\n",
                fuelGaugeOk ? "ready"
                            : "not ready (check I2C 0x36 / battery connection)");
#endif

  // Detection config: start from the machine preset, apply any overrides.
  laundry::Config cfg = (laundry::settings.machineType == 1)
                            ? laundry::washerPreset()
                            : laundry::dryerPreset();
  // POWER MODE IN THE BANNER, because it is a compile-time switch that changes
  // the device completely and is invisible from outside.
  laundry::dlogf("[cfg] power mode %d (%s)\n", POWER_MODE,
                 POWER_MODE == 1 ? "battery, deep sleep"
                                 : "mains, continuous");
  laundry::dlogf("[cfg] %s preset\n",
                laundry::settings.machineType == 1 ? "washer" : "dryer");

  // CAN THIS UNIT REACH ANYONE? The banner never said, and on 27 Sep 2026 that
  // cost two complete dryer cycles.
  //
  // DW-01 was bonded, mounted, and run for a full day with mqttHost empty and no
  // confirmation that an ntfy topic existed. It detected, it logged, and it told
  // nobody -- and because a bonded unit in POWER_MODE 1 has no serial, no LAN
  // server and no button for the portal, there was no way to find out which half
  // had failed.
  //
  // Every other precondition is printed here: the preset, the threshold, the
  // quiet window, the INT wire, the battery. The one that decides whether the
  // device can perform its entire purpose was the one left unsaid.
  //
  // This is the LAST CHECK BEFORE A CASE IS SEALED. Read it before epoxy.
  {
    const bool ntfy = laundry::settings.ntfyEnabled &&
                      laundry::settings.ntfyTopic[0] != 0;
    const bool mq = laundry::settings.mqttEnabled &&
                    laundry::settings.mqttHost[0] != 0;
    if (!ntfy && !mq) {
      laundry::dlogln("[alert] *** NO DELIVERY CHANNEL CONFIGURED ***");
      laundry::dlogln("[alert] no ntfy topic and no MQTT broker -- this unit");
      laundry::dlogln("[alert] will detect and log cycles and NOTIFY NOBODY.");
      laundry::dlogln("[alert] Fix in the portal BEFORE bonding the case.");
    } else {
      laundry::dlogf("[alert] delivery: %s%s%s\n", ntfy ? "ntfy" : "",
                    (ntfy && mq) ? " + " : "", mq ? "mqtt" : "");
    }
    // The channels exist but every alert is switched off -- also silent, and a
    // different mistake, so it gets its own line rather than being folded in.
    if ((ntfy || mq) && !laundry::settings.alertCycleDone &&
        !laundry::settings.alertReminders &&
        !laundry::settings.alertHealth) {
      laundry::dlogln("[alert] WARNING: all alert types are switched off");
    }
  }
  if (laundry::settings.runThreshold > 0.0f) {
    cfg.runThreshold = laundry::settings.runThreshold;
  }
  // startConfirmSec was declared in Settings, persisted, and never read -- the one
  // detector knob of the three that was not applied. A struct field that looks
  // like a runtime setting and does nothing is worse than no field: it invites
  // someone to "change" behaviour by setting it.
  //
  // Kept rather than deleted because Settings is persisted as a struct blob and
  // settingsLoad() rejects any layout whose SETTINGS_VERSION differs -- removing a
  // field would bump the version and send every already-configured unit back
  // through setup, losing its WiFi credentials. That is a real cost to pay for
  // tidiness. Wiring it up costs nothing and makes the declaration true.
  //
  // 0 means "unset, use the duty-profile default", exactly as for the two above.
  if (laundry::settings.startConfirmSec > 0) {
    cfg.startConfirmSec = laundry::settings.startConfirmSec;
  }
  if (laundry::settings.quietSeconds > 0) {
    cfg.quietConfirmSec = laundry::settings.quietSeconds;
  }
#if POWER_MODE == 1
  // On battery a single long window must not be able to confirm a start on its
  // own -- see Config::maxStartCreditSec. Capping the credit at the running
  // interval forces corroboration across several consecutive wakes.
  // effectiveRunningInterval(), which selects the runtime duty-profile value.
  //
  // The runtime profile selects the interval the device actually uses, including
  // on a unit switched from home to commercial after flashing.
  cfg.maxStartCreditSec = laundry::effectiveRunningInterval();
#endif
  laundry::dlogf("[cfg] threshold %.3f m/s^2, quiet window %lus\n",
                cfg.runThreshold, (unsigned long)cfg.quietConfirmSec);
  detector = new laundry::Detector(cfg);

  // Three ways in: never configured, just factory reset, or the customer asked
  // for maintenance. The last one keeps every setting and simply offers the page
  // again -- which is how firmware gets installed without a reconfiguration.
  if (!laundry::settings.configured || wantPortal) {
    portal.setMaintenance(laundry::settings.configured);
    portal.setBatteryPct(batteryPercent());
    portal.setPowerStatus(externalPowerDetected(), batteryGaugeReady());
    portal.setAttested(deviceAttested);
    runPortal();
    // runPortal() only returns if it timed out. Sleep and offer setup again
    // later rather than sitting there with the radio on.
    laundry::dlogln("[cfg] still unconfigured");
#if POWER_MODE == 1
    laundry::rtc.intendedSleepSec = 300;
    laundry::sleepFor(300);
#endif
  }

#if HEALTH_ENABLED
  // settings.healthEnabled was seeded from HEALTH_ENABLED and then never read
  // anywhere, because HEALTH_ENABLED is a compile-time #if everywhere it matters.
  // A runtime bool obviously cannot switch ON code that was not compiled -- but it
  // can switch it OFF, and that is a real thing to want: a customer whose machine
  // produces findings they do not care about, or a unit being characterised where
  // the trending would just be noise.
  //
  // Wired here because every downstream path already begins `if (!health) return;`,
  // so a null pointer suppresses the monitor, its persistence and its findings.
  //
  // THAT IS NOT THE SAME AS "disables the feature completely", which is what this
  // comment used to claim and was wrong about. The null check stops the CONSUMERS.
  // The PRODUCERS -- the per-cycle accumulators and healthMaybeCaptureBurst() --
  // sat inside `#if HEALTH_ENABLED` and ran regardless, so a customer who turned
  // health monitoring off still paid for up to 2.3 s of blocking burst capture per
  // cycle and simply had the result thrown away.
  //
  // Both are now guarded on `health` as well. The lesson is narrower than "check
  // your nulls": a runtime OFF switch has to reach the work, not just the output,
  // and on a battery device the work is the part that costs anything.
  if (laundry::settings.healthEnabled) {
    laundry::HealthConfig hcfg;
    hcfg.warmupCycles = HEALTH_WARMUP_CYCLES;
    health = new laundry::HealthMonitor(hcfg,
                                       laundry::settings.machineType != 1);
    healthResetCycle();
#if HEALTH_PERSIST
    healthLoad();
#endif
#if BURST_SAMPLES > 0
    laundry::dlogf("[health] enabled, %u-sample bursts at %.0f Hz\n",
                  (unsigned)BURST_SAMPLES, laundry::BURST_SAMPLE_RATE_HZ);
#else
    laundry::dlogln("[health] enabled, duration and level trending only");
#endif
  } else {
    // Say so. A silently absent feature that was compiled in is a support call.
    laundry::dlogln("[health] compiled in but DISABLED by settings.healthEnabled");
  }
#endif

#if POWER_MODE == 1
// Fuel gauge init used to be here. Moved up next to lis.begin() so the portal
// can actually report a battery percentage -- see the note there.
#if PIN_IDENTIFY_MODE
  // TEMPORARY DIAGNOSTIC -- drives MOTION_WAKE_PIN high and stops.
  //
  // Silkscreen, datasheet and the board variant header have now disagreed with
  // each other twice on this board, and each time the cost was a day. So stop
  // reading documentation and make the hardware answer: this drives the pin the
  // firmware actually uses, so whichever header pin measures 3.3 V IS that GPIO.
  //
  // Probe pins against GND with the board powered. Set PIN_IDENTIFY_MODE back to
  // 0 when done -- this never sleeps and never runs the detector.
  // Drive LOW, not HIGH. Driving high is a weak test: unconfigured ESP32 pins
  // float high anyway, so several read 3.3 V and you cannot tell which one you
  // are actually driving. Nothing floats to 0 V, so a pin sitting at zero is
  // being held there -- and that is unambiguous.
  pinMode(MOTION_WAKE_PIN, OUTPUT);
  digitalWrite(MOTION_WAKE_PIN, LOW);
  laundry::dlogln();
  laundry::dlogln("  ================= PIN IDENTIFY MODE =================");
  laundry::dlogf("   Driving GPIO%d LOW. Probe the header against GND;\n",
                MOTION_WAKE_PIN);
  laundry::dlogln("   the ONE pin reading 0 V is that GPIO. Floating pins");
  laundry::dlogln("   read high, so ignore anything near 3.3 V.");
  laundry::dlogln("   Set PIN_IDENTIFY_MODE 0 in config.h when finished.");
  laundry::dlogln("  =====================================================");
  laundry::dlogln();
  for (;;) {
    digitalWrite(MOTION_WAKE_PIN, LOW);  // hold it, do not sleep
    delay(1000);
  }
#endif

#if MOTION_WAKE_HOLD
  // TEMPORARY DIAGNOSTIC -- asserts the accelerometer interrupt and halts, so
  // both ends of the INT wire can be measured with a meter. Set back to 0 after.
  pinMode(MOTION_WAKE_PIN, INPUT_PULLDOWN);
  laundry::holdMotionInterrupt(lis3dhAddr);
  delay(100);
  laundry::dlogln();
  laundry::dlogln("  ============== MOTION WAKE HOLD MODE ==============");
  laundry::dlogln("   Interrupt is asserted and will stay asserted.");
  laundry::dlogln("   Measure DC volts to GND at BOTH of these:");
  laundry::dlogln("     1. the LIS3DH  INT  pad   (sensor end)");
  laundry::dlogf("     2. the Feather A0 pin     (GPIO%d, board end)\n",
                MOTION_WAKE_PIN);
  laundry::dlogln("   Set MOTION_WAKE_HOLD 0 in config.h when finished.");
  laundry::dlogln("  ===================================================");
  laundry::dlogln();
  for (;;) {
    laundry::dlogf("[hold] INT1_SRC=0x%02X (IA=%d)  GPIO%d reads %s\n",
                  laundry::readReg(lis3dhAddr, 0x31),
                  (laundry::readReg(lis3dhAddr, 0x31) & 0x40) ? 1 : 0,
                  MOTION_WAKE_PIN,
                  digitalRead(MOTION_WAKE_PIN) ? "HIGH" : "low");
    delay(2000);
  }
#endif

#if MOTION_WAKE_WATCH
  // TEMPORARY DIAGNOSTIC -- see MOTION_WAKE_WATCH in config.h. Real motion
  // config, then poll forever so the unit can be shaken by hand and watched.
  pinMode(MOTION_WAKE_PIN, INPUT_PULLDOWN);
  laundry::configureMotionInterrupt(lis3dhAddr, 5);
  laundry::dlogln();
  laundry::dlogln("  ============== MOTION WAKE WATCH MODE ==============");
  laundry::dlogln("   Pick the unit up and shake it.");
  laundry::dlogln("   IA=1 or pin HIGH means the interrupt fired.");
  laundry::dlogln("   Nothing changing means it is not detecting motion at all.");
  laundry::dlogln("   Set MOTION_WAKE_WATCH 0 in config.h when finished.");
  laundry::dlogln("  ====================================================");
  laundry::dlogln();
  {
    uint32_t fired = 0;
    for (uint32_t i = 0;; ++i) {
      const uint8_t src = laundry::readReg(lis3dhAddr, 0x31);
      const bool pin = digitalRead(MOTION_WAKE_PIN) == HIGH;
      if ((src & 0x40) || pin) ++fired;
      laundry::dlogf("[watch] %4lu  INT1_SRC=0x%02X IA=%d  pin=%-4s  fired %lu\n",
                    (unsigned long)i, src, (src & 0x40) ? 1 : 0,
                    pin ? "HIGH" : "low", (unsigned long)fired);
      // Reading INT1_SRC above already released the latch, so each line is a
      // fresh verdict rather than the same stuck level reported forever.
      delay(250);
    }
  }
#endif

#if MOTION_WAKE_PIN >= 0
  // PULLDOWN, not plain INPUT. With wake-on-HIGH configured, a floating pin
  // drifts high and wakes the chip constantly. The pulldown makes a missing wire
  // read LOW and therefore harmless.
  pinMode(MOTION_WAKE_PIN, INPUT_PULLDOWN);
  laundry::configureMotionInterrupt(lis3dhAddr, 5);  // ~0.16g at +/-4g

  if (!laundry::rtc.motionWireChecked) {
    laundry::rtc.motionWirePresent =
        laundry::detectMotionWire(lis3dhAddr, MOTION_WAKE_PIN);
    laundry::rtc.motionWireChecked = true;
  }
  if (laundry::rtc.motionWirePresent) {
    laundry::dlogf("[power] motion wake active on GPIO%d (INT wire detected)\n",
                  MOTION_WAKE_PIN);
    laundry::dlogln("[power] expect roughly 2-3 years on a 2000mAh pack");
  } else {
    laundry::dlogf("[power] no INT wire on GPIO%d -- timer polling only\n",
                  MOTION_WAKE_PIN);
    laundry::dlogln("[power] this works fine; expect ~5 months on a 2000mAh pack.");
    laundry::dlogln("[power] solder LIS3DH INT to that pin for ~2-3 years instead.");
  }
#endif
  WiFi.setHostname((String("laundry-") + laundry::deviceId()).c_str());
  // Everything happens here; batteryWake() ends in deep sleep and never
  // returns, so loop() is effectively dead code in this mode.
  batteryWake();
  return;
#endif

  // MODE 0 NEEDS THE SAME CORRECTION, and for the same reason.
  //
  // The motion-interrupt setup above runs in both power modes, so a mains unit
  // also spent its entire life sampling 8-bit, 10 Hz, high-pass-filtered data.
  // Its "idle RMS" of 0.038 was quantisation noise on a filtered signal, not a
  // measurement -- which is why the two modes' numbers could never be
  // reconciled. Here there is no sleep to return to, so this is set once.
  laundry::configureForSampling(lis3dhAddr);

  const bool modeStarted = WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);  // keeps MQTT responsive; irrelevant on USB power
  WiFi.setHostname((String("laundry-") + laundry::deviceId()).c_str());
  const auto beginStatus =
      WiFi.begin(laundry::settings.wifiSsid, laundry::settings.wifiPass);
  Serial.print("[wifi] connecting");
  for (int i = 0; i < 80 && WiFi.status() != WL_CONNECTED; ++i) {
    delay(250);
    Serial.print(".");
  }
  laundry::dlogln();
  if (WiFi.status() == WL_CONNECTED) {
    // One line, and through dlogf: the progress dots above stay on Serial only
    // (they are noise in a 3 KB ring), but the RESULT has to be in the buffer --
    // "did it get an address, and on which AP" is the first question asked of a
    // unit that has gone quiet.
    laundry::dlogf("[wifi] ip %s, rssi %d dBm, bssid %s ch %d\n",
                   WiFi.localIP().toString().c_str(), WiFi.RSSI(),
                   WiFi.BSSIDstr().c_str(), WiFi.channel());
#if DATALOG_ENABLED
    // Records are far more useful with wall-clock time. One SNTP request, and if
    // it fails the log falls back to uptime rather than refusing to record.
    configTime(0, 0, "pool.ntp.org", "time.nist.gov");
#endif
  } else {
    laundry::dlogf(
        "[wifi] not connected (status %d, mode %s, begin %d), will retry in "
        "background\n",
        static_cast<int>(WiFi.status()), modeStarted ? "ok" : "failed",
        static_cast<int>(beginStatus));
  }

#if MQTT_ENABLED
  mqtt.setServer(laundry::settings.mqttHost, laundry::settings.mqttPort);
  mqtt.setBufferSize(1024);  // discovery payloads exceed the 256B default
  mqtt.setCallback(onMqttMessage);
  ensureMqtt();
#endif

#if OTA_ENABLED
  // Confirm the image only now, having proved the accelerometer answered and
  // the network came up. Calling this at the top of setup() would make rollback
  // decorative -- a build that crashes after this point would still be kept.
  laundry::dlogf("[ota] running from slot %s\n", laundry::otaRunningSlot());
  if (WiFi.status() == WL_CONNECTED) laundry::otaConfirmHealthy();
#endif

#if CALIBRATION_MODE
  laundry::dlogln();
  laundry::dlogln("--- CALIBRATION MODE ---");
  laundry::dlogln("millis,rms,threshold,noise_floor,state");
#endif

  lastSampleUs = micros();
}

#if DATALOG_ENABLED
// Append one record and, if a broker is configured, publish the same numbers so a
// site you own collects them without anyone visiting.
static void logCycle(uint32_t durationSec, float peakRms, uint32_t seq) {
  laundry::CycleRecord r;
  memset(&r, 0, sizeof(r));
  const CycleAmbientReading ambient = averageCycleAmbient();

  time_t now = 0;
  time(&now);
  // Below 2020 means SNTP never succeeded; record 0 so the collector knows the
  // timestamp is absent rather than wrong.
  r.epoch = (now > 1577836800) ? (uint32_t)now : 0;
  r.uptimeSec = millis() / 1000u;
#if POWER_MODE == 1
  r.uptimeSec = laundry::rtc.virtualMs / 1000u;
#endif
  r.durationSec = durationSec;
  r.peakRms = peakRms;
  r.threshold = detector->effectiveThreshold();
  r.quietSec = (uint16_t)detector->config().quietConfirmSec;
  r.machineType = laundry::settings.machineType;
  r.dutyProfile = laundry::settings.dutyProfile;
  const int b = batteryPercent();
  r.battPct = (b < 0) ? 255 : (uint8_t)b;
  // Set by healthOnCycleFinished(), which runs before this. 0 when health
  // monitoring is compiled out, which is what "no finding" should mean.
  r.healthSeverity = lastHealthSeverity;
  if (ambient.valid) {
    r.ambientTempCentiC = ambient.tempCentiC;
    r.humidityCentiPct = ambient.humidityCentiPct;
    r.flags |= laundry::DL_FLAG_AMBIENT_VALID;
  }

  // Signal and temperature. Both carry a validity flag rather than a sentinel
  // value, because 0 dBm and a 0-count delta are both legal readings -- see the
  // DL_FLAG_RF_VALID comment in datalog.h.
#if POWER_MODE == 1
  if (laundry::rtc.haveRf) {
    r.rssi = laundry::rtc.lastRssi;
    r.chan = laundry::rtc.lastChan;
    memcpy(r.bssid, laundry::rtc.lastBssid, 6);
    r.flags |= laundry::DL_FLAG_RF_VALID;
  }
  // This wake's value, computed once in batteryWake(). NOT re-read here: a
  // second thermalUpdate() would walk the reference down a second time.
  if (thermalDeltaValid) {
    r.tempDelta = (int8_t)thermalDelta;
    r.flags |= laundry::DL_FLAG_TEMP_VALID;
  }
#if POWER_MODE == 1 && THERMAL_ALARM_ENABLED
  // The LATCH, not this wake's decision. rtc.thermalAlarmed stays set for the
  // whole hot excursion, so a cycle finishing at any point during one is marked
  // -- which is the question being asked of the log: was this cycle recorded
  // while the unit was complaining about its own temperature?
  if (laundry::rtc.thermalAlarmed) r.flags |= laundry::DL_FLAG_THERMAL_ALARM;
#endif
#else
  // Mains: the radio is up continuously, so read it directly rather than
  // carrying a stale copy. There is no RTC state in this mode at all.
  if (WiFi.status() == WL_CONNECTED) {
    const int rs = WiFi.RSSI();
    r.rssi = (int8_t)(rs < -128 ? -128 : (rs > 127 ? 127 : rs));
    r.chan = (uint8_t)WiFi.channel();
    const uint8_t* b = WiFi.BSSID();
    if (b) {
      memcpy(r.bssid, b, 6);
      r.flags |= laundry::DL_FLAG_RF_VALID;
    }
  }
#endif

#if HEALTH_ENABLED
  laundry::applyHealthFeatures(r, lastHealthMeanRms, lastHealthSpectralValid,
                               lastHealthCrest, lastHealthKurtosis,
                               lastHealthHighBand, lastHealthCentroid);
#endif

  if (!dataLog.append(r, seq)) return;
  laundry::dlogf("[log] cycle %u stored (%u of %u used)\n", (unsigned)r.seq,
                (unsigned)dataLog.availableCount(),
                (unsigned)dataLog.capacity());

  char json[352];
  snprintf(json, sizeof(json),
           "{\"seq\":%u,\"epoch\":%u,\"uptime\":%u,\"duration\":%u,"
           "\"peak\":%.4f,\"mean\":%.4f,\"crest\":%.3f,\"kurtosis\":%.3f,"
           "\"high_band\":%.4f,\"centroid\":%.1f,\"threshold\":%.4f,"
           "\"quiet\":%u,\"machine\":%u,\"batt\":%d}",
           (unsigned)r.seq, (unsigned)r.epoch, (unsigned)r.uptimeSec,
           (unsigned)r.durationSec, r.peakRms, r.meanRms, r.crest, r.kurtosis,
           r.highBand, r.centroid, r.threshold, (unsigned)r.quietSec,
           (unsigned)r.machineType, (b < 0) ? -1 : b);
  mqttPublish(T_RECORD, json, false);
}
#endif

// ---------------------------------------------------------------------------
// Cycle event handling
// ---------------------------------------------------------------------------
static void onCycleStarted() {
  laundry::dlogln("[cycle] STARTED");
  awaitingPickup = false;
  nagCount = 0;
  mqttPublish(T_RUNNING, "ON", true);
#if HEALTH_ENABLED
  healthResetCycle();
#endif
}

static void onCycleFinished(uint32_t durationSec, float peakRms) {
#if DATALOG_ENABLED || HEALTH_ENABLED
#if DATALOG_ENABLED
  const uint32_t cycleSeq = dataLog.nextSequence();
#else
  const uint32_t cycleSeq = 0;
#endif
#endif
  lastCycleMinutes = (durationSec + 30) / 60;
  laundry::dlogf("[cycle] FINISHED after %lus (%lu min), peak %.2f\n",
                (unsigned long)durationSec, (unsigned long)lastCycleMinutes,
                peakRms);

  mqttPublish(T_RUNNING, "OFF", true);
  char buf[16];
  snprintf(buf, sizeof(buf), "%u", (unsigned)lastCycleMinutes);
  mqttPublish(T_DURATION, buf, true);

  char body[96];
  snprintf(body, sizeof(body), "%s finished after %u minutes.",
           laundry::settings.nodeName, (unsigned)lastCycleMinutes);
  // Commercial sites turn this off: sixty "load is done" pushes a day is noise,
  // not a feature. The MQTT state above is published regardless, so their
  // dashboard still knows the machine finished.
  if (laundry::settings.alertCycleDone) {
    char title[48];
    snprintf(title, sizeof(title), "%s is done", laundry::settings.nodeName);
    pushNotification(title, body, "default", "shirt");
  }

#if NAG_INTERVAL_MIN > 0
  // Not somebody's own laundry in a laundromat, so there is nobody to remind.
  if (laundry::settings.alertReminders) {
    awaitingPickup = true;
    // THE VIRTUAL CLOCK, NOT millis(), ON BATTERY.
    //
    // millis() restarts at zero on every wake, so it measures a few seconds of
    // this boot. The nag test compares against rtc.virtualMs, the accumulated
    // lifetime -- hours. Starting the timer with millis() therefore makes
    // (virtualMs - lastNagMs) enormous immediately, and the reminder is due on
    // the same wake that sent the "done" alert.
    //
    // Observed on DW-01, 27 Sep 2026: "Dryer is done" and "sitting for 15
    // minutes" both arrived at 21:25. Two alerts, one minute, for a load nobody
    // had had a chance to collect.
#if POWER_MODE == 1
    lastNagMs = laundry::rtc.virtualMs;
#else
    lastNagMs = millis();
#endif
    nagCount = 0;
  }
#endif

#if HEALTH_ENABLED
  // Runs after the "done" notification has already gone out, so a slow health
  // computation or a failed health push can never delay or block the alert
  // people actually care about.
  // MUST precede logCycle(). It sets lastHealthSeverity, which the record copies.
  // Swap these two and every exported row reports the PREVIOUS cycle's finding --
  // an off-by-one that nothing would flag, in data whose whole purpose is
  // correlating findings with the cycles that caused them.
  healthOnCycleFinished(durationSec, averageCycleAmbient(), cycleSeq);
#endif

#if DATALOG_ENABLED
  logCycle(durationSec, peakRms, cycleSeq);
#endif
  resetCycleAmbient();
}

// Only reachable when loop() runs. In POWER_MODE 1 setup() ends in deep sleep
// and the chip restarts, so loop()'s body is compiled out and this would be
// dead code -- four -Wunused warnings that train you to ignore warnings, which
// is how the real ones get missed. Guarded with the same condition as its use.
#if POWER_MODE != 1
static void handleNag(float rms, float threshold) {
#if NAG_INTERVAL_MIN > 0
  if (!awaitingPickup) return;

  // Any real vibration means somebody is at the machine -- stop nagging.
  if (rms > threshold) {
    laundry::dlogln("[nag] movement detected, assuming unloaded");
    awaitingPickup = false;
    nagCount = 0;
    return;
  }

  // READ FROM SETTINGS, NOT FROM THE MACROS.
  //
  // The macros are the FIRST-BOOT SEED for settings.nagIntervalMin/nagMaxRepeats
  // (settings.h settingsDefaults), not the live values. Battery mode already reads
  // settings; this path used to read the macros, so the two power modes
  // implemented the same feature with different behaviour.
  //
  // It looked fine because the two agree on a fresh unit. They diverge the moment
  // config.h changes and an ALREADY-CONFIGURED unit is reflashed: mains picks up
  // the new interval immediately, battery keeps whatever NVS holds from its first
  // boot. Two units, same firmware, different reminder schedule, and nothing to
  // see in the logs.
  //
  // The #if above stays: that is a genuine compile-time feature switch, and it is
  // what decides whether this code exists at all.
  const uint8_t intervalMin = laundry::settings.nagIntervalMin;
  if (intervalMin == 0) return;   // disabled at runtime, as battery mode checks

  const uint32_t now = millis();
  if (now - lastNagMs < (uint32_t)intervalMin * 60000u) return;

  lastNagMs = now;
  if (++nagCount > laundry::settings.nagMaxRepeats) {
    awaitingPickup = false;
    return;
  }

  char body[128];
  snprintf(body, sizeof(body), "Laundry has been sitting in the %s for %u minutes.",
           laundry::settings.nodeName, (unsigned)(nagCount * intervalMin));
  char title[48];
  snprintf(title, sizeof(title), "Still in the %s", laundry::settings.nodeName);
  laundry::dlogf("[nag] reminder %d\n", nagCount);
  pushNotification(title, body, "low", "bell");
#else
  (void)rms; (void)threshold;
#endif
}
#endif

// ---------------------------------------------------------------------------
// Loop
// ---------------------------------------------------------------------------
void loop() {
  // LIVE SENSOR PRESENCE PROBE -- POWER_MODE 0 ONLY, for finding an
  // intermittent connection.
  //
  // DW-01's accelerometer comes and goes: present when a meter was on its 3.3 V
  // feed, absent on two consecutive boots. That is a wiring fault, and the way
  // to find it is to flex the suspect joint and watch. But a battery unit now
  // sleeps between retries, which takes the USB serial port with it, so there
  // is nothing to watch.
  //
  // Here the device stays awake, so wiggling the red conductor produces a line
  // the moment the sensor appears or disappears. Transitions only -- a steady
  // state prints nothing, so the log is quiet until something actually changes.
#if POWER_MODE == 0
  {
    static uint32_t lastProbeMs = 0;
    static int lastSeen = -1;  // -1 unknown, 0 absent, 1 present
    const uint32_t nowMs = millis();
    if (nowMs - lastProbeMs >= 300) {
      lastProbeMs = nowMs;
      const int seen = (laundry::readReg(lis3dhAddr, 0x0F) == 0x33) ? 1 : 0;
      if (seen != lastSeen) {
        lastSeen = seen;
        Serial.printf("[accel] %s at %lus\n",
                      seen ? "PRESENT (WHO_AM_I 0x33)" : "*** GONE ***",
                      (unsigned long)(nowMs / 1000UL));
      }
    }
  }
#endif

#if POWER_MODE == 1
  // Unreachable: setup() ends in deep sleep, which restarts the chip.
  delay(1000);
  return;
#else
  ensureWifi();
  ensureMqtt();

#if DATALOG_ENABLED && NTFY_ENABLED
  // Poll while idle, not during a vibration cycle. One bounded request per
  // minute keeps the cache cursor moving without introducing detector gaps.
  if (detector->state() != laundry::State::Running &&
      WiFi.status() == WL_CONNECTED) {
    static uint32_t lastFeedbackPollMs = 0;
    const uint32_t nowMs = millis();
    if (nowMs - lastFeedbackPollMs >= 60000UL) {
      lastFeedbackPollMs = nowMs;
      pollNtfyFeedback();
    }
  }
#endif

#if NETSERVER_ENABLED
  // Only reachable in POWER_MODE 0, and that is not a limitation to work around.
  // A listening socket needs an awake radio; a battery unit deep-sleeps between
  // wakes and physically cannot hold one. Forcing it awake to serve would trade
  // the entire power budget in PARTS.md for a feature nobody asked for.
  //
  // So on battery the routes are the AP portal (a human, holding the button) and
  // MQTT (a fleet, continuously). This server is for units with power, which is
  // the laundromat-with-outlets case and every USB unit.
  if (laundry::settings.configured && WiFi.status() == WL_CONNECTED) {
    netServer.setBatteryPct(batteryPercent());
    netServer.setPowerStatus(externalPowerDetected(), batteryGaugeReady());
    netServer.setAttested(deviceAttested);
#if HEALTH_ENABLED
    if (health)
      netServer.setHealthBaseline(health->cyclesObserved(),
                                  health->warmupTarget(), health->warmedUp(),
                                  prefs.getUInt("hlth_clr", 0));
#endif
    netServer.tick(true, millis());
    netServer.serviceBurstDump(burstCapture);

    // Test notification, requested from the LAN settings form. Sent from here
    // rather than from the handler -- see NetServer::hTest().
    if (netServer.testRequested_) {
      netServer.testRequested_ = false;
      pushNotification("Laundry Sensor",
                       "Test notification. If you can read this, alerts work.",
                       "default", "white_check_mark");
    }
  }
#endif
#if MQTT_ENABLED
  if (laundry::settings.mqttEnabled && laundry::settings.mqttHost[0] &&
      mqtt.connected()) {
    mqtt.loop();
  }
#endif

  const uint32_t nowUs = micros();
  if (nowUs - lastSampleUs < SAMPLE_INTERVAL_US) {
    updateLed(detector->state());
    return;
  }

  lastSampleUs += SAMPLE_INTERVAL_US;
  // If a blocking call (WiFi, HTTPS) stalled us, resynchronise rather than
  // trying to catch up with a burst of samples.
  if (nowUs - lastSampleUs > SAMPLE_INTERVAL_US * 10) lastSampleUs = nowUs;

  sensors_event_t evt;
  lis.getEvent(&evt);

  const laundry::Update u = detector->addSample(
      evt.acceleration.x, evt.acceleration.y, evt.acceleration.z, millis());

  if (!u.windowReady) {
    updateLed(u.state);
    return;
  }

  if (u.event == laundry::Event::CycleStarted) resetCycleAmbient();
  serviceAmbientWhileRunning(u.state);

#if CALIBRATION_MODE
  Serial.printf("%lu,%.4f,%.4f,%.4f,%s\n", (unsigned long)millis(), u.rms,
                u.threshold, u.noiseFloor, laundry::stateName(u.state));
#endif

#if NETSERVER_ENABLED
  // Mirror the live reading to the LAN server, so /api/status can answer "what
  // is this machine actually producing" from across the house. See the comment
  // on NetServer::updateLive().
  netServer.updateLive(u.rms, u.threshold, u.state, u.quietSec);
#endif

  // Live vibration reading, useful for charting and for tuning.
  const uint32_t now = millis();
  if (now - lastPublishMs >= (uint32_t)PUBLISH_INTERVAL_SEC * 1000u) {
    lastPublishMs = now;
    char buf[24];
    snprintf(buf, sizeof(buf), "%.4f", u.rms);
    mqttPublish(T_VIBRATION, buf, false);
  }

  if (u.state != lastPublishedState) {
    lastPublishedState = u.state;
    mqttPublish(T_STATUS, laundry::stateName(u.state), true);
    laundry::dlogf("[state] %s (rms %.3f, thr %.3f, floor %.3f)\n",
                  laundry::stateName(u.state), u.rms, u.threshold, u.noiseFloor);
  }

#if HEALTH_ENABLED
  // Accumulate per-cycle statistics, and grab a high-rate burst if this looks
  // like the most energetic phase so far. Both only while genuinely running --
  // and only if the monitor exists, since settings.healthEnabled can switch it
  // off at runtime and there is then nothing to accumulate for.
  if (health && u.state == laundry::State::Running) {
    cycleRmsSum += u.rms;
    ++cycleRmsCount;
    if (u.rms > cycleSpinPeak) cycleSpinPeak = u.rms;
    healthMaybeCaptureBurst(u.rms, u.threshold);
  }
#endif

  if (u.event == laundry::Event::CycleStarted) {
    onCycleStarted();
  } else if (u.event == laundry::Event::CycleFinished) {
    onCycleFinished(u.cycleDurationSec, u.cyclePeakRms);
  }

  handleNag(u.rms, u.threshold);
  updateLed(u.state);
#if OTA_ENABLED
  // Only while idle: never interrupt a running cycle to install firmware.
  if (u.state == laundry::State::Idle) otaRunPendingIfAny();
#endif
#endif  // POWER_MODE
}
