#pragma once
#include <stddef.h>
#include <stdint.h>

typedef int32_t psa_status_t;
typedef uint32_t psa_key_id_t;
typedef struct { uint32_t values[4]; } psa_key_attributes_t;

#define PSA_SUCCESS ((psa_status_t)0)
#define PSA_KEY_ATTRIBUTES_INIT {{0, 0, 0, 0}}
#define PSA_ECC_FAMILY_SECP_R1 ((uint32_t)0x12)
#define PSA_KEY_TYPE_ECC_KEY_PAIR(curve) ((uint32_t)(0x7100 | (curve)))
#define PSA_KEY_TYPE_HMAC ((uint32_t)0x1100)
#define PSA_KEY_USAGE_SIGN_HASH ((uint32_t)0x00001000)
#define PSA_KEY_USAGE_SIGN_MESSAGE ((uint32_t)0x00000400)
#define PSA_KEY_USAGE_EXPORT ((uint32_t)0x00000001)
#define PSA_ALG_SHA_256 ((uint32_t)0x02000009)
#define PSA_ALG_ECDSA(hash) ((uint32_t)(0x06000600 | (hash)))
#define PSA_ALG_HMAC(hash) ((uint32_t)(0x03800000 | (hash)))

static inline void psa_set_key_type(psa_key_attributes_t*, uint32_t) {}
static inline void psa_set_key_bits(psa_key_attributes_t*, size_t) {}
static inline void psa_set_key_usage_flags(psa_key_attributes_t*, uint32_t) {}
static inline void psa_set_key_algorithm(psa_key_attributes_t*, uint32_t) {}
static inline void psa_reset_key_attributes(psa_key_attributes_t*) {}

psa_status_t psa_crypto_init(void);
psa_status_t psa_generate_key(const psa_key_attributes_t*, psa_key_id_t*);
psa_status_t psa_destroy_key(psa_key_id_t);
psa_status_t psa_import_key(const psa_key_attributes_t*, const uint8_t*, size_t,
                            psa_key_id_t*);
psa_status_t psa_mac_compute(psa_key_id_t, uint32_t, const uint8_t*, size_t,
                             uint8_t*, size_t, size_t*);
psa_status_t psa_hash_compute(uint32_t, const uint8_t*, size_t, uint8_t*, size_t,
                              size_t*);
