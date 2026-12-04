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
#include <stddef.h>
#include <string.h>

namespace laundry {

static const uint32_t DATALOG_MAGIC_V1 = 0x4C4F4701;  // "LOG" + version 1
static const uint32_t DATALOG_MAGIC_V2 = 0x4C4F4702;  // "LOG" + version 2
static const uint32_t DATALOG_MAGIC = 0x4C4F4703;     // "LOG" + version 3
static const uint32_t DATALOG_RECORD_SIZE = 64;
static const uint32_t DATALOG_SECTOR_SIZE = 4096;
static const uint32_t DATALOG_RECORDS_PER_SECTOR =
    DATALOG_SECTOR_SIZE / DATALOG_RECORD_SIZE;  // 64

// Feedback bits. The whole point of collecting this is to be able to say "the
// detector was wrong here", and that judgement can only come from a human.
// Without labels you have a pile of numbers and no way to validate anything.
enum : uint16_t {
  DL_FLAG_SPECTRAL_VALID = 1 << 0,
  DL_FLAG_FALSE_ALARM    = 1 << 1,  // customer said this alert was wrong
  DL_FLAG_MISSED         = 1 << 2,  // customer said a load was never reported
  DL_FLAG_CONFIRMED      = 1 << 3,  // customer said the alert was right
  DL_FLAG_FAULT_FOUND    = 1 << 4,  // a real fault was later confirmed
  DL_FLAG_RF_VALID       = 1 << 5,  // rssi/chan/bssid were captured
  DL_FLAG_TEMP_VALID     = 1 << 6,  // tempDelta is against a real reference
  DL_FLAG_THERMAL_ALARM  = 1 << 7,
  DL_FLAG_AMBIENT_VALID  = 1 << 8,  // SHT40 temperature and humidity passed CRC
};
static const uint16_t DL_FEEDBACK_FLAG_MASK =
    DL_FLAG_FALSE_ALARM | DL_FLAG_MISSED | DL_FLAG_CONFIRMED |
    DL_FLAG_FAULT_FOUND;

// In-memory record. The compact v2/v3 on-flash representation below is 64 bytes.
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
  uint16_t flags;
  uint8_t healthSeverity;  // 0 none, 1 advisory, 2 warning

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

  // SHT40 absolute readings. Values are centi-degrees C and centi-percent RH;
  // both are valid only when DL_FLAG_AMBIENT_VALID is set.
  int16_t ambientTempCentiC;
  uint16_t humidityCentiPct;
};

// Original on-flash version, retained so mixed v1/v2 rings remain readable.
struct __attribute__((packed)) CycleRecordV1 {
  uint32_t magic;
  uint32_t seq;
  uint32_t epoch;
  uint32_t uptimeSec;
  uint32_t durationSec;
  float peakRms;
  float meanRms;
  float crest;
  float kurtosis;
  float highBand;
  float centroid;
  float threshold;
  uint16_t quietSec;
  uint8_t machineType;
  uint8_t dutyProfile;
  uint8_t battPct;
  uint8_t flags;
  uint8_t healthSeverity;
  int8_t rssi;
  uint8_t chan;
  uint8_t bssid[6];
  int8_t tempDelta;
};

// v2/v3 keep the 64-byte slot and sector geometry. Duration is stored in
// 24 bits (cycles are bounded far below 194 days), and machine/duty values each
// occupy a nibble; the current settings domains fit these losslessly.
struct __attribute__((packed)) CycleRecordV2Storage {
  uint8_t marker;
  uint32_t seq;
  uint32_t epoch;
  uint32_t uptimeSec;
  uint8_t durationSec[3];
  float peakRms;
  float meanRms;
  float crest;
  float kurtosis;
  float highBand;
  float centroid;
  float threshold;
  uint16_t quietSec;
  uint8_t machineDuty;
  uint8_t battPct;
  uint16_t flags;
  uint8_t healthSeverity;
  int8_t rssi;
  uint8_t chan;
  uint8_t bssid[6];
  int8_t tempDelta;
  int16_t ambientTempCentiC;
  uint16_t humidityCentiPct;
};

