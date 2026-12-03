#pragma once
#include <mbedtls/x509_crt.h>
typedef struct { int dummy; } mbedtls_x509write_csr;
void mbedtls_x509write_csr_init(mbedtls_x509write_csr*);
void mbedtls_x509write_csr_free(mbedtls_x509write_csr*);
void mbedtls_x509write_csr_set_key(mbedtls_x509write_csr*, mbedtls_pk_context*);
void mbedtls_x509write_csr_set_md_alg(mbedtls_x509write_csr*, mbedtls_md_type_t);
int mbedtls_x509write_csr_set_subject_name(mbedtls_x509write_csr*, const char*);
int mbedtls_x509write_csr_set_subject_alternative_name(
    mbedtls_x509write_csr*, const mbedtls_x509_san_list*);
int mbedtls_x509write_csr_pem(mbedtls_x509write_csr*, unsigned char*, size_t);
