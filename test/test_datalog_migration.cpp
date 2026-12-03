#include "health/datalog.h"

#include <cmath>
#include <cstdio>
#include <cstring>

using namespace laundry;

static int checks = 0;
static int failures = 0;

static void check(bool condition, const char* message) {
  ++checks;
  std::printf("  [%s] %s\n", condition ? "PASS" : "FAIL", message);
  if (!condition) ++failures;
}

static bool near(float actual, float expected) {
  return std::fabs(actual - expected) < 0.0001f;
}

static void testV1CompatibilityReader() {
  CycleRecordV1 old = {};
  old.magic = DATALOG_MAGIC_V1;
  old.seq = 42;
  old.epoch = 1800000000;
  old.uptimeSec = 7200;
  old.durationSec = 2400;
  old.peakRms = 1.25f;
  old.meanRms = 0.43f;
  old.crest = 3.2f;
  old.kurtosis = 1.8f;
  old.highBand = 0.12f;
  old.centroid = 106.6f;
  old.threshold = 0.08f;
  old.quietSec = 360;
  old.machineType = 2;
  old.dutyProfile = 1;
  old.battPct = 73;
  old.flags = static_cast<uint8_t>(DL_FLAG_TEMP_VALID | DL_FLAG_RF_VALID);
  old.healthSeverity = 1;
  old.rssi = -67;
  old.chan = 6;
  const uint8_t mac[6] = {0, 1, 2, 3, 4, 5};
  std::memcpy(old.bssid, mac, sizeof(mac));
  old.tempDelta = 9;

  uint8_t bytes[DATALOG_RECORD_SIZE];
  std::memcpy(bytes, &old, sizeof(old));
  CycleRecord decoded = {};
  check(decodeCycleRecord(bytes, decoded),
        "version-1 record remains readable after the magic bump");
  check(decoded.magic == DATALOG_MAGIC && decoded.seq == old.seq &&
            decoded.durationSec == old.durationSec,
        "legacy identity and cycle fields are preserved");
  check(near(decoded.peakRms, old.peakRms) &&
            near(decoded.centroid, old.centroid) &&
            decoded.rssi == old.rssi && decoded.tempDelta == old.tempDelta &&
            std::memcmp(decoded.bssid, mac, sizeof(mac)) == 0,
        "legacy measurements and radio data are preserved");
  check((decoded.flags & DL_FLAG_AMBIENT_VALID) == 0 &&
            decoded.ambientTempCentiC == 0 &&
            decoded.humidityCentiPct == 0,
        "legacy records do not fabricate ambient measurements");
}

static void testV2RoundTrip() {
  CycleRecord record = {};
  record.magic = DATALOG_MAGIC;
  record.seq = 123;
  record.epoch = 1800000123;
  record.uptimeSec = 64000;
  record.durationSec = 2700;
  record.peakRms = 1.7f;
  record.meanRms = 0.6f;
  record.crest = 3.5f;
  record.kurtosis = 0.8f;
  record.highBand = 0.3f;
  record.centroid = 230.5f;
  record.threshold = 0.12f;
  record.quietSec = 480;
  record.machineType = 1;
  record.dutyProfile = 1;
  record.battPct = 88;
  record.flags = DL_FLAG_AMBIENT_VALID | DL_FLAG_SPECTRAL_VALID;
  record.healthSeverity = 2;
  record.rssi = -52;
  record.chan = 11;
  const uint8_t mac[6] = {6, 5, 4, 3, 2, 1};
  std::memcpy(record.bssid, mac, sizeof(mac));
  record.tempDelta = -4;
  record.ambientTempCentiC = 2387;
  record.humidityCentiPct = 5842;

  CycleRecordV2Storage stored = {};
  check(encodeCycleRecordV2(record, stored),
        "version-2 encoder accepts supported settings values");
  uint8_t bytes[DATALOG_RECORD_SIZE];
  std::memcpy(bytes, &stored, sizeof(stored));
  CycleRecord decoded = {};
  check(decodeCycleRecord(bytes, decoded),
        "version-2 record decodes from a fixed-size slot");
  check(decoded.seq == record.seq && decoded.durationSec == record.durationSec &&
            decoded.machineType == record.machineType &&
            decoded.dutyProfile == record.dutyProfile &&
            decoded.flags == record.flags,
        "version-2 compact fields round-trip");
  check(decoded.ambientTempCentiC == 2387 &&
            decoded.humidityCentiPct == 5842 &&
            (decoded.flags & DL_FLAG_AMBIENT_VALID) != 0,
        "absolute temperature, humidity and validity round-trip");
  check(near(decoded.meanRms, record.meanRms) &&
            near(decoded.centroid, record.centroid) &&
            std::memcmp(decoded.bssid, mac, sizeof(mac)) == 0,
        "existing measurements retain precision and radio fields");

  record.machineType = 16;
  check(!encodeCycleRecordV2(record, stored),
        "encoder rejects values that cannot fit the packed settings nibbles");
}

int main() {
  std::printf("\n=== data-log record migration ===\n\n");
  check(sizeof(CycleRecordV1) == DATALOG_RECORD_SIZE &&
            sizeof(CycleRecordV2Storage) == DATALOG_RECORD_SIZE,
        "both on-flash formats preserve the 64-byte ring stride");
  testV1CompatibilityReader();
  testV2RoundTrip();
  std::printf("\n%d checks, %d failures\n", checks, failures);
  return failures ? 1 : 0;
}
