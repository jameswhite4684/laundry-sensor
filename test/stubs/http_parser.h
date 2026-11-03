#pragma once
// The single method enum both HTTP stacks typedef from.
//
// This matters: on the ESP32 core, WebServer.h's HTTPMethod and
// esp_http_server.h's httpd_method_t are BOTH `typedef enum http_method`, so
// HTTP_GET is one symbol shared by both. Declaring two separate enums here --
// which is the obvious thing to do -- produces a symbol clash that does not
// exist on the real toolchain, and then invites "fixing" src/ to work around a
// problem the stub invented. Values follow http_parser's HTTP_METHOD_MAP.
enum http_method {
  HTTP_DELETE = 0,
  HTTP_GET = 1,
  HTTP_HEAD = 2,
  HTTP_POST = 3,
  HTTP_PUT = 4,
  HTTP_CONNECT = 5,
  HTTP_OPTIONS = 6,
  HTTP_TRACE = 7,
  HTTP_PATCH = 28,
  HTTP_ANY = 100
};
