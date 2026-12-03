// webcert.h - The device's own TLS certificate, generated once and never rotated.
//
// WHY SELF-SIGNED AT ALL
// ---------------------
// No public CA will issue a certificate for 192.168.1.42 or for a .local name.
// Let's Encrypt needs a public domain and a validation endpoint, which means a
// server we operate -- and SECURITY.md argues at length that the product must not
// depend on one. That leaves self-signed, which is what every other local IoT
// device does: routers, NAS boxes, printers, hubs.
//
// WHY IT IS GENERATED ONCE AND NEVER RENEWED
// ------------------------------------------
// This is the part that is counter-intuitive, so it is worth stating plainly.
//
// Self-signed security rests entirely on TRUST ON FIRST USE. The customer clicks
// through one warning, the browser remembers THAT certificate, and if anyone later
// substitutes their own, the browser raises a fresh warning. That warning is the
// entire MITM detector.
//
// Auto-renewal destroys it. Rotating on a schedule produces the same fresh warning
// routinely, on our own timetable, which teaches the customer that new warnings are
// normal maintenance. An attacker's certificate then looks exactly like a renewal.
// We would be spending effort to remove our only defence.
//
// Auto-renewal is correct for CA-issued certificates -- short lifetimes limit the
// damage from a stolen key, and renewal is invisible because the chain stays
// trusted. Neither property exists here. There is no chain. The user IS the trust
// store, and a trust store you rewrite every ninety days is not a trust store.
//
// So: generate once at first boot, 30-year validity, regenerate ONLY on factory
// reset -- where ownership has genuinely changed and the old trust SHOULD break.
//
// TWO TRAPS THIS AVOIDS
// ---------------------
// 1. ECDSA P-256, not RSA-2048. RSA keygen on a C6 takes tens of seconds to
//    minutes, which is a dreadful first-boot experience and expensive on battery.
//    EC keygen is comfortably under a second.
//
// 2. The validity window is HARD-CODED, not derived from the clock. There is no
//    RTC and SNTP may not have run when this first executes. A certificate
//    generated from a 1970 clock is either already expired or expires in 2000,
//    and the failure looks like a TLS bug rather than a clock bug.

#pragma once

#include <stddef.h>
#include <stdint.h>
#include <string.h>

namespace laundry {

// Fixed window. Deliberately not "now" +/- something -- see trap 2 above.
static const char* const CERT_NOT_BEFORE = "20200101000000";
static const char* const CERT_NOT_AFTER  = "20500101000000";

// A SHA-256 fingerprint rendered as AA:BB:CC:... is 32*3 bytes minus the last
// colon, plus the terminator.
static const size_t FINGERPRINT_STR_LEN = 32 * 3;

inline bool validCertificateFqdn(const char* hostname) {
  if (!hostname) return false;
  const size_t length = strlen(hostname);
  if (length < 3 || length > 253) return false;

  size_t labelLength = 0;
  size_t labelCount = 0;
  bool lastLabelHasLetter = false;
  for (size_t i = 0; i <= length; ++i) {
    const char c = hostname[i];
    if (c == '.' || c == '\0') {
      if (labelLength == 0 || labelLength > 63 ||
          hostname[i - labelLength] == '-' || hostname[i - 1] == '-') {
        return false;
      }
      ++labelCount;
      labelLength = 0;
      if (c == '\0') break;
      lastLabelHasLetter = false;
      continue;
    }
    if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
          (c >= '0' && c <= '9') || c == '-')) {
      return false;
    }
    if (labelCount > 0 && ((c >= 'a' && c <= 'z') ||
                           (c >= 'A' && c <= 'Z'))) {
      lastLabelHasLetter = true;
    }
    ++labelLength;
  }
  return labelCount >= 2 && lastLabelHasLetter;
}

// Render a SHA-256 digest as colon-separated uppercase hex, the form browsers
// show in their certificate viewers. Kept free of any ESP dependency so it can be
// tested on a PC -- a fingerprint the customer is asked to compare against a
// browser dialog has to be formatted exactly right or the whole verification step
// is worse than useless.
//
// Returns false if the output buffer is too small, writing nothing.
inline bool formatFingerprint(const uint8_t* sha256, size_t digestLen, char* out,
                              size_t outLen) {
  if (!sha256 || !out) return false;
  if (digestLen != 32) return false;
  if (outLen < FINGERPRINT_STR_LEN) return false;

  static const char* hex = "0123456789ABCDEF";
  size_t w = 0;
  for (size_t i = 0; i < digestLen; ++i) {
    if (i) out[w++] = ':';
    out[w++] = hex[(sha256[i] >> 4) & 0x0F];
    out[w++] = hex[sha256[i] & 0x0F];
  }
  out[w] = '\0';
  return true;
}

