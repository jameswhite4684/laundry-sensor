// Stub for esp_timer.h. Returns a value that ADVANCES on each call, because the
// bug this replaced was a clock that did not: a stub pinned to a constant would
// have exercised accountWake()'s "clock is unusable" fallback on the host and
// reported it as normal.
#pragma once
#include <stdint.h>
int64_t esp_timer_get_time(void);
