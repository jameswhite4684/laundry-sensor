#pragma once
#include <Arduino.h>
#include <functional>
#include <http_parser.h>
typedef enum http_method HTTPMethod;
typedef enum { UPLOAD_FILE_START, UPLOAD_FILE_WRITE, UPLOAD_FILE_END,
               UPLOAD_FILE_ABORTED } HTTPUploadStatus;
struct HTTPUpload {
  HTTPUploadStatus status;
  String filename;
  size_t totalSize;
  size_t currentSize;
  uint8_t* buf;
};
// Signatures copied from ESP32 Arduino core WebServer.h. send_P's 4-arg form
// takes a size_t length; the 3-arg form is NUL-terminated. Getting these wrong
// is precisely what this stub exists to catch.
class WebServer {
 public:
  typedef std::function<void(void)> THandlerFunction;
  WebServer(int = 80) {}
  void begin() {}
  void begin(uint16_t) {}
  void stop() {}
  void close() {}
  void handleClient() {}
  void on(const String&, THandlerFunction) {}
  void on(const String&, HTTPMethod, THandlerFunction) {}
  void on(const String&, HTTPMethod, THandlerFunction, THandlerFunction) {}
  void onNotFound(THandlerFunction) {}
  void send(int, const char* = nullptr, const String& = String()) {}
  void send(int, const char*, const char*) {}
  void send_P(int, PGM_P, PGM_P) {}
  void send_P(int, PGM_P, PGM_P, size_t) {}
  void sendHeader(const String&, const String&, bool = false) {}
  void setContentLength(size_t) {}
  void sendContent(const String&) {}
  void sendContent(const char*, size_t) {}
  String arg(const String&) { return String(); }
  String arg(int) { return String(); }
  bool hasArg(const String&) { return false; }
  int args() { return 0; }
  String uri() { return String(); }
  HTTPMethod method() { return HTTP_GET; }
  void on(const char* u, HTTPMethod m, THandlerFunction f) { on(String(u), m, f); }
  void on(const char* u, HTTPMethod m, THandlerFunction f, THandlerFunction g) { on(String(u), m, f, g); }
  void on(const char* u, THandlerFunction f) { on(String(u), f); }
  HTTPUpload& upload() { static HTTPUpload u{}; return u; }
  String header(const String&) { return String(); }
  bool authenticate(const char*, const char*) { return true; }
  void requestAuthentication(int = 0, const char* = nullptr, const String& = String()) {}
  size_t streamFile(void*, const String&) { return 0; }
  void* client() { return nullptr; }
};