// Compare a fingerprint a human or a script supplied against the real one,
// tolerating the formatting differences people actually produce: lower case,
// spaces instead of colons, or no separators at all. Returns true only if every
// hex nibble matches in order.
//
// Case-insensitive by design. This compares a PUBLIC value -- a certificate
// fingerprint is not a secret, so there is no timing side channel worth
// defending, unlike the token comparison in provision.h.
inline bool fingerprintsEqual(const char* a, const char* b) {
  if (!a || !b) return false;
  auto nextNibble = [](const char*& p) -> int {
    while (*p == ':' || *p == ' ' || *p == '-') ++p;
    const char c = *p;
    if (c == '\0') return -1;
    ++p;
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -2;  // junk
  };
  for (;;) {
    const int x = nextNibble(a);
    const int y = nextNibble(b);
    if (x == -2 || y == -2) return false;
    if (x != y) return false;
    if (x == -1) return true;  // both ended together
  }
}

}  // namespace laundry

// ---------------------------------------------------------------------------
// Device side. Guarded so the formatting above stays PC-testable.
// ---------------------------------------------------------------------------
#ifdef ARDUINO

#include <Arduino.h>
#include <Preferences.h>
#include <mbedtls/md.h>
#include <mbedtls/pk.h>
#include <mbedtls/version.h>
#include <mbedtls/x509_crt.h>
#include <mbedtls/x509_csr.h>
#include <psa/crypto.h>

#include "core/settings.h"

namespace laundry {

class WebCert {
 public:
  enum class CsrResult { Ok, InvalidFqdn, CryptoError, StorageError };
  enum class InstallResult {
    Ok,
    NoPendingCsr,
    InvalidCertificate,
    KeyMismatch,
    StorageError
  };

  static const size_t MAX_CERTIFICATE_CHAIN_BYTES = 4096;
  static const size_t MAX_PRIVATE_KEY_BYTES = 1024;
  static const size_t MAX_CSR_BYTES = 2048;

  // Loads the stored certificate, generating one if this is the first boot.
  // Returns false only if generation failed, in which case the caller must not
  // start the TLS server -- falling back to plaintext silently would be worse
  // than not serving at all.
  bool begin(Preferences* prefs) {
    prefs_ = prefs;
    if (prefs_ && prefs_->getBytesLength("tlsbndl") > 0) {
      if (!loadActive()) {
        Serial.println("[cert] stored custom certificate is invalid; refusing TLS");
        return false;
      }
      Serial.printf("[cert] loaded custom certificate, fingerprint %s\n",
                    fingerprint_);
      return true;
    }
    if (load()) {
      Serial.printf("[cert] loaded, fingerprint %s\n", fingerprint_);
      return true;
    }
    Serial.println("[cert] no certificate stored, generating (once)");
    const uint32_t t0 = millis();
    if (!generate()) {
      Serial.println("[cert] GENERATION FAILED - TLS server will not start");
      return false;
    }
    Serial.printf("[cert] generated in %lu ms\n", (unsigned long)(millis() - t0));
    Serial.printf("[cert] fingerprint %s\n", fingerprint_);
    Serial.println("[cert] this will not change again unless factory reset");
    if (!save()) {
      Serial.println("[cert] could not persist certificate; refusing TLS");
      return false;
    }
    return true;
  }

  const char* certPem() const { return cert_.c_str(); }
  const char* keyPem() const { return key_.c_str(); }
  const char* fingerprint() const { return fingerprint_; }
  bool ready() const { return cert_.length() > 0 && key_.length() > 0; }

