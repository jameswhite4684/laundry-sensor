#pragma once

#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "health/datalog.h"

namespace laundry {

inline bool validFeedbackTopic(const char* topic) {
  if (!topic || !topic[0]) return false;
  for (const char* p = topic; *p; ++p) {
    if (!( (*p >= '0' && *p <= '9') || (*p >= 'a' && *p <= 'z') ||
           (*p >= 'A' && *p <= 'Z') || *p == '_' || *p == '-')) return false;
  }
  return true;
}

inline bool parseFeedbackPayload(const char* payload, size_t length,
                                 uint32_t& seq, uint16_t& flags) {
  if (!payload || length < 3) return false;

  size_t colon = 0;
  while (colon < length && payload[colon] >= '0' && payload[colon] <= '9')
    ++colon;
  if (colon == 0 || colon >= length || payload[colon] != ':') return false;

  uint32_t parsedSeq = 0;
  for (size_t i = 0; i < colon; ++i) {
    const uint32_t digit = static_cast<uint32_t>(payload[i] - '0');
    if (parsedSeq > (UINT32_MAX - digit) / 10u) return false;
    parsedSeq = parsedSeq * 10u + digit;
  }

  const char* tag = payload + colon + 1;
  const size_t tagLength = length - colon - 1;
  uint16_t parsedFlags = 0;
  if (tagLength == 11 && memcmp(tag, "false_alarm", 11) == 0) {
    parsedFlags = DL_FLAG_FALSE_ALARM;
  } else if (tagLength == 9 && memcmp(tag, "confirmed", 9) == 0) {
    parsedFlags = DL_FLAG_CONFIRMED;
  } else if (tagLength == 6 && memcmp(tag, "missed", 6) == 0) {
    parsedFlags = DL_FLAG_MISSED;
  } else if (tagLength == 11 && memcmp(tag, "fault_found", 11) == 0) {
    parsedFlags = DL_FLAG_FAULT_FOUND;
  } else {
    return false;
  }

  seq = parsedSeq;
  flags = parsedFlags;
  return true;
}

inline bool readJsonString(const char* json, size_t length, size_t& pos,
                           char* out, size_t capacity) {
  if (pos >= length || json[pos++] != '"' || capacity == 0) return false;
  size_t written = 0;
  while (pos < length) {
    char ch = json[pos++];
    if (ch == '"') {
      out[written] = '\0';
      return true;
    }
    if (ch == '\\') {
      if (pos >= length) return false;
      ch = json[pos++];
      switch (ch) {
        case '"': case '\\': case '/': break;
        case 'b': ch = '\b'; break;
        case 'f': ch = '\f'; break;
        case 'n': ch = '\n'; break;
        case 'r': ch = '\r'; break;
        case 't': ch = '\t'; break;
        default: return false;
      }
    } else if (static_cast<uint8_t>(ch) < 0x20) {
      return false;
    }
    if (written + 1 >= capacity) return false;
    out[written++] = ch;
  }
  return false;
}

inline void skipJsonSpace(const char* json, size_t length, size_t& pos) {
  while (pos < length &&
         (json[pos] == ' ' || json[pos] == '\t' ||
          json[pos] == '\r' || json[pos] == '\n')) {
    ++pos;
  }
}

inline bool skipJsonString(const char* json, size_t length, size_t& pos) {
  if (pos >= length || json[pos++] != '"') return false;
  while (pos < length) {
    const char ch = json[pos++];
    if (ch == '"') return true;
    if (ch == '\\') {
      if (pos >= length) return false;
      const char escaped = json[pos++];
      if (escaped == 'u') {
        if (length - pos < 4) return false;
        pos += 4;
      } else if (escaped != '"' && escaped != '\\' && escaped != '/' &&
                 escaped != 'b' && escaped != 'f' && escaped != 'n' &&
                 escaped != 'r' && escaped != 't') {
        return false;
      }
    } else if (static_cast<uint8_t>(ch) < 0x20) {
      return false;
    }
  }
  return false;
}

inline bool skipJsonValue(const char* json, size_t length, size_t& pos) {
  if (pos >= length) return false;
  if (json[pos] == '"') return skipJsonString(json, length, pos);
  if (json[pos] != '{' && json[pos] != '[') {
    while (pos < length && json[pos] != ',' && json[pos] != '}' &&
           json[pos] != ']' && json[pos] != '\r' && json[pos] != '\n') {
      ++pos;
    }
    return true;
  }

  const char opening = json[pos++];
  const char closing = opening == '{' ? '}' : ']';
  uint8_t depth = 1;
  while (pos < length && depth) {
    if (json[pos] == '"') {
      if (!skipJsonString(json, length, pos)) return false;
    } else {
      if (json[pos] == opening) ++depth;
      if (json[pos] == closing) --depth;
      ++pos;
    }
  }
  return depth == 0;
}

inline bool jsonStringField(const char* json, size_t length,
                            const char* wanted, char* out, size_t capacity) {
  size_t pos = 0;
  skipJsonSpace(json, length, pos);
  if (pos >= length || json[pos++] != '{') return false;

  while (pos < length) {
    skipJsonSpace(json, length, pos);
    if (pos < length && json[pos] == '}') return false;

    char key[24];
    if (!readJsonString(json, length, pos, key, sizeof(key))) return false;
    skipJsonSpace(json, length, pos);
    if (pos >= length || json[pos++] != ':') return false;
    skipJsonSpace(json, length, pos);

    if (strcmp(key, wanted) == 0) {
      return readJsonString(json, length, pos, out, capacity);
    }
    if (!skipJsonValue(json, length, pos)) return false;
    skipJsonSpace(json, length, pos);
    if (pos < length && json[pos] == ',') {
      ++pos;
      continue;
    }
    return false;
  }
  return false;
}

inline bool parseNtfyFeedbackLine(const char* json, size_t length,
                                 char* messageId, size_t idCapacity,
                                 char* message, size_t messageCapacity) {
  return jsonStringField(json, length, "id", messageId, idCapacity) &&
         jsonStringField(json, length, "message", message, messageCapacity);
}

inline bool buildFeedbackActions(const char* server, const char* topic,
                                 uint32_t seq, char* out, size_t capacity) {
  if (!server || !server[0] || !validFeedbackTopic(topic) || !out ||
      capacity == 0)
    return false;
  for (const char* p = server; *p; ++p) {
    if (*p == '\r' || *p == '\n' || *p == ';' || *p == ',') return false;
  }

  const size_t serverLength = strlen(server);
  const bool hasTrailingSlash = server[serverLength - 1] == '/';
  char url[128];
  const int urlLength =
      snprintf(url, sizeof(url), "%s%s%s-fb", server,
               hasTrailingSlash ? "" : "/", topic);
  if (urlLength < 0 || static_cast<size_t>(urlLength) >= sizeof(url))
    return false;

  const int written = snprintf(
      out, capacity,
      "http, False alarm, %s, body=%lu:false_alarm, clear=true; "
      "http, Looks right, %s, body=%lu:confirmed, clear=true",
      url, static_cast<unsigned long>(seq), url,
      static_cast<unsigned long>(seq));
  return written >= 0 && static_cast<size_t>(written) < capacity;
}

}  // namespace laundry
