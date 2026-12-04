// stubs.cpp - Definitions for the stub globals and functions.
//
// WHY THIS FILE EXISTS
// --------------------
// The headers here only DECLARE things. Compiling with -fsyntax-only was enough
// to catch typos and wrong signatures, and it missed an entire class of bug:
//
//     src/core/settings.h  declared  extern Settings settings;
//     nothing anywhere  defined  it
//
// Every translation unit saw the declaration and compiled cleanly. The 327-
// assertion suite passed. The stub type-check passed. It failed only when the
// real linker went looking for the storage:
//
//     undefined reference to `laundry::settings'
//
// A syntax check cannot catch a missing definition -- that is what a linker is
// for. So the firmware check now LINKS against these definitions, and an
// undefined reference fails the suite instead of waiting for hardware.
//
// These stubs are primarily for link checks. The partition functions below have
// a small flash-like backing store so datalog mutation tests can exercise 1->0
// writes and sector erases rather than accepting every write unconditionally.

#include <Adafruit_LIS3DH.h>
#include <Adafruit_MAX1704X.h>
#include <Arduino.h>
#include <DNSServer.h>
#include <HTTPClient.h>
#include <Preferences.h>
#include <PubSubClient.h>
#include <Update.h>
#include <WebServer.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <Wire.h>
#include <esp_https_server.h>
#include <esp_ota_ops.h>
#include <esp_partition.h>
#include <esp_sleep.h>
#include <mbedtls/ctr_drbg.h>
#include <mbedtls/entropy.h>
#include <mbedtls/md.h>
#include <mbedtls/pk.h>
#include <mbedtls/sha256.h>
#include <mbedtls/x509_crt.h>
#include <mbedtls/x509_csr.h>
#include <psa/crypto.h>

// ---- Arduino / ESP32 core globals ----------------------------------------
HardwareSerial Serial;
EspClass ESP;
WiFiClass WiFi;
UpdateClass Update;
TwoWire Wire;

// ---- ESP-IDF HTTP server --------------------------------------------------
esp_err_t httpd_ssl_start(httpd_handle_t*, httpd_ssl_config_t*) { return ESP_OK; }
esp_err_t httpd_ssl_stop(httpd_handle_t) { return ESP_OK; }
esp_err_t httpd_start(httpd_handle_t*, const httpd_config_t*) { return ESP_OK; }
esp_err_t httpd_stop(httpd_handle_t) { return ESP_OK; }
esp_err_t httpd_register_uri_handler(httpd_handle_t, const httpd_uri_t*) { return ESP_OK; }
esp_err_t httpd_queue_work(httpd_handle_t, httpd_work_fn_t, void*) { return ESP_OK; }
esp_err_t httpd_req_async_handler_begin(httpd_req_t* r, httpd_req_t** out) {
  if (!r || !out) return ESP_FAIL;
  *out = r;
  return ESP_OK;
}
esp_err_t httpd_req_async_handler_complete(httpd_req_t*) { return ESP_OK; }
esp_err_t httpd_resp_send(httpd_req_t*, const char*, ssize_t) { return ESP_OK; }
esp_err_t httpd_resp_send_chunk(httpd_req_t*, const char*, ssize_t) { return ESP_OK; }
esp_err_t httpd_resp_sendstr(httpd_req_t*, const char*) { return ESP_OK; }
esp_err_t httpd_resp_sendstr_chunk(httpd_req_t*, const char*) { return ESP_OK; }
esp_err_t httpd_resp_set_type(httpd_req_t*, const char*) { return ESP_OK; }
esp_err_t httpd_resp_set_status(httpd_req_t*, const char*) { return ESP_OK; }
esp_err_t httpd_resp_set_hdr(httpd_req_t*, const char*, const char*) { return ESP_OK; }
esp_err_t httpd_resp_send_err(httpd_req_t*, httpd_err_code_t, const char*) { return ESP_OK; }
esp_err_t httpd_resp_send_500(httpd_req_t*) { return ESP_OK; }
esp_err_t httpd_resp_send_404(httpd_req_t*) { return ESP_OK; }
esp_err_t httpd_resp_send_408(httpd_req_t*) { return ESP_OK; }
esp_err_t httpd_sess_trigger_close(httpd_handle_t, int) { return ESP_OK; }
esp_err_t httpd_req_get_hdr_value_str(httpd_req_t*, const char*, char* v, size_t n) {
  if (v && n) v[0] = '\0';
  return ESP_FAIL;                      // "header absent" is the useful default
}
size_t httpd_req_get_hdr_value_len(httpd_req_t*, const char*) { return 0; }
int httpd_req_recv(httpd_req_t*, char*, size_t) { return 0; }
esp_err_t httpd_req_get_url_query_str(httpd_req_t*, char*, size_t) { return ESP_FAIL; }
esp_err_t httpd_query_key_value(const char*, const char*, char*, size_t) { return ESP_FAIL; }

