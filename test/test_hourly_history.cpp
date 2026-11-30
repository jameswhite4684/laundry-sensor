#include <cstdint>
#include <cstdio>

#include "core/hourly_history.h"

int main() {
  int failures = 0;
  auto check = [&](bool ok, const char* name) {
    std::printf("  [%s] %s\n", ok ? "PASS" : "FAIL", name);
    if (!ok) ++failures;
  };

  Preferences prefs;
  const uint32_t oldNextSlot = 374;
  prefs.putUInt("hrslot", oldNextSlot);
  for (uint32_t i = 0; i < laundry::LEGACY_HOURLY_HISTORY_SLOTS; ++i) {
    laundry::HourlySummary summary = {};
    summary.minutes = i + 1000;
    char key[12];
    laundry::hourlyHistoryKey(key, sizeof(key), i);
    prefs.putBytes(key, &summary, sizeof(summary));
  }

  laundry::HourlyHistory history = {};
  bool persisted = false;
  const bool loaded = laundry::loadHourlyHistory(prefs, history, persisted);
  check(loaded && persisted, "legacy ring migrates to compact storage");
  check(history.nextSlot == oldNextSlot, "migration preserves sequence number");
  check(history.validMask == UINT32_MAX, "migration preserves 32 recent records");

  bool recordsPreserved = true;
  for (uint32_t i = oldNextSlot - laundry::HOURLY_HISTORY_SLOTS;
       i < oldNextSlot; ++i) {
    const uint32_t index = i % laundry::HOURLY_HISTORY_SLOTS;
    recordsPreserved = recordsPreserved &&
                       history.slots[index].minutes == i % 128 + 1000;
  }
  check(recordsPreserved, "migration maps the newest records in order");
  check(prefs.isKey("hrdata") && prefs.isKey("hrfmt"),
        "compact data and format marker are persisted");
  check(!prefs.isKey("hrslot"), "legacy sequence key is removed");

  bool legacyKeysRemoved = true;
  for (uint32_t i = 0; i < laundry::LEGACY_HOURLY_HISTORY_SLOTS; ++i) {
    char key[12];
    laundry::hourlyHistoryKey(key, sizeof(key), i);
    legacyKeysRemoved = legacyKeysRemoved && !prefs.isKey(key);
  }
  check(legacyKeysRemoved, "obsolete per-hour keys are removed");

  laundry::HourlySummary next = {};
  next.minutes = 60;
  check(laundry::saveHourlySummary(prefs, history, next),
        "new summary writes to compact ring");
  check(history.nextSlot == oldNextSlot + 1 &&
            history.slots[oldNextSlot % laundry::HOURLY_HISTORY_SLOTS].minutes ==
                60,
        "new summary advances and wraps the ring");

  laundry::HourlyHistory reloaded = {};
  persisted = false;
  check(laundry::loadHourlyHistory(prefs, reloaded, persisted) && persisted &&
            reloaded.nextSlot == oldNextSlot + 1 &&
            reloaded.slots[oldNextSlot % laundry::HOURLY_HISTORY_SLOTS].minutes ==
                60,
        "compact ring reloads after migration");

  Preferences interruptedPrefs;
  interruptedPrefs.putUInt("hrslot", oldNextSlot);
  for (uint32_t i = 0; i < laundry::LEGACY_HOURLY_HISTORY_SLOTS; ++i) {
    laundry::HourlySummary summary = {};
    summary.minutes = i + 1000;
    char key[12];
    laundry::hourlyHistoryKey(key, sizeof(key), i);
    interruptedPrefs.putBytes(key, &summary, sizeof(summary));
  }
  interruptedPrefs.failedByteWritesRemaining = 1;
  laundry::HourlyHistory interruptedHistory = {};
  persisted = true;
  check(laundry::loadHourlyHistory(interruptedPrefs, interruptedHistory,
                                   persisted) &&
            !persisted,
        "failed compact write reports unpersisted migration");
  bool recentSourcesKept = true;
  for (uint32_t i = oldNextSlot - laundry::HOURLY_HISTORY_SLOTS;
       i < oldNextSlot; ++i) {
    char key[12];
    laundry::hourlyHistoryKey(key, sizeof(key),
                              i % laundry::LEGACY_HOURLY_HISTORY_SLOTS);
    recentSourcesKept = recentSourcesKept && interruptedPrefs.isKey(key);
  }
  check(recentSourcesKept, "failed migration keeps all recent source records");
  check(laundry::loadHourlyHistory(interruptedPrefs, interruptedHistory,
                                   persisted) &&
            persisted &&
            interruptedHistory.nextSlot == oldNextSlot &&
            interruptedHistory.validMask == UINT32_MAX,
        "interrupted migration retries from retained records");

  std::printf("\n  %s (%d failures)\n",
              failures ? "FAILED" : "ALL PASSED", failures);
  return failures ? 1 : 0;
}
