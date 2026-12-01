#pragma once
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <string>
#include <time.h>
#include <esp_random.h>

#if defined(_WIN32)
inline struct tm* gmtime_r(const time_t* value, struct tm* result) {
  return gmtime_s(result, value) == 0 ? result : nullptr;
}
#endif

#define PROGMEM
#define PGM_P const char*
#define F(x) x
#define CONTENT_LENGTH_UNKNOWN ((size_t)-1)
#define CONTENT_LENGTH_NOT_SET ((size_t)-2)
typedef unsigned char byte;
inline unsigned long millis() { return 0; }
inline unsigned long micros() { return 0; }
inline void delay(unsigned long) {}
inline void delayMicroseconds(unsigned int) {}
inline void yield() {}
// esp_attr.h in the real toolchain. RTC_DATA_ATTR keeps a variable in RTC memory
// across deep sleep, which is load-bearing in main.cpp -- on a PC it is a no-op.
#define RTC_DATA_ATTR
#define RTC_NOINIT_ATTR
#define IRAM_ATTR
#define DRAM_ATTR
// configTime comes in via the ESP32 core's time glue.
inline void configTime(long, int, const char*, const char* = nullptr,
                       const char* = nullptr) {}
inline void configTzTime(const char*, const char*, const char* = nullptr,
                         const char* = nullptr) {}