// ---- OTA / partitions -----------------------------------------------------
static esp_partition_t g_part = {ESP_PARTITION_TYPE_DATA,
                                 ESP_PARTITION_SUBTYPE_DATA_SPIFFS, 0,
                                 128 * 64, "spiffs", false};
const esp_partition_t* esp_ota_get_running_partition() { return &g_part; }
const esp_partition_t* esp_ota_get_next_update_partition(const esp_partition_t*) { return &g_part; }
const esp_partition_t* esp_ota_get_boot_partition() { return &g_part; }
esp_err_t esp_ota_begin(const esp_partition_t*, size_t, esp_ota_handle_t*) { return ESP_OK; }
esp_err_t esp_ota_write(esp_ota_handle_t, const void*, size_t) { return ESP_OK; }
esp_err_t esp_ota_end(esp_ota_handle_t) { return ESP_OK; }
esp_err_t esp_ota_set_boot_partition(const esp_partition_t*) { return ESP_OK; }
esp_err_t esp_ota_mark_app_valid_cancel_rollback() { return ESP_OK; }
esp_err_t esp_ota_mark_app_invalid_rollback_and_reboot() { return ESP_OK; }
esp_err_t esp_ota_get_state_partition(const esp_partition_t*, esp_ota_img_states_t* s) {
  if (s) *s = ESP_OTA_IMG_VALID;
  return ESP_OK;
}
static esp_app_desc_t g_desc{};
const esp_app_desc_t* esp_app_get_description() { return &g_desc; }
static uint8_t g_partitionBytes[128 * 64];
static bool g_partitionInitialised = false;
static void initPartitionBytes() {
  if (!g_partitionInitialised) {
    memset(g_partitionBytes, 0xFF, sizeof(g_partitionBytes));
    g_partitionInitialised = true;
  }
}
void resetFakeEspPartition() {
  memset(g_partitionBytes, 0xFF, sizeof(g_partitionBytes));
  g_partitionInitialised = true;
}
const esp_partition_t* esp_partition_find_first(esp_partition_type_t type,
                                                esp_partition_subtype_t subtype,
                                                const char*) {
  initPartitionBytes();
  return type == g_part.type && subtype == g_part.subtype ? &g_part : nullptr;
}
esp_err_t esp_partition_read(const esp_partition_t* part, size_t offset,
                             void* data, size_t size) {
  initPartitionBytes();
  if (part != &g_part || !data || offset > sizeof(g_partitionBytes) ||
      size > sizeof(g_partitionBytes) - offset) return ESP_ERR_INVALID_ARG;
  memcpy(data, g_partitionBytes + offset, size);
  return ESP_OK;
}
esp_err_t esp_partition_write(const esp_partition_t* part, size_t offset,
                              const void* data, size_t size) {
  initPartitionBytes();
  if (part != &g_part || !data || offset > sizeof(g_partitionBytes) ||
      size > sizeof(g_partitionBytes) - offset) return ESP_ERR_INVALID_ARG;
  const uint8_t* source = static_cast<const uint8_t*>(data);
  for (size_t i = 0; i < size; ++i) {
    if ((g_partitionBytes[offset + i] & source[i]) != source[i]) return ESP_FAIL;
  }
  for (size_t i = 0; i < size; ++i) g_partitionBytes[offset + i] &= source[i];
  return ESP_OK;
}
esp_err_t esp_partition_erase_range(const esp_partition_t* part, size_t offset,
                                    size_t size) {
  initPartitionBytes();
  if (part != &g_part || offset > sizeof(g_partitionBytes) ||
      size > sizeof(g_partitionBytes) - offset) return ESP_ERR_INVALID_ARG;
  memset(g_partitionBytes + offset, 0xFF, size);
  return ESP_OK;
}

