// compile_firmware.cpp - Type-check the headers a PC build otherwise never reads.
//
// THE GAP THIS CLOSES
// -------------------
// netserver.h wraps its whole implementation in #ifdef ARDUINO, and portal.h
// includes <Arduino.h> unconditionally. Neither could be compiled on a PC, so
// between them the ENTIRE HTTP surface -- every route a customer's browser
// touches, the digest auth path, the OTA upload handler -- had never been read by
// a compiler. The 327-assertion suite passed with all of it unverified, because
// the suites only ever included the pure functions above the #ifdef.
//
// A typo in a handler therefore survived every check and surfaced only after
// flashing hardware, as a 404 or a blank page with no clue why.
//
// This defines ARDUINO, points the include path at test/stubs, and compiles the
// real headers. Nothing runs. It is a syntax and type check, and that is enough
// to catch the class of mistake that used to require a device to find.
//
// WHAT IT DOES NOT DO
// -------------------
// It cannot catch behaviour. A handler that compiles here can still return the
// wrong bytes, and a stub returning a fake value hides logic errors by design.
// It also cannot catch a stub whose signature is wrong -- see test/stubs/README.md
// on why signatures must be copied from the real API rather than invented to make
// a call site compile.
//
// Build (one line; a trailing backslash here is itself a -Wcomment warning):
//   g++ -std=c++17 -DARDUINO=200 -I test/stubs -I src -o /tmp/fw test/compile_firmware.cpp test/stubs/stubs.cpp
//
// Or just: bash tools/run_tests.sh

#include <cstddef>

// The real headers, in the order main.cpp would reach them.
#include "core/config.h"
#include "core/settings.h"
#include "sensing/detector.h"
#include "sensing/i2cbus.h"
#include "power/wakearm.h"
#include "sensing/spectrum.h"
#include "health/health.h"
#include "power/battery.h"
#include "health/datalog.h"
#include "security/digest.h"
#include "web/font_subset.h"
#include "web/logo.h"
#include "web/portal_page.h"
#include "security/webcert.h"
#include "update/ota.h"
#include "security/provision.h"
#include "sensing/burst.h"
#include "web/netserver.h"
#include "web/portal.h"
#if POWER_MODE == 1
#include "power/power.h"      // where RtcState lives; guarded exactly as main.cpp does
#endif

// The firmware's globals. settings.h and power.h declare these `extern`, so any
// translation unit that links the headers must define them -- src/main.cpp does
// for the real build, and this file does for the check.
//
// Yes, that is the same definition in two places. It is not a duplicate symbol
// because the two are linked SEPARATELY (see tools/run_tests.sh); linking them
// together would rightly fail. The alternative -- putting it in stubs.cpp -- would
// be worse: it would silently satisfy the very missing-definition bug this check
// exists to catch, in the firmware as well as here.
laundry::Settings laundry::settings;
#if POWER_MODE == 1
laundry::RtcState laundry::rtc;
#endif

// Reference the pieces this exists to protect, so nothing is dropped as unused
// and the endpoint wiring is genuinely instantiated.
namespace {

void touch_netserver() {
  laundry::NetServer s;
  laundry::WebCert c;
  s.setCert(&c);
  s.setBatteryPct(84);
  s.setAttested(true);
  (void)s.running();
  s.openWindow(0);
  s.tick(true, 0);
  (void)laundry::netServerShouldRun(true, false, 0, 0);
  (void)laundry::authThrottleMs(4);
  (void)laundry::authDecayFailures(2, 1000, 900);
}

void touch_font() {
  // The endpoint bodies cast this to const char* and pass the length; if the
  // array or the length constant were renamed, the handlers would not build.
  static_assert(sizeof(laundry::FONT_SUBSET_WOFF) > 1000,
                "font subset looks empty");
  (void)laundry::FONT_SUBSET_WOFF_LEN;
}

void touch_portal() {
  Preferences prefs;
  laundry::Detector* det = nullptr;
  laundry::Portal p(prefs, det);
  p.updateLive(0.1f, 0.075f, laundry::State::Idle, 0);
  (void)p.saved();
}

}  // namespace

int main() {
  httpd_ssl_config_t tlsConfig = HTTPD_SSL_CONFIG_DEFAULT();
  laundry::configureNetServerTls(tlsConfig);
  if (tlsConfig.tls_version != ESP_TLS_VER_TLS_1_3 ||
      !tlsConfig.ciphersuites_list ||
      tlsConfig.ciphersuites_list[0] != MBEDTLS_TLS1_3_AES_128_GCM_SHA256 ||
      tlsConfig.ciphersuites_list[1] != MBEDTLS_TLS1_3_AES_256_GCM_SHA384 ||
      tlsConfig.ciphersuites_list[2] != 0) {
    return 1;
  }

  touch_netserver();
  touch_font();
  touch_portal();
  return 0;
}