  CsrResult createCsr(const char* hostname, char* output, size_t outputSize) {
    if (!validCertificateFqdn(hostname) || !output || outputSize == 0)
      return CsrResult::InvalidFqdn;

    mbedtls_pk_context key;
    mbedtls_x509write_csr csr;
    mbedtls_pk_init(&key);
    mbedtls_x509write_csr_init(&csr);

    char* keyPem = (char*)malloc(MAX_PRIVATE_KEY_BYTES);
    char* csrPem = (char*)malloc(MAX_CSR_BYTES);
    psa_key_id_t keyId = 0;
    CsrResult result = CsrResult::CryptoError;
    do {
      if (!keyPem || !csrPem) break;
      if (!generateP256Key(key, keyId)) break;
      memset(keyPem, 0, MAX_PRIVATE_KEY_BYTES);
      if (mbedtls_pk_write_key_pem(&key, (unsigned char*)keyPem,
                                   MAX_PRIVATE_KEY_BYTES) != 0)
        break;

      char subject[258];
      snprintf(subject, sizeof(subject), "CN=%s", hostname);
      mbedtls_x509write_csr_set_key(&csr, &key);
      mbedtls_x509write_csr_set_md_alg(&csr, MBEDTLS_MD_SHA256);
      if (mbedtls_x509write_csr_set_subject_name(&csr, subject) != 0) break;
      mbedtls_x509_san_list san = {};
      san.node.type = MBEDTLS_X509_SAN_DNS_NAME;
      san.node.san.unstructured_name.p = (unsigned char*)hostname;
      san.node.san.unstructured_name.len = strlen(hostname);
      if (mbedtls_x509write_csr_set_subject_alternative_name(&csr, &san) != 0)
        break;
      memset(csrPem, 0, MAX_CSR_BYTES);
      if (mbedtls_x509write_csr_pem(&csr, (unsigned char*)csrPem,
                                    MAX_CSR_BYTES) != 0)
        break;
      const size_t csrLength = strlen(csrPem);
      if (csrLength + 1 > outputSize) break;
      if (!storePair("csrpnd", "CSR1", hostname, keyPem, 253,
                     MAX_PRIVATE_KEY_BYTES)) {
        result = CsrResult::StorageError;
        break;
      }
      memcpy(output, csrPem, csrLength + 1);
      result = CsrResult::Ok;
    } while (0);

    if (keyPem) {
      memset(keyPem, 0, MAX_PRIVATE_KEY_BYTES);
      free(keyPem);
    }
    if (csrPem) free(csrPem);
    mbedtls_x509write_csr_free(&csr);
    mbedtls_pk_free(&key);
    if (keyId) psa_destroy_key(keyId);
    return result;
  }

  InstallResult installCertificate(const char* pem, size_t pemLength) {
    if (!prefs_ || !pem || pemLength == 0 ||
        pemLength > MAX_CERTIFICATE_CHAIN_BYTES ||
        memchr(pem, '\0', pemLength) != nullptr ||
        strncmp(pem, "-----BEGIN CERTIFICATE-----", 27) != 0) {
      return InstallResult::InvalidCertificate;
    }

    String hostname;
    String pendingKey;
    if (!loadPair("csrpnd", "CSR1", hostname, pendingKey, 253,
                  MAX_PRIVATE_KEY_BYTES)) {
      return InstallResult::NoPendingCsr;
    }
    char* chain = (char*)malloc(pemLength + 1);
    if (!chain) return InstallResult::StorageError;
    memcpy(chain, pem, pemLength);
    chain[pemLength] = '\0';

    InstallResult result = InstallResult::InvalidCertificate;
    bool keyMismatch = false;
    if (validateCertificate(chain, pendingKey.c_str(), hostname.c_str(),
                            keyMismatch)) {
      const String previousCert = cert_;
      const String previousKey = key_;
      char previousFingerprint[FINGERPRINT_STR_LEN];
      memcpy(previousFingerprint, fingerprint_, sizeof(previousFingerprint));
      cert_ = chain;
      key_ = pendingKey;
      if (!computeFingerprint()) {
        cert_ = previousCert;
        key_ = previousKey;
        memcpy(fingerprint_, previousFingerprint, sizeof(fingerprint_));
      } else if (!storePair("tlsbndl", "TLS1", chain, pendingKey.c_str(),
                            MAX_CERTIFICATE_CHAIN_BYTES,
                            MAX_PRIVATE_KEY_BYTES)) {
        cert_ = previousCert;
        key_ = previousKey;
        memcpy(fingerprint_, previousFingerprint, sizeof(fingerprint_));
        result = InstallResult::StorageError;
      } else {
        prefs_->remove("certpem");
        prefs_->remove("keypem");
        if (!prefs_->remove("csrpnd"))
          Serial.println("[cert] warning: pending CSR key cleanup failed");
        Serial.printf("[cert] custom certificate installed, fingerprint %s\n",
                      fingerprint_);
        result = InstallResult::Ok;
      }
    } else if (keyMismatch) {
      result = InstallResult::KeyMismatch;
    }
    memset(chain, 0, pemLength);
    free(chain);
    return result;
  }