static_assert(sizeof(CycleRecordV1) == DATALOG_RECORD_SIZE,
              "v1 records must match their original 64-byte stride");
static_assert(sizeof(CycleRecordV2Storage) == DATALOG_RECORD_SIZE,
              "v2 records must preserve the 64-byte flash stride");

inline bool encodeCycleRecordV2(const CycleRecord& record,
                               CycleRecordV2Storage& stored) {
  if (record.machineType > 15 || record.dutyProfile > 15) return false;
  memset(&stored, 0, sizeof(stored));
  stored.marker = static_cast<uint8_t>(DATALOG_MAGIC_V2);
  stored.seq = record.seq;
  stored.epoch = record.epoch;
  stored.uptimeSec = record.uptimeSec;
  const uint32_t duration =
      record.durationSec > 0xFFFFFFu ? 0xFFFFFFu : record.durationSec;
  stored.durationSec[0] = static_cast<uint8_t>(duration);
  stored.durationSec[1] = static_cast<uint8_t>(duration >> 8);
  stored.durationSec[2] = static_cast<uint8_t>(duration >> 16);
  stored.peakRms = record.peakRms;
  stored.meanRms = record.meanRms;
  stored.crest = record.crest;
  stored.kurtosis = record.kurtosis;
  stored.highBand = record.highBand;
  stored.centroid = record.centroid;
  stored.threshold = record.threshold;
  stored.quietSec = record.quietSec;
  stored.machineDuty = static_cast<uint8_t>(
      (record.machineType << 4) | record.dutyProfile);
  stored.battPct = record.battPct;
  stored.flags = record.flags;
  stored.healthSeverity = record.healthSeverity;
  stored.rssi = record.rssi;
  stored.chan = record.chan;
  memcpy(stored.bssid, record.bssid, sizeof(stored.bssid));
  stored.tempDelta = record.tempDelta;
  stored.ambientTempCentiC = record.ambientTempCentiC;
  stored.humidityCentiPct = record.humidityCentiPct;
  return true;
}

inline bool encodeCycleRecordV3(const CycleRecord& record,
                                CycleRecordV2Storage& stored) {
  if (!encodeCycleRecordV2(record, stored)) return false;
  stored.marker = static_cast<uint8_t>(DATALOG_MAGIC);
  // Feedback labels are added after a record is written. Store these bits
  // active-low so setting a logical flag only clears a flash bit (1 -> 0).
  stored.flags = static_cast<uint16_t>(
      (record.flags & static_cast<uint16_t>(~DL_FEEDBACK_FLAG_MASK)) |
      (static_cast<uint16_t>(~record.flags) & DL_FEEDBACK_FLAG_MASK));
  return true;
}

