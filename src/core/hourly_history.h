#pragma once

#include <Arduino.h>
#include <Preferences.h>

namespace laundry {

constexpr uint32_t HOURLY_HISTORY_MAGIC = 0x48525332;
constexpr uint32_t HOURLY_HISTORY_SLOTS = 32;
constexpr uint32_t LEGACY_HOURLY_HISTORY_SLOTS = 128;
constexpr uint32_t HOURLY_HISTORY_FORMAT = 2;

struct HourlySummary {
  uint32_t minutes;
  uint32_t motion;
  uint32_t timer;
  float peakRms;
  int16_t battPct;
  int16_t mv;
};

struct HourlyHistory {
  uint32_t magic;
  uint32_t nextSlot;
  uint32_t validMask;
  HourlySummary slots[HOURLY_HISTORY_SLOTS];
};

inline void hourlyHistoryKey(char* key, size_t keySize, uint32_t slot) {
  snprintf(key, keySize, "hr%lu", (unsigned long)slot);
}

inline bool clearLegacyHourlyHistory(Preferences& prefs,
                                     const bool* preserveSlots) {
  bool ok = true;
  for (uint32_t i = 0; i < LEGACY_HOURLY_HISTORY_SLOTS; ++i) {
    if (preserveSlots && preserveSlots[i]) continue;
    char key[12];
    hourlyHistoryKey(key, sizeof(key), i);
    if (prefs.isKey(key) && !prefs.remove(key)) ok = false;
  }
  if (!preserveSlots && prefs.isKey("hrslot") && !prefs.remove("hrslot")) {
    ok = false;
  }
  if (!ok) {
    Serial.println("[history] legacy cleanup incomplete; will retry");
  }
  return ok;
}

// Migrates the newest 32 legacy records, freeing older per-record NVS keys
// before writing the compact blob. The newest source keys remain intact until
// the blob is committed, so an interrupted migration can safely retry.
inline bool loadHourlyHistory(Preferences& prefs, HourlyHistory& history,
                              bool& persisted) {
  persisted = false;
  if (prefs.isKey("hrdata")) {
    HourlyHistory stored = {};
    if (prefs.getBytes("hrdata", &stored, sizeof(stored)) == sizeof(stored) &&
        stored.magic == HOURLY_HISTORY_MAGIC) {
      history = stored;
      persisted = true;
      const uint32_t format =
          prefs.isKey("hrfmt") ? prefs.getUInt("hrfmt", 0) : 0;
      if (format != HOURLY_HISTORY_FORMAT) {
        if (clearLegacyHourlyHistory(prefs, nullptr) &&
            prefs.putUInt("hrfmt", HOURLY_HISTORY_FORMAT) != sizeof(uint32_t)) {
          Serial.println("[history] could not save compact format marker");
        }
      }
      return true;
    }
    Serial.println("[history] compact data invalid; rebuilding from legacy ring");
    prefs.remove("hrdata");
  }
  if (prefs.isKey("hrfmt")) prefs.remove("hrfmt");

  history = {};
  history.magic = HOURLY_HISTORY_MAGIC;
  history.nextSlot = prefs.isKey("hrslot") ? prefs.getUInt("hrslot", 0) : 0;
  const uint32_t first =
      history.nextSlot > HOURLY_HISTORY_SLOTS
          ? history.nextSlot - HOURLY_HISTORY_SLOTS
          : 0;
  bool preserveSlots[LEGACY_HOURLY_HISTORY_SLOTS] = {};
  for (uint32_t i = first; i < history.nextSlot; ++i) {
    const uint32_t oldSlot = i % LEGACY_HOURLY_HISTORY_SLOTS;
    preserveSlots[oldSlot] = true;
    char key[12];
    hourlyHistoryKey(key, sizeof(key), oldSlot);
    if (!prefs.isKey(key)) continue;

    HourlySummary summary = {};
    if (prefs.getBytes(key, &summary, sizeof(summary)) != sizeof(summary)) {
      continue;
    }
    const uint32_t newSlot = i % HOURLY_HISTORY_SLOTS;
    history.slots[newSlot] = summary;
    history.validMask |= uint32_t(1) << newSlot;
  }

  clearLegacyHourlyHistory(prefs, preserveSlots);
  if (prefs.putBytes("hrdata", &history, sizeof(history)) != sizeof(history)) {
    Serial.println("[history] compact save failed; retained recent legacy records");
    return true;
  }
  persisted = true;
  if (clearLegacyHourlyHistory(prefs, nullptr) &&
      prefs.putUInt("hrfmt", HOURLY_HISTORY_FORMAT) != sizeof(uint32_t)) {
    Serial.println("[history] could not save compact format marker");
  }
  Serial.println("[history] migrated to 32 hourly summaries; older entries removed");
  return true;
}

inline bool saveHourlySummary(Preferences& prefs, HourlyHistory& history,
                              const HourlySummary& summary) {
  if (history.magic != HOURLY_HISTORY_MAGIC) return false;
  const uint32_t slot = history.nextSlot % HOURLY_HISTORY_SLOTS;
  history.slots[slot] = summary;
  history.validMask |= uint32_t(1) << slot;
  ++history.nextSlot;
  if (prefs.putBytes("hrdata", &history, sizeof(history)) == sizeof(history)) {
    return true;
  }
  --history.nextSlot;
  return false;
}

}  // namespace laundry
