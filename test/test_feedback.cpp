#include "health/feedback.h"
#include "health/datalog.h"
#include "esp_partition.h"
#include "Preferences.h"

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

static void testFeedbackPayloadParsing() {
  uint32_t seq = 999;
  uint16_t flags = 0;
  const char* payload = "4294967295:false_alarm";
  check(parseFeedbackPayload(payload, strlen(payload), seq, flags) &&
            seq == UINT32_MAX && flags == DL_FLAG_FALSE_ALARM,
        "parses maximum sequence and false_alarm tag");

  payload = "42:confirmed";
  check(parseFeedbackPayload(payload, strlen(payload), seq, flags) &&
            seq == 42 && flags == DL_FLAG_CONFIRMED,
        "parses confirmed tag");
  payload = "7:missed";
  check(parseFeedbackPayload(payload, strlen(payload), seq, flags) &&
            seq == 7 && flags == DL_FLAG_MISSED,
        "parses missed tag for the GUI path");
  payload = "8:fault_found";
  check(parseFeedbackPayload(payload, strlen(payload), seq, flags) &&
            seq == 8 && flags == DL_FLAG_FAULT_FOUND,
        "parses fault_found tag");

  const char* invalid[] = {
      "", "1", ":confirmed", "1:unknown", "1:confirmedx",
      "4294967296:missed", "-1:missed", "1:missed\n", "1:confirmed:extra"};
  for (size_t i = 0; i < sizeof(invalid) / sizeof(invalid[0]); ++i) {
    check(!parseFeedbackPayload(invalid[i], strlen(invalid[i]), seq, flags),
          "rejects malformed or out-of-range feedback payload");
  }
}

static void testNtfyLineParsing() {
  const char* line =
      "{\"id\":\"AbC123\",\"time\":1730000000,\"event\":\"message\","
      "\"topic\":\"washer-fb\",\"message\":\"12:false_alarm\","
      "\"attachment\":{\"name\":\"ignored\"}}";
  char id[32];
  char message[48];
  uint32_t seq = 0;
  uint16_t flags = 0;
  check(parseNtfyFeedbackLine(line, strlen(line), id, sizeof(id),
                              message, sizeof(message)) &&
            strcmp(id, "AbC123") == 0 &&
            parseFeedbackPayload(message, strlen(message), seq, flags) &&
            seq == 12 && flags == DL_FLAG_FALSE_ALARM,
        "extracts ntfy id and feedback body from JSON Lines");
  const char* nonString = "{\"id\":\"x\",\"message\":12}";
  check(!parseNtfyFeedbackLine(nonString, strlen(nonString),
                               id, sizeof(id), message, sizeof(message)),
        "rejects a non-string ntfy message");
  const char* missingMessage = "{\"id\":\"x\"}";
  check(!parseNtfyFeedbackLine(missingMessage, strlen(missingMessage),
                               id, sizeof(id), message, sizeof(message)),
        "rejects a ntfy line without a message field");
}

static void testActionHeader() {
  char actions[512];
  check(buildFeedbackActions("https://ntfy.sh", "topic", 23,
                             actions, sizeof(actions)),
        "builds ntfy action header");
  check(strstr(actions,
               "http, False alarm, https://ntfy.sh/topic-fb, "
               "body=23:false_alarm, clear=true") != nullptr &&
            strstr(actions,
                   "http, Looks right, https://ntfy.sh/topic-fb, "
                   "body=23:confirmed, clear=true") != nullptr,
        "actions publish the cycle seq and label to the derived topic");
  check(strstr(actions, "token") == nullptr,
        "action header contains no authentication token");
  check(buildFeedbackActions("https://ntfy.example/", "topic", 2,
                             actions, sizeof(actions)) &&
            strstr(actions, "https://ntfy.example/topic-fb") != nullptr,
        "action URL avoids a duplicate slash");
  check(!buildFeedbackActions("https://ntfy.sh", "topic", 2,
                              actions, 8),
        "rejects an undersized action buffer");
  check(!buildFeedbackActions("https://ntfy.sh", "topic;X: y", 2,
                              actions, sizeof(actions)),
        "rejects action-topic header injection characters");
  check(!buildFeedbackActions("https://ntfy.sh\r\nX-Test: yes", "topic", 2,
                              actions, sizeof(actions)),
        "rejects action-server header injection characters");
}

static CycleRecord makeRecord() {
  CycleRecord record = {};
  record.epoch = 1800000000;
  record.uptimeSec = 1200;
  record.durationSec = 900;
  record.machineType = 2;
  record.dutyProfile = 1;
  record.battPct = 80;
  return record;
}

static void testMarkBySequence() {
  resetFakeEspPartition();
  Preferences prefs;
  DataLog log;
  check(log.begin(&prefs), "datalog starts with a flash-backed test partition");

  CycleRecord first = makeRecord();
  CycleRecord second = makeRecord();
  check(log.append(first, log.nextSequence()) &&
            log.append(second, log.nextSequence()),
        "writes two v3 records");
  check(first.seq == 0 && second.seq == 1,
        "append returns the assigned cycle sequences");

  check(log.markBySeq(0, DL_FLAG_FALSE_ALARM),
        "marks a requested older record by sequence");
  check(log.markBySeq(0, DL_FLAG_FALSE_ALARM),
        "reapplying a label is idempotent on flash");
  check(log.markBySeq(0, DL_FLAG_CONFIRMED),
        "additional feedback labels can be added without an erase");

  CycleRecord readFirst = {};
  CycleRecord readSecond = {};
  check(log.read(0, readFirst) &&
            (readFirst.flags & DL_FLAG_FALSE_ALARM) != 0 &&
            (readFirst.flags & DL_FLAG_CONFIRMED) != 0,
        "marked record decodes both feedback flags");
  check(log.read(1, readSecond) &&
            (readSecond.flags & DL_FEEDBACK_FLAG_MASK) == 0,
        "marking a sequence leaves other records unchanged");
  check(!log.markBySeq(0, DL_FLAG_SPECTRAL_VALID),
        "rejects attempts to mutate non-feedback flags");

  bool appended = true;
  for (uint32_t i = 2; i < 129; ++i) {
    CycleRecord record = makeRecord();
    appended = log.append(record, log.nextSequence()) && appended;
  }
  check(appended, "writes records while advancing test ring");
  check(!log.markBySeq(0, DL_FLAG_MISSED),
        "returns false when the target sequence has aged out");
  check(log.markBySeq(64, DL_FLAG_MISSED),
        "marks the oldest record that remains in the ring");
}

int main() {
  std::printf("\n=== ground-truth feedback ===\n\n");
  testFeedbackPayloadParsing();
  testNtfyLineParsing();
  testActionHeader();
  testMarkBySequence();
  std::printf("\n%d checks, %d failures\n", checks, failures);
  return failures ? 1 : 0;
}
