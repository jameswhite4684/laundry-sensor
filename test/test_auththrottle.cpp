// test_auththrottle.cpp - Security timeout and failed-login lockout behavior.
//
// The throttle is the smaller half of this file. The larger half asserts the
// password is long enough, because that is what actually stops a brute force and
// it is a single number somebody could plausibly "simplify" later.
//
// The finding that produced it: 10 characters from a 31-symbol alphabet is 49.5
// bits, which one modern GPU chews through in about an hour if it ever captures a
// digest exchange. 16 characters is 79 bits and the same attack becomes
// astronomically infeasible. Online guessing was never the threat.

#include <cmath>
#include <cstdio>

#include "core/config.h"
#include "web/netserver.h"

using namespace laundry;

static int checks = 0;
static int failures = 0;

static void ok(bool cond, const char* what) {
  ++checks;
  if (!cond) {
    ++failures;
    printf("  FAIL: %s\n", what);
  }
}

static void testFreeAttempts() {
  printf("Typos are free\n");
  ok(authThrottleMs(0) == 0, "no delay before any failure");
  ok(authThrottleMs(1) == 0, "first failure is free");
  ok(authThrottleMs(2) == 0, "second failure is free");
  // A customer mistyping a 16-character password twice is entirely normal and
  // must not be punished, or the throttle becomes a support problem.
  ok(authThrottleMs(AUTH_LOCKOUT_THRESHOLD - 1) == 0,
     "the last free attempt carries no delay");
}

static void testProgression() {
  printf("Disabled lockout still applies progressive delay\n");
  ok(authThrottleMs(3) == 500, "third failure costs 500 ms");
  ok(authThrottleMs(4) == 1000, "fourth failure costs 1000 ms");
  ok(authThrottleMs(5) == 1500, "fifth failure costs 1500 ms");
  ok(authThrottleMs(12) == AUTH_THROTTLE_MAX_MS, "delay reaches its cap");
  ok(authThrottleMs(0xFFFFFFFF) == AUTH_THROTTLE_MAX_MS,
     "delay stays capped without overflow");
  ok(authThrottleMs(1000) <= AUTH_THROTTLE_MAX_MS,
     "progressive delay remains bounded");
}

static void testLockout() {
  printf("Enabled lockout starts at three failures and expires\n");
  ok(!authLockoutShouldStart(true, 1), "first failure does not lock");
  ok(!authLockoutShouldStart(true, 2), "second failure does not lock");
  ok(authLockoutShouldStart(true, 3), "third failure starts lockout");
  ok(authLockoutShouldStart(true, 4), "additional failures still trigger lockout");
  const uint32_t duration = securityTimeoutMs(5);
  ok(!authLockoutActive(false, 100, 200, duration),
     "no lockout is active before the threshold");
  ok(authLockoutActive(true, 100, 100 + duration - 1, duration),
     "lockout remains active before its timeout");
  ok(!authLockoutActive(true, 100, 100 + duration, duration),
     "lockout expires at its timeout");
  const uint32_t nearMax = 0xFFFFFFFFUL - 1000;
  ok(authLockoutActive(true, nearMax, 500, duration),
     "lockout elapsed time is correct across millis rollover");
  ok(securityTimeoutMs(1) == 60000UL &&
         securityTimeoutMs(60) == 3600000UL,
     "configured bounds convert to the expected milliseconds");

  printf("Disabled lockout never blocks sign-in\n");
  bool neverLocks = true;
  for (uint32_t failures = 0; failures < 100000; failures += 997) {
    if (authLockoutShouldStart(false, failures)) neverLocks = false;
  }
  ok(neverLocks, "disabled lockout never enters a locked state");
  ok(authThrottleMs(3) == 500 && authThrottleMs(12) == AUTH_THROTTLE_MAX_MS,
     "disabled lockout still slows repeated attempts");
}

