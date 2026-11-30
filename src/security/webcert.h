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

namespace laundry {

// Fixed window. Deliberately not "now" +/- something -- see trap 2 above.
static const char* const CERT_NOT_BEFORE = "20200101000000";
static const char* const CERT_NOT_AFTER  = "20500101000000";

// A SHA-256 fingerprint rendered as AA:BB:CC:... is 32*3 bytes minus the last
// colon, plus the terminator.
static const size_t FINGERPRINT_STR_LEN = 32 * 3;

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
#include <mbedtls/ctr_drbg.h>
#include <mbedtls/ecp.h>
#include <mbedtls/entropy.h>
#include <mbedtls/pk.h>
#include <mbedtls/sha256.h>
#include <mbedtls/x509_crt.h>

#include "core/settings.h"

namespace laundry {

class WebCert {
 public:
  // Loads the stored certificate, generating one if this is the first boot.
  // Returns false only if generation failed, in which case the caller must not
  // start the TLS server -- falling back to plaintext silently would be worse
  // than not serving at all.
  bool begin(Preferences* prefs) {
    prefs_ = prefs;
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
    save();
    return true;
  }

  const char* certPem() const { return cert_.c_str(); }
  const char* keyPem() const { return key_.c_str(); }
  const char* fingerprint() const { return fingerprint_; }
  bool ready() const { return cert_.length() > 0 && key_.length() > 0; }

  // Called only from the factory-reset path. Ownership has changed, so the old
  // trust relationship SHOULD break -- a new owner inheriting the previous
  // owner's trusted certificate is precisely the situation we do not want.
  void forget() {
    if (prefs_) {
      prefs_->remove("certpem");
      prefs_->remove("keypem");
    }
    cert_ = "";
    key_ = "";
    fingerprint_[0] = '\0';
    Serial.println("[cert] certificate cleared, a new one will be generated");
  }

 private:
  bool load() {
    if (!prefs_) return false;
    cert_ = prefs_->getString("certpem", "");
    key_ = prefs_->getString("keypem", "");
    if (cert_.length() == 0 || key_.length() == 0) return false;
    return computeFingerprint();
  }

  void save() {
    if (!prefs_) return;
    prefs_->putString("certpem", cert_);
    prefs_->putString("keypem", key_);
  }

  bool generate() {
    mbedtls_pk_context key;
    mbedtls_entropy_context entropy;
    mbedtls_ctr_drbg_context drbg;
    mbedtls_x509write_cert crt;

    mbedtls_pk_init(&key);
    mbedtls_entropy_init(&entropy);
    mbedtls_ctr_drbg_init(&drbg);
    mbedtls_x509write_crt_init(&crt);

    bool ok = false;
    // Big enough for a P-256 key and certificate in PEM. Heap, not stack -- the
    // Arduino loop task stack would not survive 4 KB of locals here.
    char* buf = (char*)malloc(4096);

    do {
      if (!buf) break;

      char seed[48];
      snprintf(seed, sizeof(seed), "laundry-cert-%s", deviceId());
      if (mbedtls_ctr_drbg_seed(&drbg, mbedtls_entropy_func, &entropy,
                                (const unsigned char*)seed, strlen(seed)) != 0)
        break;

      // EC, not RSA. See trap 1 in the header comment.
      if (mbedtls_pk_setup(&key, mbedtls_pk_info_from_type(MBEDTLS_PK_ECKEY)) != 0)
        break;
      if (mbedtls_ecp_gen_key(MBEDTLS_ECP_DP_SECP256R1, mbedtls_pk_ec(key),
                              mbedtls_ctr_drbg_random, &drbg) != 0)
        break;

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
      if (mbedtls_x509write_crt_pem(&crt, (unsigned char*)buf, 4096,
                                    mbedtls_ctr_drbg_random, &drbg) != 0)
        break;
      cert_ = String(buf);

      ok = computeFingerprint();
    } while (0);

    if (buf) free(buf);
    mbedtls_x509write_crt_free(&crt);
    mbedtls_ctr_drbg_free(&drbg);
    mbedtls_entropy_free(&entropy);
    mbedtls_pk_free(&key);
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
    mbedtls_x509_crt parsed;
    mbedtls_x509_crt_init(&parsed);
    bool ok = false;
    if (mbedtls_x509_crt_parse(&parsed, (const unsigned char*)cert_.c_str(),
                               cert_.length() + 1) == 0) {
      uint8_t digest[32];
#if MBEDTLS_VERSION_MAJOR >= 3
      if (mbedtls_sha256(parsed.raw.p, parsed.raw.len, digest, 0) == 0)
#else
      if (mbedtls_sha256_ret(parsed.raw.p, parsed.raw.len, digest, 0) == 0)
#endif
        ok = formatFingerprint(digest, sizeof(digest), fingerprint_,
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
