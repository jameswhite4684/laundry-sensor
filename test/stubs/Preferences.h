#pragma once
#include <Arduino.h>
#include <cstring>
#include <map>
#include <string>
#include <vector>
class Preferences {
  std::map<std::string, std::vector<uint8_t>> data_;
 public:
  size_t failedByteWritesRemaining = 0;
  bool begin(const char*, bool = false) { return true; }
  void end() {}
  bool clear() { data_.clear(); return true; }
  bool remove(const char* key) { return data_.erase(key) != 0; }
  size_t putString(const char*, const char*) { return 0; }
  size_t putString(const char*, const String&) { return 0; }
  size_t getString(const char*, char*, size_t) { return 0; }
  String getString(const char*, const String& = String()) { return String(); }
  size_t putBytes(const char* key, const void* value, size_t length) {
    if (failedByteWritesRemaining) {
      --failedByteWritesRemaining;
      return 0;
    }
    if (!key || (!value && length)) return 0;
    auto& bytes = data_[key];
    bytes.resize(length);
    if (length) std::memcpy(bytes.data(), value, length);
    return length;
  }
  size_t getBytes(const char* key, void* value, size_t length) {
    if (!key || !value) return 0;
    auto it = data_.find(key);
    if (it == data_.end() || it->second.size() != length) return 0;
    if (length) std::memcpy(value, it->second.data(), length);
    return length;
  }
  size_t getBytesLength(const char* key) {
    auto it = key ? data_.find(key) : data_.end();
    return it == data_.end() ? 0 : it->second.size();
  }
  bool putBool(const char*, bool) { return true; }
  bool getBool(const char*, bool d = false) { return d; }
  size_t putUInt(const char* key, uint32_t value) {
    return putBytes(key, &value, sizeof(value));
  }
  uint32_t getUInt(const char* key, uint32_t d = 0) {
    uint32_t value = d;
    getBytes(key, &value, sizeof(value));
    return value;
  }
  size_t putInt(const char*, int32_t) { return 0; }
  int32_t getInt(const char*, int32_t d = 0) { return d; }
  size_t putUChar(const char*, uint8_t) { return 0; }
  uint8_t getUChar(const char*, uint8_t d = 0) { return d; }
  size_t putFloat(const char*, float) { return 0; }
  float getFloat(const char*, float d = 0) { return d; }
  bool isKey(const char* key) { return key && data_.find(key) != data_.end(); }
};
