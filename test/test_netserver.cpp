// test_netserver.cpp - When the on-network server is allowed to listen.
//
// This is a five-line policy function guarding a failure that is close to
// invisible: a listening socket keeps the radio awake, and a unit that never
// sleeps reports cycles perfectly while its battery drains in days instead of
// years. That is exactly the floating-wake-pin bug in PARTS.md wearing different
// clothes, and it was not caught there by reasoning about it either.
//
// So the policy gets tested directly, including the millis() rollover that will
// happen on any unit left powered for 49 days.

#include <cstdio>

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

int main() {
  printf("\n=== on-network server run policy ===\n\n");

  const uint32_t W = NETSERVER_WINDOW_MS;

  printf("External power\n");
  ok(netServerShouldRun(true, false, 0, 0), "runs on mains with no window open");
  ok(netServerShouldRun(true, false, 999999999UL, 0),
     "still runs on mains after a long uptime");
  ok(netServerShouldRun(true, true, W * 10, 0),
     "window expiry is irrelevant on mains");

  printf("Battery, window closed\n");
  ok(!netServerShouldRun(false, false, 0, 0), "does not run on battery by default");
  ok(!netServerShouldRun(false, false, 5000, 0),
     "still does not run later on battery");

  printf("Battery, window open\n");
  ok(netServerShouldRun(false, true, 1000, 1000), "runs at the moment it opens");
  ok(netServerShouldRun(false, true, 1000 + W / 2, 1000), "runs mid-window");
  ok(netServerShouldRun(false, true, 1000 + W - 1, 1000),
     "runs one millisecond before expiry");
  ok(!netServerShouldRun(false, true, 1000 + W, 1000),
     "stops exactly at expiry");
  ok(!netServerShouldRun(false, true, 1000 + W + 60000, 1000),
     "stays stopped after expiry");

  printf("millis() rollover\n");
  // The window opens 1 second before the 32-bit millisecond counter wraps. If
  // the comparison were written as (now > opened + W) instead of using unsigned
  // subtraction, this would evaluate as expired immediately -- and the symptom
  // would be a maintenance window that refuses to open, once, after 49 days.
  const uint32_t nearMax = 0xFFFFFFFFUL - 1000;
  ok(netServerShouldRun(false, true, nearMax, nearMax),
     "opens correctly just before rollover");
  ok(netServerShouldRun(false, true, nearMax + 500, nearMax),
     "still open before the wrap");
  ok(netServerShouldRun(false, true, 500, nearMax),
     "survives the wrap and stays open");
  // 1001 ticks elapse between nearMax and zero, so the window closes 1001 ms
  // earlier on the far side of the wrap than a naive reading suggests.
  ok(netServerShouldRun(false, true, W - 1002, nearMax),
     "open one millisecond before expiry, measured across the wrap");
  ok(!netServerShouldRun(false, true, W - 1001, nearMax),
     "expires at exactly the right instant across the wrap");
  ok(!netServerShouldRun(false, true, W + 2000, nearMax),
     "stays expired after the wrap");

  printf("Window length is sane\n");
  ok(W >= 5UL * 60UL * 1000UL,
     "at least 5 minutes, enough to pull 500 KB over TLS on a slow link");
  ok(W <= 30UL * 60UL * 1000UL,
     "at most 30 minutes, so a forgotten unit does not drain overnight");

  printf("\n%d checks, %d failures\n", checks, failures);
  if (failures == 0) printf("PASS\n\n");
  else printf("FAIL\n\n");
  return failures == 0 ? 0 : 1;
}