inline long random(long hi) { return hi ? 0 : 0; }
inline void pinMode(int, int) {}
inline int digitalRead(int) { return 0; }
inline void digitalWrite(int, int) {}
inline int analogRead(int) { return 0; }
#define INPUT 0
#define OUTPUT 1
#define INPUT_PULLUP 2
#define INPUT_PULLDOWN 3
#define HIGH 1
#define LOW 0
class String {
  std::string s_;
 public:
  String() {}
  String(const char* p) : s_(p ? p : "") {}
  String(const std::string& p) : s_(p) {}
  String(char c) : s_(1, c) {}
  String(int v) : s_(std::to_string(v)) {}
  String(unsigned v) : s_(std::to_string(v)) {}
  String(long v) : s_(std::to_string(v)) {}
  String(unsigned long v) : s_(std::to_string(v)) {}
  String(float v, int = 2) : s_(std::to_string(v)) {}
  String(double v, int = 2) : s_(std::to_string(v)) {}
  const char* c_str() const { return s_.c_str(); }
  size_t length() const { return s_.size(); }
  bool isEmpty() const { return s_.empty(); }
  void reserve(size_t n) { s_.reserve(n); }
  void clear() { s_.clear(); }
  int toInt() const { return s_.empty() ? 0 : atoi(s_.c_str()); }
  float toFloat() const { return s_.empty() ? 0.f : (float)atof(s_.c_str()); }
  double toDouble() const { return s_.empty() ? 0.0 : atof(s_.c_str()); }
  int indexOf(char c, size_t from = 0) const {
    auto i = s_.find(c, from); return i == std::string::npos ? -1 : (int)i; }
  int indexOf(const String& t, size_t from = 0) const {
    auto i = s_.find(t.s_, from); return i == std::string::npos ? -1 : (int)i; }
  int lastIndexOf(char c) const {
    auto i = s_.rfind(c); return i == std::string::npos ? -1 : (int)i; }
  String substring(size_t a) const { return String(s_.substr(a > s_.size() ? s_.size() : a)); }
  String substring(size_t a, size_t b) const {
    if (a > s_.size()) return String();
    return String(s_.substr(a, b > a ? b - a : 0)); }
  bool startsWith(const String& t) const { return s_.rfind(t.s_, 0) == 0; }
  bool endsWith(const String& t) const {
    return s_.size() >= t.s_.size() && s_.compare(s_.size()-t.s_.size(), t.s_.size(), t.s_) == 0; }
  void trim() {}
  void toLowerCase() {}
  void toUpperCase() {}
  void replace(const String&, const String&) {}
  bool equals(const String& t) const { return s_ == t.s_; }
  bool equalsIgnoreCase(const String&) const { return false; }
  char charAt(size_t i) const { return i < s_.size() ? s_[i] : 0; }
  char operator[](size_t i) const { return charAt(i); }
  String& operator+=(const String& t) { s_ += t.s_; return *this; }
  String& operator+=(const char* p) { if (p) s_ += p; return *this; }
  String& operator+=(char c) { s_ += c; return *this; }
  String& operator+=(int v) { s_ += std::to_string(v); return *this; }
  String& operator+=(unsigned v) { s_ += std::to_string(v); return *this; }
  String& operator+=(long v) { s_ += std::to_string(v); return *this; }
  String& operator+=(unsigned long v) { s_ += std::to_string(v); return *this; }
  String& operator+=(float v) { s_ += std::to_string(v); return *this; }
  String& operator+=(double v) { s_ += std::to_string(v); return *this; }
  friend String operator+(const String& a, const String& b) { return String(a.s_ + b.s_); }
  friend String operator+(const char* a, const String& b) { return String(std::string(a ? a : "") + b.s_); }
  friend String operator+(const String& a, const char* b) { return String(a.s_ + std::string(b ? b : "")); }
  friend String operator+(const String& a, char b) { return String(a.s_ + b); }
  friend bool operator==(const String& a, const String& b) { return a.s_ == b.s_; }
  friend bool operator==(const String& a, const char* b) { return a.s_ == std::string(b ? b : ""); }
  friend bool operator!=(const String& a, const String& b) { return !(a == b); }
  friend bool operator!=(const String& a, const char* b) { return !(a == b); }
  operator const std::string&() const { return s_; }
};
inline String operator+(char a, const String& b) { return String(std::string(1, a)) + b; }
class Print {
 public:
  int printf(const char*, ...) { return 0; }
  size_t print(const char*) { return 0; }
  size_t print(int) { return 0; }
  size_t println(const char*) { return 0; }
  size_t println(int) { return 0; }
  size_t println() { return 0; }
  size_t write(const uint8_t*, size_t) { return 0; }
};
class Stream : public Print {
 public:
  virtual int available() { return 0; }
  virtual int read() { return -1; }
  virtual int peek() { return -1; }
  size_t readBytes(uint8_t*, size_t) { return 0; }
  void setTimeout(unsigned long) {}
};
class HardwareSerial : public Stream {
 public:
  void begin(unsigned long) {}
  operator bool() const { return true; }
  int available() { return 0; }
  int read() { return -1; }
  void flush() {}
};
extern HardwareSerial Serial;

// Provided by the ESP32 core (via sys/string or newlib), and used by settings.h.
inline size_t strlcpy(char* d, const char* s, size_t n) {
  size_t sl = strlen(s);
  if (n) { size_t c = sl >= n ? n - 1 : sl; memcpy(d, s, c); d[c] = 0; }
  return sl;
}
inline size_t strlcat(char* d, const char* s, size_t n) {
  size_t dl = strnlen(d, n);
  if (dl == n) return dl + strlen(s);
  return dl + strlcpy(d + dl, s, n - dl);
}

class EspClass {
 public:
  void restart() {}
  uint32_t getFreeHeap() { return 100000; }
  uint32_t getMinFreeHeap() { return 90000; }
  uint32_t getHeapSize() { return 300000; }
  uint32_t getEfuseMac() { return 0; }
  const char* getSdkVersion() { return "stub"; }
  uint32_t getChipId() { return 0; }
};
extern EspClass ESP;
class WiFiClient {
 public:
  int connect(const char*, uint16_t) { return 1; }
  void stop() {}
  int available() { return 0; }
  int read() { return -1; }
  size_t write(const uint8_t*, size_t) { return 0; }
  operator bool() const { return true; }
  void setTimeout(uint32_t) {}
};
