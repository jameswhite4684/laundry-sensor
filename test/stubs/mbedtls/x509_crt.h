#pragma once
#include <mbedtls/md.h>
#include <mbedtls/pk.h>
#include <stddef.h>
#define MBEDTLS_X509_SAN_DNS_NAME 2
#define MBEDTLS_X509_CRT_VERSION_1 0
#define MBEDTLS_X509_CRT_VERSION_3 2
#define MBEDTLS_X509_MAX_DN_NAME_SIZE 256
typedef struct { int dummy; } mbedtls_x509write_cert;
typedef struct { int dummy; } mbedtls_mpi;
typedef struct { unsigned char* p; size_t len; } mbedtls_x509_buf;
typedef struct mbedtls_x509_sequence {
  mbedtls_x509_buf buf;
  struct mbedtls_x509_sequence* next;
} mbedtls_x509_sequence;
typedef struct {
  int type;
  union { mbedtls_x509_buf unstructured_name; } san;
} mbedtls_x509_subject_alternative_name;
typedef struct mbedtls_x509_san_list {
  mbedtls_x509_subject_alternative_name node;
  struct mbedtls_x509_san_list* next;
} mbedtls_x509_san_list;
typedef struct mbedtls_x509_crt {
  mbedtls_x509_buf raw;
  mbedtls_pk_context pk;
  mbedtls_x509_sequence subject_alt_names;
  struct mbedtls_x509_crt* next;
} mbedtls_x509_crt;
void mbedtls_x509write_crt_init(mbedtls_x509write_cert*);
void mbedtls_x509write_crt_free(mbedtls_x509write_cert*);
void mbedtls_x509write_crt_set_version(mbedtls_x509write_cert*, int);
void mbedtls_x509write_crt_set_md_alg(mbedtls_x509write_cert*, mbedtls_md_type_t);
void mbedtls_x509write_crt_set_subject_key(mbedtls_x509write_cert*, mbedtls_pk_context*);
void mbedtls_x509write_crt_set_issuer_key(mbedtls_x509write_cert*, mbedtls_pk_context*);
int mbedtls_x509write_crt_set_subject_name(mbedtls_x509write_cert*, const char*);
int mbedtls_x509write_crt_set_issuer_name(mbedtls_x509write_cert*, const char*);
int mbedtls_x509write_crt_set_validity(mbedtls_x509write_cert*, const char*, const char*);
int mbedtls_x509write_crt_set_basic_constraints(mbedtls_x509write_cert*, int, int);
int mbedtls_x509write_crt_set_subject_alternative_name(mbedtls_x509write_cert*, const void*);
int mbedtls_x509write_crt_set_serial(mbedtls_x509write_cert*, const mbedtls_mpi*);
int mbedtls_x509write_crt_set_serial_raw(mbedtls_x509write_cert*, unsigned char*, size_t);
int mbedtls_x509write_crt_pem(mbedtls_x509write_cert*, unsigned char*, size_t);
void mbedtls_mpi_init(mbedtls_mpi*);
void mbedtls_mpi_free(mbedtls_mpi*);
int mbedtls_mpi_read_string(mbedtls_mpi*, int, const char*);
int mbedtls_mpi_fill_random(mbedtls_mpi*, size_t,
                            int (*)(void*, unsigned char*, size_t), void*);
int mbedtls_x509write_crt_set_subject_key_identifier(mbedtls_x509write_cert*);
int mbedtls_x509write_crt_set_authority_key_identifier(mbedtls_x509write_cert*);
int mbedtls_x509write_crt_set_key_usage(mbedtls_x509write_cert*, unsigned int);
int mbedtls_x509write_crt_set_ns_cert_type(mbedtls_x509write_cert*, unsigned char);
int mbedtls_x509write_crt_set_extension(mbedtls_x509write_cert*, const char*,
                                        size_t, int, const unsigned char*, size_t);
int mbedtls_mpi_read_binary(mbedtls_mpi*, const unsigned char*, size_t);
void mbedtls_x509_crt_init(mbedtls_x509_crt*);
void mbedtls_x509_crt_free(mbedtls_x509_crt*);
int mbedtls_x509_crt_parse(mbedtls_x509_crt*, const unsigned char*, size_t);
int mbedtls_x509_parse_subject_alt_name(
    const mbedtls_x509_buf*, mbedtls_x509_subject_alternative_name*);
void mbedtls_x509_free_subject_alt_name(
    mbedtls_x509_subject_alternative_name*);
