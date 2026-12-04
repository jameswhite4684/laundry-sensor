// Ring-buffer geometry tests. Off-by-one errors here silently corrupt months of
// collected data and are discovered far too late to fix the data.
//
//   g++ -std=c++17 -O2 -I../src test_datalog.cpp -o t && ./t
#include "health/datalog.h"
#include <cstdio>
#include <set>
#include <string>
using namespace laundry;

int fails = 0;
void ok(bool c, const std::string& what) {
  printf("  [%s] %s\n", c ? "PASS" : "FAIL", what.c_str());
  if (!c) ++fails;
}

int main() {
  printf("\nRecord layout\n");
  ok(sizeof(CycleRecordV1) == 64, "legacy records retain their 64-byte layout");
  ok(sizeof(CycleRecordV2Storage) == 64,
     "new records retain the 64-byte flash slot");
  ok(DATALOG_RECORDS_PER_SECTOR == 64, "64 records per 4KB sector");

  // The real partition from partitions_ota.csv: 0x50000 = 327680 bytes.
  RingGeometry g(0x50000);
  printf("\nGeometry for the real 320KB partition\n");
  printf("        capacity: %u records (%u sectors)\n",
         (unsigned)g.totalRecords,
         (unsigned)(g.totalRecords / DATALOG_RECORDS_PER_SECTOR));
  ok(g.totalRecords == 5120, "5120 record capacity");

  printf("\nOffsets and sectors\n");
  ok(g.offsetFor(0) == 0, "record 0 at offset 0");
  ok(g.offsetFor(1) == 64, "record 1 at offset 64");
  ok(g.offsetFor(64) == 4096, "record 64 starts sector 1");
  ok(g.sectorFor(0) == 0, "record 0 in sector 0");
  ok(g.sectorFor(63) == 0, "record 63 still in sector 0");
  ok(g.sectorFor(64) == 1, "record 64 in sector 1");
  ok(g.sectorOffset(1) == 4096, "sector 1 at byte 4096");

  printf("\nErase-before-write boundaries\n");
  ok(g.startsNewSector(0), "record 0 needs an erase");
  ok(!g.startsNewSector(1), "record 1 does not");
  ok(!g.startsNewSector(63), "record 63 does not");
  ok(g.startsNewSector(64), "record 64 needs an erase");
  ok(g.startsNewSector(128), "record 128 needs an erase");

  printf("\nWrap-around\n");
  ok(g.offsetFor(5120) == 0, "record 5120 wraps to offset 0");
  ok(g.offsetFor(5121) == 64, "record 5121 wraps to offset 64");
  ok(g.startsNewSector(5120), "the wrapping record erases sector 0");
  ok(g.sectorFor(5120) == 0, "and lands in sector 0");
  ok(g.offsetFor(5120 + 64) == 4096, "wrap continues into sector 1");

  printf("\nReadable window\n");
  ok(g.availableCount(0) == 0, "nothing written, nothing readable");
  ok(g.availableCount(10) == 10, "10 written, 10 readable");
  ok(g.availableCount(5120) == 5120, "exactly full");
  ok(g.availableCount(5121) == 5057,
     "wrapped write reflects the sector erased before it refilled");
  ok(g.availableCount(5184) == 5120, "capacity returns when wrapped sector refills");
  ok(g.availableCount(99999) == 5087,
     "long-running device reports physically retained records");
  ok(g.oldestIndex(10) == 0, "under capacity, oldest is 0");
  ok(g.oldestIndex(5120) == 0, "exactly full, oldest is 0");
  ok(g.oldestIndex(5121) == 64, "wrapped first write erases one old sector");
  ok(g.oldestIndex(5184) == 64, "oldest remains after wrapped sector refills");
  ok(g.oldestIndex(5185) == 128, "next sector erase advances oldest");
  ok(g.oldestIndex(6000) == 896, "oldest accounts for sector erase boundary");

  printf("\nNo aliasing across a full pass\n");
  std::set<uint32_t> seen;
  for (uint32_t i = 0; i < g.totalRecords; ++i) seen.insert(g.offsetFor(i));
  ok(seen.size() == g.totalRecords, "every record maps to a unique offset");
  ok(*seen.rbegin() == 0x50000 - 64, "last offset is the final record slot");

  printf("\nEvery record is erased exactly once per pass\n");
  uint32_t erases = 0;
  for (uint32_t i = 0; i < g.totalRecords; ++i)
    if (g.startsNewSector(i)) ++erases;
  ok(erases == g.totalRecords / DATALOG_RECORDS_PER_SECTOR,
     "one erase per sector per pass (80)");

  printf("\nRetention at real usage rates\n");
  struct { const char* label; double perDay; } rates[] = {
      {"home, 3 loads/week", 3.0 / 7.0},
      {"heavy home, 2/day", 2.0},
      {"laundromat, 20/day", 20.0},
      {"busy laundromat, 40/day", 40.0}};
  for (auto& r : rates) {
    double days = g.totalRecords / r.perDay;
    printf("        %-26s %6.0f days (%.1f years)\n", r.label, days, days / 365);
  }
  ok(g.totalRecords / 20.0 > 200, "laundromat retention exceeds 200 days");

  printf("\n  %s (%d failures)\n\n", fails ? "FAILED" : "ALL PASSED", fails);
  return fails ? 1 : 0;
}
