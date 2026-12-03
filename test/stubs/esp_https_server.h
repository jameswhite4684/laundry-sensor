#pragma once
#include <esp_err.h>
#include <stddef.h>
#include <stdint.h>
#include <sys/types.h>
// Signatures from esp_http_server.h / esp_https_server.h. Note httpd_resp_send
// takes ssize_t, not size_t -- reproduced exactly so a mismatch is caught here.
typedef void* httpd_handle_t;
#include <http_parser.h>
typedef enum http_method httpd_method_t;
typedef struct httpd_req {
  httpd_handle_t handle;
  int method;
  const char uri[512];
  size_t content_len;
  void* aux;
  void* user_ctx;
} httpd_req_t;
typedef struct {
  const char* uri;
  httpd_method_t method;
  esp_err_t (*handler)(httpd_req_t* r);
  void* user_ctx;
} httpd_uri_t;
typedef void (*httpd_work_fn_t)(void* arg);
typedef struct {
  uint16_t max_uri_handlers;
  uint16_t max_open_sockets;
  size_t stack_size;
  bool lru_purge_enable;
  uint16_t server_port;
  uint16_t ctrl_port;
  int recv_wait_timeout;
  int send_wait_timeout;
} httpd_config_t;
typedef enum {
  ESP_TLS_VER_ANY = 0,
  ESP_TLS_VER_TLS_1_2 = 1,
  ESP_TLS_VER_TLS_1_3 = 2,
  ESP_TLS_VER_TLS_MAX
} esp_tls_proto_ver_t;
typedef struct {
  httpd_config_t httpd;
  const uint8_t* servercert;
  size_t servercert_len;
  const uint8_t* prvtkey_pem;
  size_t prvtkey_len;
  uint16_t port_secure;
  esp_tls_proto_ver_t tls_version;
  const int* ciphersuites_list;
} httpd_ssl_config_t;
#define HTTPD_SSL_CONFIG_DEFAULT() httpd_ssl_config_t{}
#define HTTPD_DEFAULT_CONFIG() httpd_config_t{}
#define HTTPD_RESP_USE_STRLEN -1
typedef enum {
  HTTPD_500_INTERNAL_SERVER_ERROR, HTTPD_501_METHOD_NOT_IMPLEMENTED,
  HTTPD_505_VERSION_NOT_SUPPORTED, HTTPD_400_BAD_REQUEST,
  HTTPD_401_UNAUTHORIZED, HTTPD_403_FORBIDDEN, HTTPD_404_NOT_FOUND,
  HTTPD_405_METHOD_NOT_ALLOWED, HTTPD_408_REQ_TIMEOUT,
  HTTPD_411_LENGTH_REQUIRED, HTTPD_413_CONTENT_TOO_LARGE,
  HTTPD_431_REQ_HDR_FIELDS_TOO_LARGE
} httpd_err_code_t;
esp_err_t httpd_ssl_start(httpd_handle_t* h, httpd_ssl_config_t* c);
esp_err_t httpd_ssl_stop(httpd_handle_t h);
esp_err_t httpd_start(httpd_handle_t* h, const httpd_config_t* c);
esp_err_t httpd_stop(httpd_handle_t h);
esp_err_t httpd_register_uri_handler(httpd_handle_t h, const httpd_uri_t* u);
esp_err_t httpd_queue_work(httpd_handle_t h, httpd_work_fn_t work, void* arg);
esp_err_t httpd_req_async_handler_begin(httpd_req_t* r, httpd_req_t** out);
esp_err_t httpd_req_async_handler_complete(httpd_req_t* r);
esp_err_t httpd_resp_send(httpd_req_t* r, const char* buf, ssize_t len);
esp_err_t httpd_resp_send_chunk(httpd_req_t* r, const char* buf, ssize_t len);
esp_err_t httpd_resp_sendstr(httpd_req_t* r, const char* str);
esp_err_t httpd_resp_sendstr_chunk(httpd_req_t* r, const char* str);
esp_err_t httpd_resp_set_type(httpd_req_t* r, const char* type);
esp_err_t httpd_resp_set_status(httpd_req_t* r, const char* status);
esp_err_t httpd_resp_set_hdr(httpd_req_t* r, const char* f, const char* v);
esp_err_t httpd_resp_send_err(httpd_req_t* r, httpd_err_code_t e, const char* m);
esp_err_t httpd_req_get_hdr_value_str(httpd_req_t* r, const char* f, char* v, size_t n);
size_t httpd_req_get_hdr_value_len(httpd_req_t* r, const char* f);
int httpd_req_recv(httpd_req_t* r, char* buf, size_t n);
// Query-string reader. esp_http_server has no form-body parser, so settings
// writes arrive as query parameters even on POST -- see settings_api.h.
size_t httpd_req_get_url_query_len(httpd_req_t* r);
esp_err_t httpd_req_get_url_query_str(httpd_req_t* r, char* buf, size_t n);
esp_err_t httpd_query_key_value(const char* q, const char* k, char* v, size_t n);
esp_err_t httpd_resp_send_500(httpd_req_t* r);
esp_err_t httpd_resp_send_404(httpd_req_t* r);
esp_err_t httpd_resp_send_408(httpd_req_t* r);
esp_err_t httpd_sess_trigger_close(httpd_handle_t h, int sock);
