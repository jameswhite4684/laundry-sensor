// datalog.h - Per-cycle history stored on the device and retrievable later.
//
// THE GAP THIS FILLS
// ------------------
// Everything else in this project produces data and then throws it away. MQTT
// publishes live state into the CUSTOMER'S broker, which you never see. The
// calibration CSV needs a serial cable. Health baselines live in NVS as opaque
// EWMA state, not as observations you could re-analyse.
//
// So Phase 1 and Phase 2 of ROADMAP.md -- put units on ten different machines,
// then a laundromat, and gather the failure data that makes the HEALTH.md claims
// sellable -- had no way to actually get the data back. That is the gap.
//
// WHY A RAW PARTITION AND NOT A FILESYSTEM
// ----------------------------------------
// This is a fixed-size circular array of fixed-size records. LittleFS or SPIFFS
// would add wear-levelling, allocation, fragmentation and mount-failure modes to
// solve a problem we do not have. esp_partition gives us exactly what we need:
// read, write, and erase a 4 KB sector.
//
// Layout: 64-byte records, 64 records per 4 KB sector, 80 sectors in the 320 KB
// partition = 5120 records. At three loads a week that is 32 years; at a
// laundromat's twenty a day, eight months. Old records are overwritten oldest
// first, so the device never stops logging and never needs servicing for space.
//
// ON TIME
// -------
// There is no real-time clock, and in battery mode the chip is asleep most of its
// life. `epoch` is filled in when SNTP has succeeded and is 0 otherwise;
// `uptimeSec` is always valid. Records with epoch == 0 can still be ordered by
// seq and anchored to real time by the record either side of them, which the
// collector script does.

#pragma once

#include <stdint.h>
#include <string.h>

namespace laundry {

static const uint32_t DATALOG_MAGIC = 0x4C4F4701;  // "LOG" + version 1
static const uint32_t DATALOG_RECORD_SIZE = 64;
static const uint32_t DATALOG_SECTOR_SIZE = 4096;
static const uint32_t DATALOG_RECORDS_PER_SECTOR =
    DATALOG_SECTOR_SIZE / DATALOG_RECORD_SIZE;  // 64

// Feedback bits. The whole point of collecting this is to be able to say "the
// detector was wrong here", and that judgement can only come from a human.
// Without labels you have a pile of numbers and no way to validate anything.
enum : uint8_t {
  DL_FLAG_SPECTRAL_VALID = 1 << 0,
  DL_FLAG_FALSE_ALARM    = 1 << 1,  // customer said this alert was wrong
  DL_FLAG_MISSED         = 1 << 2,  // customer said a load was never reported
  DL_FLAG_CONFIRMED      = 1 << 3,  // customer said the alert was right
  DL_FLAG_FAULT_FOUND    = 1 << 4,  // a real fault was later confirmed
  // The two fields below were carved out of reserved[] on 27 Sep 2026. Records
  // written before that have zeros there, and zero is a LEGAL value for both --
  // rssi 0 dBm and a 0-count temperature delta. Without a validity bit, old
  // records would read as "excellent signal, dead-on baseline" rather than as
  // "not recorded", which is the more dangerous of the two mistakes.
  DL_FLAG_RF_VALID       = 1 << 5,  // rssi/chan/bssid were captured
  DL_FLAG_TEMP_VALID     = 1 << 6,  // tempDelta is against a real reference
  // THE LAST BIT IN THE BYTE, spent 28 Sep 2026.
  //
  // Set when the charge-temperature warning was latched as this cycle finished.
  // Without it the alarm exists only as a push notification and a line in a
  // 3 KB boot ring that wraps every dozen wakes -- so a week later there is no
  // way to tell whether a warning was a real hot excursion or a false positive
  // from the 4.15 V "probably charging" heuristic. The cycle log is the only
  // record that survives long enough to answer that.
  //
  // Reclaimable. If something more important needs a flag later, this is the
  // one to take back: the information is a nice-to-have for tuning a threshold,
  // not something any behaviour depends on.
  DL_FLAG_THERMAL_ALARM  = 1 << 7,
};

// Exactly 64 bytes. Asserted below, because a silent size change would shear the
// whole ring buffer against previously written records.
struct __attribute__((packed)) CycleRecord {
  uint32_t magic;
  uint32_t seq;          // monotonic per device, never reset
  uint32_t epoch;        // unix seconds, 0 if never synced
  uint32_t uptimeSec;    // always valid
  uint32_t durationSec;
  float peakRms;
  float meanRms;
  float crest;
  float kurtosis;
  float highBand;
  float centroid;
  float threshold;       // what the detector was using at the time
  uint16_t quietSec;     // quiet window in force, so tuning changes are visible
  uint8_t machineType;
  uint8_t dutyProfile;
  uint8_t battPct;       // 255 = unknown
  uint8_t flags;
  uint8_t healthSeverity;  // 0 none, 1 advisory, 2 warning
  // THE LAST 9 BYTES. Spent 27 Sep 2026; reserved[] is now empty.
  //
  // Anything added after this changes the record size, which shears the ring
  // buffer against every record already written. At that point it needs a new
  // DATALOG_MAGIC and a reader that handles both -- not a quiet edit here.

