#pragma once
#include <mbedtls/ecp.h>
#include <stddef.h>
typedef enum { MBEDTLS_PK_NONE = 0, MBEDTLS_PK_ECKEY = 2 } mbedtls_pk_type_t;
typedef struct { int dummy; } mbedtls_pk_context;
void mbedtls_pk_init(mbedtls_pk_context*);
void mbedtls_pk_free(mbedtls_pk_context*);
const void* mbedtls_pk_info_from_type(mbedtls_pk_type_t);
int mbedtls_pk_setup(mbedtls_pk_context*, const void*);
int mbedtls_pk_write_key_pem(mbedtls_pk_context*, unsigned char*, size_t);
int mbedtls_pk_parse_key(mbedtls_pk_context*, const unsigned char*, size_t,
                         const unsigned char*, size_t);
int mbedtls_pk_check_pair(const mbedtls_pk_context*, const mbedtls_pk_context*);
int mbedtls_pk_wrap_psa(mbedtls_pk_context*, uint32_t);
int mbedtls_ecp_gen_key(mbedtls_ecp_group_id, void*,
                        int (*)(void*, unsigned char*, size_t), void*);
void* mbedtls_pk_ec(const mbedtls_pk_context&);
