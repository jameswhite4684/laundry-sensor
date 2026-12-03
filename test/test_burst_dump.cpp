#include <cstdio>
#include <cstring>

#include "web/burst_dump.h"

static int checks = 0;
static int failures = 0;

static void check(bool condition, const char* message) {
  ++checks;
  if (!condition) {
    ++failures;
    printf("  FAIL: %s\n", message);
  }
}

int main() {
  printf("\n=== raw burst CSV formatting ===\n\n");

  char header[192];
  const laundry::BurstDumpCsvMetadata metadata = {
      "aabbcc", "1.22.0", "running", 0.12344f, 0.04567f,
      laundry::BURST_DUMP_SAMPLE_COUNT};
  const int headerLength =
      laundry::formatBurstDumpCsvHeader(header, sizeof(header), metadata);
  check(headerLength > 0, "formats the metadata and column headers");
  check(strcmp(header,
               "# device=aabbcc,fw=1.22.0,state=running,rms=0.1234,"
               "threshold=0.0457,n=1024\n"
               "index,magnitude_m_s2\n") == 0,
        "includes device, firmware, state, live values, and sample count");

  char sample[40];
  const int sampleLength =
      laundry::formatBurstDumpCsvSample(sample, sizeof(sample), 23, 9.80665f);
  check(sampleLength > 0, "formats a sample row");
  check(strcmp(sample, "23,9.806650\n") == 0,
        "emits zero-based index and magnitude in m/s^2");

  char tooSmall[8];
  check(laundry::formatBurstDumpCsvHeader(tooSmall, sizeof(tooSmall), metadata) < 0,
        "rejects a truncated header");
  check(laundry::formatBurstDumpCsvSample(tooSmall, sizeof(tooSmall), 1023,
                                          123.456f) < 0,
        "rejects a truncated sample row");
  check(laundry::formatBurstDumpCsvHeader(nullptr, 0, metadata) < 0,
        "rejects a null output buffer");

  printf("\n%d checks, %d failures\n", checks, failures);
  if (failures == 0) printf("PASS\n\n");
  else printf("FAIL\n\n");
  return failures == 0 ? 0 : 1;
}