inline bool decodeCycleRecord(const uint8_t bytes[DATALOG_RECORD_SIZE],
                              CycleRecord& record) {
  uint32_t magic = 0;
  memcpy(&magic, bytes, sizeof(magic));
  if (magic == DATALOG_MAGIC_V1) {
    CycleRecordV1 old = {};
    memcpy(&old, bytes, sizeof(old));
    memset(&record, 0, sizeof(record));
    record.magic = DATALOG_MAGIC;
    record.seq = old.seq;
    record.epoch = old.epoch;
    record.uptimeSec = old.uptimeSec;
    record.durationSec = old.durationSec;
    record.peakRms = old.peakRms;
    record.meanRms = old.meanRms;
    record.crest = old.crest;
    record.kurtosis = old.kurtosis;
    record.highBand = old.highBand;
    record.centroid = old.centroid;
    record.threshold = old.threshold;
    record.quietSec = old.quietSec;
    record.machineType = old.machineType;
    record.dutyProfile = old.dutyProfile;
    record.battPct = old.battPct;
    record.flags = old.flags;
    record.healthSeverity = old.healthSeverity;
    record.rssi = old.rssi;
    record.chan = old.chan;
    memcpy(record.bssid, old.bssid, sizeof(record.bssid));
    record.tempDelta = old.tempDelta;
    return true;
  }

  const bool version3 = bytes[0] == static_cast<uint8_t>(DATALOG_MAGIC);
  if (!version3 && bytes[0] != static_cast<uint8_t>(DATALOG_MAGIC_V2))
    return false;
  CycleRecordV2Storage stored = {};
  memcpy(&stored, bytes, sizeof(stored));
  memset(&record, 0, sizeof(record));
  record.magic = DATALOG_MAGIC;
  record.seq = stored.seq;
  record.epoch = stored.epoch;
  record.uptimeSec = stored.uptimeSec;
  record.durationSec = uint32_t(stored.durationSec[0]) |
                       (uint32_t(stored.durationSec[1]) << 8) |
                       (uint32_t(stored.durationSec[2]) << 16);
  record.peakRms = stored.peakRms;
  record.meanRms = stored.meanRms;
  record.crest = stored.crest;
  record.kurtosis = stored.kurtosis;
  record.highBand = stored.highBand;
  record.centroid = stored.centroid;
  record.threshold = stored.threshold;
  record.quietSec = stored.quietSec;
  record.machineType = stored.machineDuty >> 4;
  record.dutyProfile = stored.machineDuty & 0x0F;
  record.battPct = stored.battPct;
  record.flags = version3
                     ? static_cast<uint16_t>(
                           (stored.flags & static_cast<uint16_t>(
                                               ~DL_FEEDBACK_FLAG_MASK)) |
                           (static_cast<uint16_t>(~stored.flags) &
                            DL_FEEDBACK_FLAG_MASK))
                     : stored.flags;
  record.healthSeverity = stored.healthSeverity;
  record.rssi = stored.rssi;
  record.chan = stored.chan;
  memcpy(record.bssid, stored.bssid, sizeof(record.bssid));
  record.tempDelta = stored.tempDelta;
  record.ambientTempCentiC = stored.ambientTempCentiC;
  record.humidityCentiPct = stored.humidityCentiPct;
  return true;
}