  // Signal AT THE LAST ASSOCIATION, not during this cycle.
  //
  // The distinction is not pedantry. This record is written the moment a cycle
  // finishes, and on battery the radio is usually still off at that point --
  // WiFi.RSSI() would return a stale or meaningless value. So main.cpp stashes
  // these in RTC memory whenever the radio does come up, and they are copied in
  // here. The timestamp they belong to is the last report, which may be this
  // cycle's own "done" message or may be hours earlier.
  //
  // BSSID is stored because RSSI alone is not a measurement: with three APs in
  // one house, two readings from two radios were once compared as though they
  // showed an antenna change. Six bytes is the price of never repeating that.
  //
  // This is also the ONLY way a bonded battery unit can report signal at all.
  // It has no serial, no LAN server (that lives in loop()) and no BOOT button
  // for the portal, so the cycle log is its single channel to the outside.
  int8_t rssi;           // dBm, valid only with DL_FLAG_RF_VALID
  uint8_t chan;
  uint8_t bssid[6];

  // Temperature as a DELTA IN RAW COUNTS above the coldest reading this unit has
  // ever seen -- NOT degrees, and deliberately not called degrees.
  //
  // The LIS3DH's temperature channel is not factory-trimmed. It moves about one
  // count per degree with an arbitrary offset, so it measures change and cannot
  // produce an absolute number. Storing it as int8 counts keeps the field honest
  // about what it is; converting to a plausible-looking "°C" here would invite
  // exactly the unearned trust ENCLOSURE.md warns about on this subject.
  //
  // int8 also happens to be all the room left, which is fitting: a relative
  // sensor has no business claiming more precision than this.
  int8_t tempDelta;
};

static_assert(sizeof(CycleRecord) == DATALOG_RECORD_SIZE,
              "CycleRecord must stay exactly 64 bytes or existing logs shear");

// ---------------------------------------------------------------------------
// Ring index arithmetic, kept free of any ESP dependency so it can be tested on
// a PC. See test/test_datalog.cpp -- off-by-one errors here silently corrupt
// months of collected data, which is the sort of bug you find far too late.
// ---------------------------------------------------------------------------
struct RingGeometry {
  uint32_t totalRecords;

  explicit RingGeometry(uint32_t partitionBytes)
      : totalRecords(partitionBytes / DATALOG_RECORD_SIZE) {}

  uint32_t offsetFor(uint32_t index) const {
    return (index % totalRecords) * DATALOG_RECORD_SIZE;
  }

  // Which sector does this record index live in?
  uint32_t sectorFor(uint32_t index) const {
    return (index % totalRecords) / DATALOG_RECORDS_PER_SECTOR;
  }

  // True when writing this index begins a fresh sector, meaning that sector must
  // be erased first. Erasing discards the 64 oldest records in one go, which is
  // the price of flash: you cannot erase a single record.
  bool startsNewSector(uint32_t index) const {
    return (index % totalRecords) % DATALOG_RECORDS_PER_SECTOR == 0;
  }

  uint32_t sectorOffset(uint32_t sector) const {
    return sector * DATALOG_SECTOR_SIZE;
  }

  // How many records are readable, given how many have ever been written.
  uint32_t availableCount(uint32_t written) const {
    return written < totalRecords ? written : totalRecords;
  }

  // Absolute index of the Nth-oldest readable record.
  uint32_t oldestIndex(uint32_t written) const {
    return written <= totalRecords ? 0 : written - totalRecords;
  }
};

}  // namespace laundry

// ---------------------------------------------------------------------------
// Device-side implementation. Guarded so the geometry above stays testable
// without the ESP-IDF headers.
// ---------------------------------------------------------------------------
#ifdef ARDUINO

#include <Arduino.h>
#include <Preferences.h>
#include <esp_partition.h>

namespace laundry {

class DataLog {
 public:
  bool begin(Preferences* prefs) {
    prefs_ = prefs;
    part_ = esp_partition_find_first(ESP_PARTITION_TYPE_DATA,
                                     ESP_PARTITION_SUBTYPE_DATA_SPIFFS, NULL);
    if (!part_) {
      Serial.println("[log] no data partition found, logging disabled");
      return false;
    }
    geo_ = new RingGeometry(part_->size);
    written_ = 0;
    if (prefs_) prefs_->getBytes("logcount", &written_, sizeof(written_));
    Serial.printf("[log] %u records capacity, %u written so far\n",
                  (unsigned)geo_->totalRecords, (unsigned)written_);
    return true;
  }

  bool ready() const { return part_ != nullptr && geo_ != nullptr; }
  uint32_t writtenCount() const { return written_; }
  uint32_t capacity() const { return geo_ ? geo_->totalRecords : 0; }