#include <driver/rtc_io.h>
#include <esp_timer.h>

// ---- Deep sleep -----------------------------------------------------------
esp_err_t esp_sleep_enable_timer_wakeup(uint64_t) { return ESP_OK; }
esp_err_t esp_sleep_enable_ext0_wakeup(gpio_num_t, int) { return ESP_OK; }
esp_err_t esp_sleep_enable_ext1_wakeup(uint64_t, esp_sleep_ext1_wakeup_mode_t) { return ESP_OK; }
esp_err_t esp_sleep_enable_ext1_wakeup_io(uint64_t, esp_sleep_ext1_wakeup_mode_t) { return ESP_OK; }
esp_err_t rtc_gpio_pullup_en(gpio_num_t) { return ESP_OK; }
esp_err_t rtc_gpio_pullup_dis(gpio_num_t) { return ESP_OK; }
esp_err_t rtc_gpio_pulldown_en(gpio_num_t) { return ESP_OK; }
esp_err_t rtc_gpio_pulldown_dis(gpio_num_t) { return ESP_OK; }
esp_err_t esp_sleep_enable_gpio_wakeup() { return ESP_OK; }
esp_err_t esp_deep_sleep_enable_gpio_wakeup(uint64_t, esp_deepsleep_gpio_wake_up_mode_t) { return ESP_OK; }
int64_t esp_timer_get_time(void) {
  static int64_t t = 0;
  t += 1000000;  // one second per call; see esp_timer.h
  return t;
}

esp_err_t esp_deep_sleep_start() { return ESP_OK; }
esp_err_t esp_light_sleep_start() { return ESP_OK; }
esp_sleep_wakeup_cause_t esp_sleep_get_wakeup_cause() { return ESP_SLEEP_WAKEUP_TIMER; }
uint64_t esp_sleep_get_ext1_wakeup_status() { return 0; }
esp_err_t gpio_wakeup_enable(gpio_num_t, int) { return ESP_OK; }
esp_err_t gpio_hold_en(gpio_num_t) { return ESP_OK; }
esp_err_t gpio_deep_sleep_hold_en() { return ESP_OK; }

// ---- mbedTLS --------------------------------------------------------------
void mbedtls_sha256_init(mbedtls_sha256_context*) {}
void mbedtls_sha256_free(mbedtls_sha256_context*) {}
int mbedtls_sha256_starts(mbedtls_sha256_context*, int) { return 0; }
int mbedtls_sha256_update(mbedtls_sha256_context*, const unsigned char*, size_t) { return 0; }
int mbedtls_sha256_finish(mbedtls_sha256_context*, unsigned char*) { return 0; }
int mbedtls_sha256(const unsigned char*, size_t, unsigned char*, int) { return 0; }
int mbedtls_sha256_ret(const unsigned char*, size_t, unsigned char*, int) { return 0; }
void mbedtls_md_init(mbedtls_md_context_t*) {}
void mbedtls_md_free(mbedtls_md_context_t*) {}
static mbedtls_md_info_t g_md{};
const mbedtls_md_info_t* mbedtls_md_info_from_type(mbedtls_md_type_t) { return &g_md; }
int mbedtls_md_setup(mbedtls_md_context_t*, const mbedtls_md_info_t*, int) { return 0; }
int mbedtls_md_hmac_starts(mbedtls_md_context_t*, const unsigned char*, size_t) { return 0; }
int mbedtls_md_hmac_update(mbedtls_md_context_t*, const unsigned char*, size_t) { return 0; }
int mbedtls_md_hmac_finish(mbedtls_md_context_t*, unsigned char*) { return 0; }
void mbedtls_entropy_init(mbedtls_entropy_context*) {}
void mbedtls_entropy_free(mbedtls_entropy_context*) {}
int mbedtls_entropy_func(void*, unsigned char*, size_t) { return 0; }
void mbedtls_ctr_drbg_init(mbedtls_ctr_drbg_context*) {}
void mbedtls_ctr_drbg_free(mbedtls_ctr_drbg_context*) {}
int mbedtls_ctr_drbg_seed(mbedtls_ctr_drbg_context*, int (*)(void*, unsigned char*, size_t),
                          void*, const unsigned char*, size_t) { return 0; }