inline void applyHealthFeatures(CycleRecord& record, float meanRms,
                                bool spectralValid, float crest,
                                float kurtosis, float highBand,
                                float centroid) {
  record.meanRms = meanRms;
  record.crest = 0.0f;
  record.kurtosis = 0.0f;
  record.highBand = 0.0f;
  record.centroid = 0.0f;
  record.flags &= static_cast<uint16_t>(~DL_FLAG_SPECTRAL_VALID);
  if (!spectralValid) return;

  record.crest = crest;
  record.kurtosis = kurtosis;
  record.highBand = highBand;
  record.centroid = centroid;
  record.flags |= DL_FLAG_SPECTRAL_VALID;
}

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

  // First retained sequence/index. Erasing a sector ahead of a wrapped write
  // removes its 64 old records before the new sector has been refilled.
  uint32_t oldestIndex(uint32_t written) const {
    if (written <= totalRecords || totalRecords < DATALOG_RECORDS_PER_SECTOR)
      return 0;
    const uint32_t wrapped = written - totalRecords;
    const uint32_t partialSector = wrapped % DATALOG_RECORDS_PER_SECTOR;
    return wrapped + (partialSector
                          ? DATALOG_RECORDS_PER_SECTOR - partialSector
                          : 0);
  }

  // Number of records that still physically exist, given sector erase occurs
  // before the first write into each wrapped sector.
  uint32_t availableCount(uint32_t written) const {
    return written - oldestIndex(written);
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
  uint32_t nextSequence() const { return written_; }
  uint32_t capacity() const { return geo_ ? geo_->totalRecords : 0; }

  bool latestSequence(uint32_t& seq) const {
    if (!ready() || written_ == 0) return false;
    CycleRecord latest;
    if (!read(written_ - 1, latest)) return false;
    seq = latest.seq;
    return true;
  }

  bool append(CycleRecord& r, uint32_t expectedSeq) {
    if (!ready()) return false;
    if (expectedSeq != written_) return false;
    r.magic = DATALOG_MAGIC;
    r.seq = expectedSeq;
    CycleRecordV2Storage stored;
    if (!encodeCycleRecordV3(r, stored)) {
      Serial.println("[log] record contains an unsupported machine or duty value");
      return false;
    }

    const uint32_t idx = written_;
    if (geo_->startsNewSector(idx)) {
      const uint32_t sec = geo_->sectorFor(idx);
      if (esp_partition_erase_range(part_, geo_->sectorOffset(sec),
                                    DATALOG_SECTOR_SIZE) != ESP_OK) {
        Serial.println("[log] sector erase failed");
        return false;
      }
    }
    if (esp_partition_write(part_, geo_->offsetFor(idx), &stored,
                            sizeof(stored)) != ESP_OK) {
      Serial.println("[log] write failed");
      return false;
    }
    ++written_;
    if (prefs_) prefs_->putBytes("logcount", &written_, sizeof(written_));
    return true;
  }

  bool read(uint32_t index, CycleRecord& out) const {
    if (!ready()) return false;
    uint8_t bytes[DATALOG_RECORD_SIZE];
    if (esp_partition_read(part_, geo_->offsetFor(index), bytes,
                           sizeof(bytes)) != ESP_OK) {
      return false;
    }
    return decodeCycleRecord(bytes, out);
  }

  bool markBySeq(uint32_t seq, uint16_t flagsToSet) {
    if (!ready() || flagsToSet == 0 ||
        (flagsToSet & static_cast<uint16_t>(~DL_FEEDBACK_FLAG_MASK)) != 0) {
      return false;
    }

    const uint32_t oldest = geo_->oldestIndex(written_);
    for (uint32_t index = oldest; index < written_; ++index) {
      uint8_t bytes[DATALOG_RECORD_SIZE];
      if (esp_partition_read(part_, geo_->offsetFor(index), bytes,
                             sizeof(bytes)) != ESP_OK) {
        return false;
      }

      CycleRecord record;
      if (!decodeCycleRecord(bytes, record) || record.seq != seq) continue;
      // v1/v2 feedback bits were written active-high and cannot safely be
      // changed in place on flash. They remain readable, but new labels apply
      // only to v3 records, whose feedback bits are stored active-low.
      if (bytes[0] != static_cast<uint8_t>(DATALOG_MAGIC)) return false;

      record.flags |= flagsToSet;
      CycleRecordV2Storage stored;
      if (!encodeCycleRecordV3(record, stored)) return false;
      return esp_partition_write(part_, geo_->offsetFor(index), &stored,
                                 sizeof(stored)) == ESP_OK;
    }
    return false;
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
           "rssi_dbm,chan,bssid,temp_delta_counts,thermal_alarm,ambient_valid,"
           "ambient_temp_c,humidity_pct\n";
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
    char ambient[32];
    if (r.flags & DL_FLAG_AMBIENT_VALID) {
      snprintf(ambient, sizeof(ambient), "%.2f,%.2f",
               r.ambientTempCentiC / 100.0,
               r.humidityCentiPct / 100.0);
    } else {
      snprintf(ambient, sizeof(ambient), ",");
    }

    return snprintf(
        buf, len,
        "%u,%u,%u,%u,%.4f,%.4f,%.3f,%.3f,%.4f,%.1f,%.4f,%u,%u,%u,%d,%u,"
        "%d,%d,%d,%d,%d,%s,%s,%d,%d,%s\n",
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
        (r.flags & DL_FLAG_THERMAL_ALARM) ? 1 : 0,
        (r.flags & DL_FLAG_AMBIENT_VALID) ? 1 : 0, ambient);
  }

 private:
  const esp_partition_t* part_ = nullptr;
  RingGeometry* geo_ = nullptr;
  Preferences* prefs_ = nullptr;
  uint32_t written_ = 0;
};

}  // namespace laundry

#endif  // ARDUINO
