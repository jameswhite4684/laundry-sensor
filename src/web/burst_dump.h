#pragma once

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

namespace laundry {

static const uint16_t BURST_DUMP_SAMPLE_COUNT = 1024;

struct BurstDumpCsvMetadata {
  const char* device;
  const char* firmware;
  const char* state;
  float rms;
  float threshold;
  uint16_t sampleCount;
};

inline int formatBurstDumpCsvHeader(char* out, size_t capacity,
                                    const BurstDumpCsvMetadata& metadata) {
  if (!out || !capacity || !metadata.device || !metadata.firmware ||
      !metadata.state) {
    return -1;
  }
  const int written = snprintf(
      out, capacity,
      "# device=%s,fw=%s,state=%s,rms=%.4f,threshold=%.4f,n=%u\n"
      "index,magnitude_m_s2\n",
      metadata.device, metadata.firmware, metadata.state, metadata.rms,
      metadata.threshold, (unsigned)metadata.sampleCount);
  return written < 0 || (size_t)written >= capacity ? -1 : written;
}

inline int formatBurstDumpCsvSample(char* out, size_t capacity, uint16_t index,
                                    float magnitude) {
  if (!out || !capacity) return -1;
  const int written = snprintf(out, capacity, "%u,%.6f\n", (unsigned)index,
                               magnitude);
  return written < 0 || (size_t)written >= capacity ? -1 : written;
}

}  // namespace laundry