static void testTimeoutValidation() {
  printf("Timeout input stays within 1 to 60 minutes\n");
  uint8_t minutes = 0;
  ok(parseSecurityTimeoutMinutes("1", minutes) && minutes == 1,
     "minimum timeout is accepted");
  ok(parseSecurityTimeoutMinutes("60", minutes) && minutes == 60,
     "maximum timeout is accepted");
  ok(!parseSecurityTimeoutMinutes("0", minutes), "zero is rejected");
  ok(!parseSecurityTimeoutMinutes("61", minutes), "values over 60 are rejected");
  ok(!parseSecurityTimeoutMinutes("1x", minutes), "non-numeric suffix is rejected");
  ok(!parseSecurityTimeoutMinutes("", minutes), "empty value is rejected");
  ok(!parseSecurityTimeoutMinutes(nullptr, minutes), "null input is rejected");
}

static void testDecay() {
  printf("Failed-attempt counter ages out\n");
  const uint32_t timeout = AUTH_DECAY_MS;
  ok(authDecayFailures(0, 1000, 0) == 0, "zero stays zero");
  ok(authDecayFailures(5, 1000, 900) == 5, "recent failures are kept");
  ok(authDecayFailures(5, 1000 + timeout, 1000, timeout) == 5,
     "exactly at the decay boundary they are still kept");
  ok(authDecayFailures(5, 1001 + timeout, 1000, timeout) == 0,
     "one millisecond past the boundary they are forgotten");
  ok(authDecayFailures(99, 500000, 1000) == 0, "long-stale failures are forgotten");

  // A mains-powered unit wraps millis() every 49 days. Signed arithmetic here
  // would make the counter stick permanently, so a customer who fumbled a
  // password once would be throttled forever afterwards.
  const uint32_t nearMax = 0xFFFFFFFFUL - 1000;
  ok(authDecayFailures(4, nearMax + 500, nearMax) == 4,
     "kept across the approach to rollover");
  ok(authDecayFailures(4, 500, nearMax) == 4, "kept across the wrap itself");
  ok(authDecayFailures(4, timeout + 2000, nearMax, timeout) == 0,
     "forgotten correctly after the wrap");
}

static void testKeyspace() {
  printf("The password is the real defence\n");
  const double alphabet = 31.0;  // ambiguous glyphs removed for label reading
  const double bits = AP_PASSWORD_LEN * std::log2(alphabet);
  printf("    %d chars x %.0f symbols = %.1f bits\n", AP_PASSWORD_LEN, alphabet,
         bits);

  // 49.5 bits (the previous 10 characters) falls to one GPU in about an hour once
  // a digest exchange is captured. 72 is the floor at which that attack stops
  // being worth anyone's electricity.
  ok(bits >= 72.0, "at least 72 bits, so an offline attack is infeasible");
  ok(AP_PASSWORD_LEN >= 8, "at least 8 characters, the WPA2 minimum");
  ok(AP_PASSWORD_LEN <= 63, "at most 63 characters, the WPA2 maximum");

  // Online guessing, for scale. At two attempts a second through a TLS handshake
  // on a C6, even the old 10-character password was millions of years -- which is
  // precisely why the lockout above is defense in depth and not the control.
  const double space = std::pow(alphabet, AP_PASSWORD_LEN);
  const double onlineYears = space / 2.0 / 2.0 / 31557600.0;
  printf("    online at 2/s: %.3g years\n", onlineYears);
  ok(onlineYears > 1e9, "online brute force is hopeless by an enormous margin");
}

int main() {
  printf("\n=== security timeout ===\n\n");
  testFreeAttempts();
  testProgression();
  testLockout();
  testTimeoutValidation();
  testDecay();
  testKeyspace();
  printf("\n%d checks, %d failures\n", checks, failures);
  if (failures == 0) printf("PASS\n\n");
  else printf("FAIL\n\n");
  return failures == 0 ? 0 : 1;
}