  // Called only from the factory-reset path. Ownership has changed, so the old
  // trust relationship SHOULD break -- a new owner inheriting the previous
  // owner's trusted certificate is precisely the situation we do not want.
  void forget() {
    if (prefs_) {
      prefs_->remove("certpem");
      prefs_->remove("keypem");
      prefs_->remove("tlsbndl");
      prefs_->remove("csrpnd");
    }
    cert_ = "";
    key_ = "";
    fingerprint_[0] = '\0';
    Serial.println("[cert] certificate cleared, a new one will be generated");
  }

 private:
  static bool generateP256Key(mbedtls_pk_context& key, psa_key_id_t& keyId) {
    if (psa_crypto_init() != PSA_SUCCESS) return false;
    psa_key_attributes_t attributes = PSA_KEY_ATTRIBUTES_INIT;
    psa_set_key_type(&attributes,
                     PSA_KEY_TYPE_ECC_KEY_PAIR(PSA_ECC_FAMILY_SECP_R1));
    psa_set_key_bits(&attributes, 256);
    psa_set_key_usage_flags(&attributes,
                            PSA_KEY_USAGE_SIGN_HASH | PSA_KEY_USAGE_EXPORT);
    psa_set_key_algorithm(&attributes, PSA_ALG_ECDSA(PSA_ALG_SHA_256));
    const psa_status_t generated = psa_generate_key(&attributes, &keyId);
    psa_reset_key_attributes(&attributes);
    if (generated != PSA_SUCCESS) return false;
    if (mbedtls_pk_wrap_psa(&key, keyId) != 0) {
      psa_destroy_key(keyId);
      keyId = 0;
      return false;
    }
    return true;
  }

  static bool equalHostname(const unsigned char* a, size_t aLength,
                            const char* b) {
    const size_t bLength = strlen(b);
    if (aLength != bLength) return false;
    for (size_t i = 0; i < aLength; ++i) {
      char x = (char)a[i], y = b[i];
      if (x >= 'A' && x <= 'Z') x = (char)(x - 'A' + 'a');
      if (y >= 'A' && y <= 'Z') y = (char)(y - 'A' + 'a');
      if (x != y) return false;
    }
    return true;
  }

  bool validateCertificate(const char* pem, const char* keyPem,
                           const char* hostname, bool& keyMismatch) {
    keyMismatch = false;
    if (psa_crypto_init() != PSA_SUCCESS) return false;
    mbedtls_x509_crt chain;
    mbedtls_pk_context key;
    mbedtls_x509_crt_init(&chain);
    mbedtls_pk_init(&key);
    bool valid = false;
    do {
      const size_t pemLength = strlen(pem);
      if (mbedtls_x509_crt_parse(
              &chain, (const unsigned char*)pem, pemLength + 1) != 0)
        break;
#if MBEDTLS_VERSION_MAJOR >= 4
      if (mbedtls_pk_parse_key(&key, (const unsigned char*)keyPem,
                               strlen(keyPem) + 1, nullptr, 0) != 0)
        break;
#elif MBEDTLS_VERSION_MAJOR >= 3
      if (mbedtls_pk_parse_key(&key, (const unsigned char*)keyPem,
                               strlen(keyPem) + 1, nullptr, 0, nullptr,
                               nullptr) != 0)
        break;
#else
      if (mbedtls_pk_parse_key(&key, (const unsigned char*)keyPem,
                               strlen(keyPem) + 1, nullptr, 0) != 0)
        break;
#endif
      if (mbedtls_pk_check_pair(&chain.pk, &key) != 0) {
        keyMismatch = true;
        break;
      }
      if (hostname) {
        bool sanMatches = false;
        for (mbedtls_x509_sequence* san = &chain.subject_alt_names;
             san && san->buf.p; san = san->next) {
          mbedtls_x509_subject_alternative_name parsed = {};
          if (mbedtls_x509_parse_subject_alt_name(&san->buf, &parsed) == 0) {
            if (parsed.type == MBEDTLS_X509_SAN_DNS_NAME &&
                equalHostname(parsed.san.unstructured_name.p,
                              parsed.san.unstructured_name.len, hostname)) {
              sanMatches = true;
            }
            mbedtls_x509_free_subject_alt_name(&parsed);
          }
        }
        if (!sanMatches) {
          break;
        }
      }
      valid = true;
    } while (0);
    mbedtls_pk_free(&key);
    mbedtls_x509_crt_free(&chain);
    return valid;
  }