int mbedtls_ctr_drbg_random(void*, unsigned char*, size_t) { return 0; }
void mbedtls_pk_init(mbedtls_pk_context*) {}
void mbedtls_pk_free(mbedtls_pk_context*) {}
static int g_pk_info = 0;
const void* mbedtls_pk_info_from_type(mbedtls_pk_type_t) { return &g_pk_info; }
int mbedtls_pk_setup(mbedtls_pk_context*, const void*) { return 0; }
int mbedtls_pk_write_key_pem(mbedtls_pk_context*, unsigned char* b, size_t n) {
  if (b && n) b[0] = '\0';
  return 0;
}
int mbedtls_pk_parse_key(mbedtls_pk_context*, const unsigned char*, size_t,
                         const unsigned char*, size_t) { return 0; }
int mbedtls_pk_check_pair(const mbedtls_pk_context*,
                          const mbedtls_pk_context*) { return 0; }
int mbedtls_pk_wrap_psa(mbedtls_pk_context*, uint32_t) { return 0; }
int mbedtls_ecp_gen_key(mbedtls_ecp_group_id, void*,
                        int (*)(void*, unsigned char*, size_t), void*) { return 0; }
static int g_ec = 0;
void* mbedtls_pk_ec(const mbedtls_pk_context&) { return &g_ec; }
void mbedtls_x509write_crt_init(mbedtls_x509write_cert*) {}
void mbedtls_x509write_crt_free(mbedtls_x509write_cert*) {}
void mbedtls_x509write_crt_set_version(mbedtls_x509write_cert*, int) {}
void mbedtls_x509write_crt_set_md_alg(mbedtls_x509write_cert*, mbedtls_md_type_t) {}
void mbedtls_x509write_crt_set_subject_key(mbedtls_x509write_cert*, mbedtls_pk_context*) {}
void mbedtls_x509write_crt_set_issuer_key(mbedtls_x509write_cert*, mbedtls_pk_context*) {}
int mbedtls_x509write_crt_set_subject_name(mbedtls_x509write_cert*, const char*) { return 0; }
int mbedtls_x509write_crt_set_issuer_name(mbedtls_x509write_cert*, const char*) { return 0; }
int mbedtls_x509write_crt_set_validity(mbedtls_x509write_cert*, const char*, const char*) { return 0; }
int mbedtls_x509write_crt_set_basic_constraints(mbedtls_x509write_cert*, int, int) { return 0; }
int mbedtls_x509write_crt_set_subject_alternative_name(mbedtls_x509write_cert*, const void*) { return 0; }
int mbedtls_x509write_crt_set_serial(mbedtls_x509write_cert*, const mbedtls_mpi*) { return 0; }
int mbedtls_x509write_crt_set_serial_raw(mbedtls_x509write_cert*, unsigned char*, size_t) { return 0; }
int mbedtls_x509write_crt_set_subject_key_identifier(mbedtls_x509write_cert*) { return 0; }
int mbedtls_x509write_crt_set_authority_key_identifier(mbedtls_x509write_cert*) { return 0; }
int mbedtls_x509write_crt_set_key_usage(mbedtls_x509write_cert*, unsigned int) { return 0; }
int mbedtls_x509write_crt_set_ns_cert_type(mbedtls_x509write_cert*, unsigned char) { return 0; }
int mbedtls_x509write_crt_set_extension(mbedtls_x509write_cert*, const char*, size_t,
                                        int, const unsigned char*, size_t) { return 0; }