  bool append(CycleRecord& r) {
    if (!ready()) return false;
    r.magic = DATALOG_MAGIC;
    r.seq = written_;

    const uint32_t idx = written_;
    if (geo_->startsNewSector(idx)) {
      const uint32_t sec = geo_->sectorFor(idx);
      if (esp_partition_erase_range(part_, geo_->sectorOffset(sec),
                                    DATALOG_SECTOR_SIZE) != ESP_OK) {
        Serial.println("[log] sector erase failed");
        return false;
      }
    }
    if (esp_partition_write(part_, geo_->offsetFor(idx), &r,
                            sizeof(r)) != ESP_OK) {
      Serial.println("[log] write failed");
      return false;
    }
    ++written_;
    if (prefs_) prefs_->putBytes("logcount", &written_, sizeof(written_));
    return true;
  }

  bool read(uint32_t index, CycleRecord& out) const {
    if (!ready()) return false;
    if (esp_partition_read(part_, geo_->offsetFor(index), &out,
                           sizeof(out)) != ESP_OK) {
      return false;
    }
    return out.magic == DATALOG_MAGIC;
  }

  // Re-read the most recent record, set feedback bits, and write it back.
  //
  // Flash cannot flip a 0 back to a 1 without erasing the whole sector, so bits
  // can only ever be ADDED here. That is fine: feedback flags are set, never
  // cleared, and this way marking a record does not risk the 63 records sharing
  // its sector.
  bool markLatest(uint8_t flagsToSet) {
    if (!ready() || written_ == 0) return false;
    const uint32_t idx = written_ - 1;
    CycleRecord r;
    if (!read(idx, r)) return false;
    r.flags |= flagsToSet;
    return esp_partition_write(part_, geo_->offsetFor(idx), &r,
                               sizeof(r)) == ESP_OK;
  }

  uint32_t oldestIndex() const {
    return geo_ ? geo_->oldestIndex(written_) : 0;
  }
  uint32_t availableCount() const {
    return geo_ ? geo_->availableCount(written_) : 0;
  }

  static const char* csvHeader() {
    // rssi_dbm/chan/bssid are blank, not zero, when DL_FLAG_RF_VALID is clear --
    // a spreadsheet averages a 0 and ignores a blank, and 0 dBm would drag every
    // signal average toward "excellent". Same reasoning for temp_delta_counts,
    // whose name says counts because it is not degrees. See CycleRecord.
    return "seq,epoch,uptime_s,duration_s,peak_rms,mean_rms,crest,kurtosis,"
           "high_band,centroid,threshold,quiet_s,machine,duty,batt_pct,"
           "severity,spectral_valid,false_alarm,missed,confirmed,fault_found,"
           "rssi_dbm,chan,bssid,temp_delta_counts,thermal_alarm\n";
  }

  // One CSV line. Returns characters written.
  static int csvLine(const CycleRecord& r, char* buf, size_t len) {
    // Built into small buffers first so an un-captured field can be an EMPTY
    // cell. Printing 0 for "not recorded" is the failure the flags exist to
    // prevent; doing it in the CSV would reintroduce it one layer out.
    char rf[32];
    if (r.flags & DL_FLAG_RF_VALID) {
      snprintf(rf, sizeof(rf), "%d,%u,%02X%02X%02X%02X%02X%02X",
               (int)r.rssi, (unsigned)r.chan, r.bssid[0], r.bssid[1],
               r.bssid[2], r.bssid[3], r.bssid[4], r.bssid[5]);
    } else {
      snprintf(rf, sizeof(rf), ",,");
    }
    char tmp[8];
    if (r.flags & DL_FLAG_TEMP_VALID) {
      snprintf(tmp, sizeof(tmp), "%d", (int)r.tempDelta);
    } else {
      tmp[0] = 0;
    }

    return snprintf(
        buf, len,
        "%u,%u,%u,%u,%.4f,%.4f,%.3f,%.3f,%.4f,%.1f,%.4f,%u,%u,%u,%d,%u,"
        "%d,%d,%d,%d,%d,%s,%s,%d\n",
        (unsigned)r.seq, (unsigned)r.epoch, (unsigned)r.uptimeSec,
        (unsigned)r.durationSec, r.peakRms, r.meanRms, r.crest, r.kurtosis,
        r.highBand, r.centroid, r.threshold, (unsigned)r.quietSec,
        (unsigned)r.machineType, (unsigned)r.dutyProfile,
        r.battPct == 255 ? -1 : (int)r.battPct, (unsigned)r.healthSeverity,
        (r.flags & DL_FLAG_SPECTRAL_VALID) ? 1 : 0,
        (r.flags & DL_FLAG_FALSE_ALARM) ? 1 : 0,
        (r.flags & DL_FLAG_MISSED) ? 1 : 0,
        (r.flags & DL_FLAG_CONFIRMED) ? 1 : 0,
        (r.flags & DL_FLAG_FAULT_FOUND) ? 1 : 0, rf, tmp,
        (r.flags & DL_FLAG_THERMAL_ALARM) ? 1 : 0);
  }

 private:
  const esp_partition_t* part_ = nullptr;
  RingGeometry* geo_ = nullptr;
  Preferences* prefs_ = nullptr;
  uint32_t written_ = 0;
};

}  // namespace laundry

#endif  // ARDUINO