  static bool encodePair(const char* magic, const char* first,
                        const char* second, size_t maxFirst, size_t maxSecond,
                        uint8_t*& record, size_t& recordLength) {
    if (!magic || !first || !second) return false;
    const size_t firstLength = strlen(first) + 1;
    const size_t secondLength = strlen(second) + 1;
    if (firstLength > maxFirst + 1 || secondLength > maxSecond + 1 ||
        firstLength > 65535 || secondLength > 65535)
      return false;
    recordLength = 8 + firstLength + secondLength;
    record = (uint8_t*)malloc(recordLength);
    if (!record) return false;
    memcpy(record, magic, 4);
    record[4] = (uint8_t)(firstLength & 0xFF);
    record[5] = (uint8_t)(firstLength >> 8);
    record[6] = (uint8_t)(secondLength & 0xFF);
    record[7] = (uint8_t)(secondLength >> 8);
    memcpy(record + 8, first, firstLength);
    memcpy(record + 8 + firstLength, second, secondLength);
    return true;
  }

  bool storePair(const char* key, const char* magic, const char* first,
                 const char* second, size_t maxFirst, size_t maxSecond) {
    if (!prefs_) return false;
    uint8_t* record = nullptr;
    size_t recordLength = 0;
    if (!encodePair(magic, first, second, maxFirst, maxSecond, record,
                    recordLength))
      return false;
    const size_t written = prefs_->putBytes(key, record, recordLength);
    memset(record, 0, recordLength);
    free(record);
    return written == recordLength;
  }

  bool loadPair(const char* key, const char* magic, String& first,
                String& second, size_t maxFirst, size_t maxSecond) {
    if (!prefs_) return false;
    const size_t recordLength = prefs_->getBytesLength(key);
    if (recordLength < 10 ||
        recordLength > 8 + maxFirst + maxSecond + 2)
      return false;
    uint8_t* record = (uint8_t*)malloc(recordLength);
    if (!record) return false;
    bool valid = false;
    if (prefs_->getBytes(key, record, recordLength) == recordLength &&
        memcmp(record, magic, 4) == 0) {
      const size_t firstLength =
          (size_t)record[4] | ((size_t)record[5] << 8);
      const size_t secondLength =
          (size_t)record[6] | ((size_t)record[7] << 8);
      if (firstLength > 0 && firstLength <= maxFirst + 1 &&
          secondLength > 0 && secondLength <= maxSecond + 1 &&
          8 + firstLength + secondLength == recordLength &&
          record[8 + firstLength - 1] == 0 &&
          record[recordLength - 1] == 0 &&
          memchr(record + 8, 0, firstLength - 1) == nullptr &&
          memchr(record + 8 + firstLength, 0, secondLength - 1) == nullptr) {
        first = String((const char*)record + 8);
        second = String((const char*)record + 8 + firstLength);
        valid = true;
      }
    }
    memset(record, 0, recordLength);
    free(record);
    return valid;
  }

  bool loadActive() {
    String chain, key;
    if (!loadPair("tlsbndl", "TLS1", chain, key, MAX_CERTIFICATE_CHAIN_BYTES,
                  MAX_PRIVATE_KEY_BYTES))
      return false;
    bool keyMismatch = false;
    if (!validateCertificate(chain.c_str(), key.c_str(), nullptr, keyMismatch) ||
        keyMismatch)
      return false;
    cert_ = chain;
    key_ = key;
    return computeFingerprint();
  }

  bool load() {
    if (!prefs_) return false;
    cert_ = prefs_->getString("certpem", "");
    key_ = prefs_->getString("keypem", "");
    if (cert_.length() == 0 || key_.length() == 0) return false;
    return computeFingerprint();
  }

  bool save() {
    if (!prefs_) return false;
    return prefs_->putString("certpem", cert_) == cert_.length() &&
           prefs_->putString("keypem", key_) == key_.length();
  }