int mbedtls_x509write_crt_pem(mbedtls_x509write_cert*, unsigned char* b, size_t n) {
  if (b && n) b[0] = '\0';
  return 0;
}
void mbedtls_mpi_init(mbedtls_mpi*) {}
void mbedtls_mpi_free(mbedtls_mpi*) {}
int mbedtls_mpi_read_string(mbedtls_mpi*, int, const char*) { return 0; }
int mbedtls_mpi_read_binary(mbedtls_mpi*, const unsigned char*, size_t) { return 0; }
int mbedtls_mpi_fill_random(mbedtls_mpi*, size_t,
                            int (*)(void*, unsigned char*, size_t), void*) { return 0; }
void mbedtls_x509_crt_init(mbedtls_x509_crt*) {}
void mbedtls_x509_crt_free(mbedtls_x509_crt*) {}
int mbedtls_x509_crt_parse(mbedtls_x509_crt*, const unsigned char*, size_t) { return 0; }
int mbedtls_x509_parse_subject_alt_name(
    const mbedtls_x509_buf*, mbedtls_x509_subject_alternative_name*) { return 0; }
void mbedtls_x509_free_subject_alt_name(
    mbedtls_x509_subject_alternative_name*) {}
void mbedtls_x509write_csr_init(mbedtls_x509write_csr*) {}
void mbedtls_x509write_csr_free(mbedtls_x509write_csr*) {}
void mbedtls_x509write_csr_set_key(mbedtls_x509write_csr*, mbedtls_pk_context*) {}
void mbedtls_x509write_csr_set_md_alg(mbedtls_x509write_csr*, mbedtls_md_type_t) {}
int mbedtls_x509write_csr_set_subject_name(mbedtls_x509write_csr*, const char*) {
  return 0;
}
int mbedtls_x509write_csr_set_subject_alternative_name(
    mbedtls_x509write_csr*, const mbedtls_x509_san_list*) { return 0; }
int mbedtls_x509write_csr_pem(mbedtls_x509write_csr*, unsigned char* b, size_t n) {
  if (b && n) b[0] = '\0';
  return 0;
}
psa_status_t psa_crypto_init() { return PSA_SUCCESS; }
psa_status_t psa_generate_key(const psa_key_attributes_t*, psa_key_id_t* key) {
  if (key) *key = 1;
  return key ? PSA_SUCCESS : -1;
}
psa_status_t psa_destroy_key(psa_key_id_t) { return PSA_SUCCESS; }
psa_status_t psa_import_key(const psa_key_attributes_t*, const uint8_t*, size_t,
                            psa_key_id_t* key) {
  if (key) *key = 1;
  return key ? PSA_SUCCESS : -1;
}
psa_status_t psa_mac_compute(psa_key_id_t, uint32_t, const uint8_t*, size_t,
                             uint8_t* output, size_t outputSize,
                             size_t* outputLength) {
  if (!output || outputSize < 32 || !outputLength) return -1;
  memset(output, 0, 32);
  *outputLength = 32;
  return PSA_SUCCESS;
}
psa_status_t psa_hash_compute(uint32_t, const uint8_t*, size_t, uint8_t*,
                              size_t, size_t* length) {
  if (length) *length = 32;
  return PSA_SUCCESS;
}

// ---------------------------------------------------------------------------
// ESP-IDF symbols used by main.cpp but absent on the host build.
//
// gpio_hold_dis   releases pad latches left by deep sleep (setup())
// esp_reset_reason distinguishes a deep-sleep wake from a cold boot, which
//                 governs diag-ring capture and the retained-log dump
// esp_log_level_set silences the IDF's I2C error spam
//
// esp_reset_reason returns ESP_RST_POWERON so host tests see a cold boot --
// the path that captures the full banner, which is what the page and log tests
// exercise.
// ---------------------------------------------------------------------------
#include <driver/gpio.h>
#include <esp_log.h>
#include <esp_system.h>

esp_err_t gpio_hold_dis(gpio_num_t) { return 0; }
esp_reset_reason_t esp_reset_reason() { return ESP_RST_POWERON; }
uint32_t esp_get_free_heap_size() { return 200000; }
uint32_t esp_get_minimum_free_heap_size() { return 180000; }
void esp_log_level_set(const char*, esp_log_level_t) {}
size_t httpd_req_get_url_query_len(httpd_req_t*) { return 0; }
