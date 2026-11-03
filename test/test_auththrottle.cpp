// test_auththrottle.cpp - Failed-login throttling, and the keyspace it backs up.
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

#include "../src/config.h"
#include "../src/netserver.h"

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
  ok(authThrottleMs(AUTH_FREE_ATTEMPTS - 1) == 0,
     "the last free attempt carries no delay");
}

static void testProgression() {
  printf("Delay grows, then caps\n");
  ok(authThrottleMs(3) == 500, "third failure costs 500 ms");
  ok(authThrottleMs(4) == 1000, "fourth costs 1000 ms");
  ok(authThrottleMs(5) == 1500, "fifth costs 1500 ms");
  ok(authThrottleMs(12) == 5000, "twelfth is capped");
  ok(authThrottleMs(1000) == AUTH_THROTTLE_MAX_MS, "still capped at 1000 failures");
  ok(authThrottleMs(0xFFFFFFFF) == AUTH_THROTTLE_MAX_MS,
     "no overflow at the integer limit");

  // Monotonic: every extra failure must cost at least as much as the last.
  uint32_t prev = 0;
  bool mono = true;
  for (uint32_t i = 0; i < 200; ++i) {
    const uint32_t d = authThrottleMs(i);
    if (d < prev) mono = false;
    prev = d;
  }
  ok(mono, "delay never decreases as failures accumulate");

  // The cap matters: an unbounded delay would let an attacker park a request and
  // hold a connection slot open indefinitely, which is a denial of service
  // delivered by the anti-abuse feature.
  ok(AUTH_THROTTLE_MAX_MS <= 10000, "cap is short enough not to be a DoS itself");
}

static void testNoLockout() {
  printf("Never locks anyone out\n");
  // A lockout would let an attacker deny the owner access with a handful of
  // deliberate bad guesses. Every value must be a finite, survivable delay.
  bool bounded = true;
  for (uint32_t i = 0; i < 100000; i += 997)
    if (authThrottleMs(i) > AUTH_THROTTLE_MAX_MS) bounded = false;
  ok(bounded, "no failure count produces a lockout");
}

static void testDecay() {
  printf("Stale failures are forgotten\n");
  ok(authDecayFailures(0, 1000, 0) == 0, "zero stays zero");
  ok(authDecayFailures(5, 1000, 900) == 5, "recent failures are kept");
  ok(authDecayFailures(5, 1000 + AUTH_DECAY_MS, 1000) == 5,
     "exactly at the decay boundary they are still kept");
  ok(authDecayFailures(5, 1001 + AUTH_DECAY_MS, 1000) == 0,
     "one millisecond past the boundary they are forgotten");
  ok(authDecayFailures(99, 500000, 1000) == 0, "long-stale failures are forgotten");

  // A mains-powered unit wraps millis() every 49 days. Signed arithmetic here
  // would make the counter stick permanently, so a customer who fumbled a
  // password once would be throttled forever afterwards.
  const uint32_t nearMax = 0xFFFFFFFFUL - 1000;
  ok(authDecayFailures(4, nearMax + 500, nearMax) == 4,
     "kept across the approach to rollover");
  ok(authDecayFailures(4, 500, nearMax) == 4, "kept across the wrap itself");
  ok(authDecayFailures(4, AUTH_DECAY_MS + 2000, nearMax) == 0,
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
  // precisely why the throttle above is defence in depth and not the control.
  const double space = std::pow(alphabet, AP_PASSWORD_LEN);
  const double onlineYears = space / 2.0 / 2.0 / 31557600.0;
  printf("    online at 2/s: %.3g years\n", onlineYears);
  ok(onlineYears > 1e9, "online brute force is hopeless by an enormous margin");
}

int main() {
  printf("\n=== failed-login throttling ===\n\n");
  testFreeAttempts();
  testProgression();
  testNoLockout();
  testDecay();
  testKeyspace();
  printf("\n%d checks, %d failures\n", checks, failures);
  if (failures == 0) printf("PASS\n\n");
  else printf("FAIL\n\n");
  return failures == 0 ? 0 : 1;
}