  bool generate() {
    mbedtls_pk_context key;
    mbedtls_x509write_cert crt;

    mbedtls_pk_init(&key);
    mbedtls_x509write_crt_init(&crt);

    bool ok = false;
    psa_key_id_t keyId = 0;
    // Big enough for a P-256 key and certificate in PEM. Heap, not stack -- the
    // Arduino loop task stack would not survive 4 KB of locals here.
    char* buf = (char*)malloc(4096);

    do {
      if (!buf) break;
      if (!generateP256Key(key, keyId)) break;

      memset(buf, 0, 4096);
      if (mbedtls_pk_write_key_pem(&key, (unsigned char*)buf, 4096) != 0) break;
      key_ = String(buf);

      char cn[64];
      snprintf(cn, sizeof(cn), "CN=laundry-%s", deviceId());

      mbedtls_x509write_crt_set_subject_key(&crt, &key);
      mbedtls_x509write_crt_set_issuer_key(&crt, &key);  // self-signed
      if (mbedtls_x509write_crt_set_subject_name(&crt, cn) != 0) break;
      if (mbedtls_x509write_crt_set_issuer_name(&crt, cn) != 0) break;
      mbedtls_x509write_crt_set_md_alg(&crt, MBEDTLS_MD_SHA256);
      mbedtls_x509write_crt_set_version(&crt, MBEDTLS_X509_CRT_VERSION_3);
      if (mbedtls_x509write_crt_set_validity(&crt, CERT_NOT_BEFORE,
                                             CERT_NOT_AFTER) != 0)
        break;
      if (mbedtls_x509write_crt_set_basic_constraints(&crt, 0, -1) != 0) break;
      if (mbedtls_x509write_crt_set_subject_key_identifier(&crt) != 0) break;
      if (mbedtls_x509write_crt_set_authority_key_identifier(&crt) != 0) break;
      if (!setSerial(&crt)) break;

      memset(buf, 0, 4096);
      if (mbedtls_x509write_crt_pem(&crt, (unsigned char*)buf, 4096) != 0) break;
      cert_ = String(buf);

      ok = computeFingerprint();
    } while (0);

    if (buf) free(buf);
    mbedtls_x509write_crt_free(&crt);
    mbedtls_pk_free(&key);
    if (keyId) psa_destroy_key(keyId);
    if (!ok) {
      cert_ = "";
      key_ = "";
    }
    return ok;
  }

  // mbedTLS changed this call's signature between 2.x and 3.x. Both spellings are
  // compiled here so a platform bump does not break the build in a way that looks
  // like a certificate problem.
  bool setSerial(mbedtls_x509write_cert* crt) {
    uint8_t serial[16];
    uint64_t mac = ESP.getEfuseMac();
    memcpy(serial, &mac, sizeof(mac));
    memcpy(serial + 8, &mac, sizeof(mac));
    serial[0] |= 0x01;  // keep it positive
#if MBEDTLS_VERSION_MAJOR >= 3
    return mbedtls_x509write_crt_set_serial_raw(crt, serial, sizeof(serial)) == 0;
#else
    mbedtls_mpi s;
    mbedtls_mpi_init(&s);
    bool ok = mbedtls_mpi_read_binary(&s, serial, sizeof(serial)) == 0 &&
              mbedtls_x509write_crt_set_serial(crt, &s) == 0;
    mbedtls_mpi_free(&s);
    return ok;
#endif
  }

  // The fingerprint is taken over the DER form, which is what browsers hash and
  // display. Hashing the PEM text would produce a number that matches nothing the
  // customer can see, making the verification step in SETUP.md impossible.
  bool computeFingerprint() {
    if (psa_crypto_init() != PSA_SUCCESS) return false;
    mbedtls_x509_crt parsed;
    mbedtls_x509_crt_init(&parsed);
    bool ok = false;
    if (mbedtls_x509_crt_parse(&parsed, (const unsigned char*)cert_.c_str(),
                               cert_.length() + 1) == 0) {
      uint8_t digest[32];
      size_t digestLength = 0;
      if (psa_hash_compute(PSA_ALG_SHA_256, parsed.raw.p, parsed.raw.len,
                           digest, sizeof(digest), &digestLength) == PSA_SUCCESS)
        ok = formatFingerprint(digest, digestLength, fingerprint_,
                               sizeof(fingerprint_));
    }
    mbedtls_x509_crt_free(&parsed);
    return ok;
  }

  Preferences* prefs_ = nullptr;
  String cert_;
  String key_;
  char fingerprint_[FINGERPRINT_STR_LEN] = {0};
};

}  // namespace laundry

#endif  // ARDUINO
