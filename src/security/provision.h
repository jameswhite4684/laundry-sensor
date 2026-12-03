// provision.h - Device attestation and anti-downgrade.
//
// TWO PROBLEMS, BOTH ABOUT WHAT THE FIRMWARE WILL AGREE TO RUN ON
// ---------------------------------------------------------------
//
// 1. ANTI-DOWNGRADE. Signature checking stops anyone installing firmware you did
//    not write. It does NOT stop them installing an OLD build of yours. Once the
//    portal lets a customer upload a file, that matters: an attacker who reaches
//    a maintenance window could install last year's signed image with a known
//    bug in it. Fixed here with a monotonic version floor in NVS.
//
// 2. THIRD-PARTY HARDWARE. Your published, signed binary will run happily on any
//    ESP32-C6 anyone buys, which is fine for a hobbyist and not fine if someone
//    resells them as your product.
//
// BE CLEAR-EYED ABOUT WHAT ATTESTATION CAN AND CANNOT DO
// -----------------------------------------------------
// The token scheme below is HMAC(factory secret, device MAC). Because the
// factory secret must live inside the firmware to be checked, anyone who dumps
// flash from one genuine unit recovers it and can then mint tokens for any MAC.
// So this is a SPEED BUMP, not a wall. It is honest to call it that.
//
// What it does buy, which is not nothing:
//   - a casual cloner who flashes your public .bin gets a device that refuses
//     updates and reports itself as unattested
//   - every unit you sold is individually identifiable
//   - it costs one line at flash time and no hardware
//
// The real wall is the ESP32's HMAC peripheral with a READ-PROTECTED eFuse key:
// the key can be used by hardware but never read by software, so dumping flash
// gains nothing. See "Escalating to eFuse HMAC" at the bottom. That needs a
// permanent eFuse burn, which is why it is not the default.
//
// NO NETWORK IS INVOLVED, ANYWHERE
// -------------------------------
// The check is HMAC(secret, MAC) computed on the device and compared to a value
// in its own flash. It works in a basement with the router unplugged, and it
// works in ten years when you have moved on to something else.
//
// A phone-home license check would be strictly worse. It would buy revocation
// and unit counting, and cost the property that makes this product defensible:
// that it keeps working with no vendor alive behind it. Revocation is solved
// below without a server.
//
// FAIL SOFT, NOT HARD
// -------------------
// An unattested device keeps detecting laundry. It loses updates and flags
// itself over MQTT. This is deliberate: a hard refuse-to-boot means any bug in
// this check bricks paying customers' hardware, and the commercial leverage you
// actually want is "clones do not get updates or support" rather than "clones
// stop working" -- which would also make you the villain of a forum thread.

#pragma once

#include <Arduino.h>
#include <Preferences.h>
#include <mbedtls/md.h>
#include <mbedtls/version.h>
#if MBEDTLS_VERSION_MAJOR >= 4
#include <psa/crypto.h>
#endif

#include "core/config.h"
#include "core/settings.h"

namespace laundry {

// ---------------------------------------------------------------------------
// Version encoding for the downgrade floor
// ---------------------------------------------------------------------------
// "1.12.3" -> 1*1000000 + 12*1000 + 3. Monotonic and easy to eyeball in logs.
inline uint32_t versionToNumber(const char* v) {
  // These are `unsigned int` and NOT uint32_t on purpose. scanf's %u writes
  // through an `unsigned int*`, and on this target uint32_t is `unsigned long`
  // -- a different type of the same width. Passing a uint32_t* is undefined
  // behaviour that happens to work here and would stop working on any target
  // where the widths differ. The cast on return is the honest conversion.
  unsigned int major = 0, minor = 0, patch = 0;
  if (!v) return 0;
  if (sscanf(v, "%u.%u.%u", &major, &minor, &patch) < 1) return 0;
  if (minor > 999) minor = 999;
  if (patch > 999) patch = 999;
  return (uint32_t)major * 1000000u + (uint32_t)minor * 1000u + (uint32_t)patch;
}

// Returns false if the running firmware is OLDER than the highest version this
// device has ever run. Caller should roll back.
//
// Checked after boot rather than before install because the version lives in the
// image header, and reading it out of a half-written partition mid-stream is
// fragile. Letting the image boot once and then reverting is both simpler and
// safer: rollback is a mechanism that already exists and is already tested.
inline bool versionFloorOk(Preferences& prefs, const char* runningVersion) {
  const uint32_t running = versionToNumber(runningVersion);
  uint32_t floorSeen = 0;
  prefs.getBytes("vfloor", &floorSeen, sizeof(floorSeen));

  if (running == 0) {
    Serial.println("[prov] cannot parse own version, skipping downgrade check");
    return true;
  }
  if (running < floorSeen) {
    Serial.printf("[prov] DOWNGRADE: running %s (%lu) but floor is %lu\n",
                  runningVersion, (unsigned long)running,
                  (unsigned long)floorSeen);
    return false;
  }
  if (running > floorSeen) {
    if (prefs.putBytes("vfloor", &running, sizeof(running)) !=
        sizeof(running)) {
      Serial.println(
          "[prov] version floor NOT saved; NVS may be full");
    } else {
      Serial.printf("[prov] version floor raised to %lu\n",
                    (unsigned long)running);
    }
  }
  return true;
}

// ---------------------------------------------------------------------------
// Device attestation
// ---------------------------------------------------------------------------

// Compute the expected token for this device: first 8 bytes of
// HMAC-SHA256(FACTORY_SECRET, mac) rendered as 16 hex characters.
inline bool expectedToken(char* out, size_t outLen) {
  if (!out || outLen < 17) return false;
  memset(out, 0, outLen);
  uint8_t mac[6] = {0};
  WiFi.macAddress(mac);

  uint8_t hmac[32] = {0};
#if MBEDTLS_VERSION_MAJOR >= 4
  if (psa_crypto_init() != PSA_SUCCESS) return false;
  const size_t secretLength = strlen(FACTORY_SECRET);
  psa_key_attributes_t attributes = PSA_KEY_ATTRIBUTES_INIT;
  psa_set_key_type(&attributes, PSA_KEY_TYPE_HMAC);
  psa_set_key_bits(&attributes, secretLength * 8);
  psa_set_key_usage_flags(&attributes, PSA_KEY_USAGE_SIGN_MESSAGE);
  psa_set_key_algorithm(&attributes, PSA_ALG_HMAC(PSA_ALG_SHA_256));
  psa_key_id_t key = 0;
  const psa_status_t imported =
      psa_import_key(&attributes, (const uint8_t*)FACTORY_SECRET,
                     secretLength, &key);
  psa_reset_key_attributes(&attributes);
  if (imported != PSA_SUCCESS) return false;
  size_t hmacLength = 0;
  const psa_status_t computed =
      psa_mac_compute(key, PSA_ALG_HMAC(PSA_ALG_SHA_256), mac, sizeof(mac),
                      hmac, sizeof(hmac), &hmacLength);
  const psa_status_t destroyed = psa_destroy_key(key);
  if (computed != PSA_SUCCESS || hmacLength != sizeof(hmac)) return false;
  if (destroyed != PSA_SUCCESS)
    Serial.println("[prov] warning: could not destroy temporary HMAC key");
#else
  const mbedtls_md_info_t* info =
      mbedtls_md_info_from_type(MBEDTLS_MD_SHA256);
  mbedtls_md_context_t ctx;
  mbedtls_md_init(&ctx);
  if (mbedtls_md_setup(&ctx, info, 1) == 0) {
    mbedtls_md_hmac_starts(&ctx, (const uint8_t*)FACTORY_SECRET,
                           strlen(FACTORY_SECRET));
    mbedtls_md_hmac_update(&ctx, mac, sizeof(mac));
    mbedtls_md_hmac_finish(&ctx, hmac);
  }
  mbedtls_md_free(&ctx);
#endif

  for (int i = 0; i < 8; ++i) {
    snprintf(out + i * 2, 3, "%02x", hmac[i]);
  }
  return true;
}

// Constant-time compare, so the check cannot be probed a character at a time by
// timing repeated boots. Cheap to do properly, embarrassing to get wrong.
inline bool tokensEqual(const char* a, const char* b, size_t n) {
  uint8_t diff = 0;
  for (size_t i = 0; i < n; ++i) {
    diff |= (uint8_t)(a[i] ^ b[i]);
  }
  return diff == 0;
}

// ---------------------------------------------------------------------------
// Offline revocation
// ---------------------------------------------------------------------------
// The obvious way to revoke a cloned unit is a license server the device checks
// in with. Do not do that. It would convert a sensor that works forever into one
// that works while you keep paying for hosting, which is precisely the failure
// that killed SmartDry and that this whole design has avoided (see BUSINESS.md).
//
// Revocation without a server: the deny-list travels INSIDE the firmware. It is
// covered by the image signature, so nobody can strip an entry, and shipping a
// new release is how the list gets updated. Slower than a server -- a revoked
// unit stays working until it takes an update it will now refuse -- but it needs
// no infrastructure and cannot expire.
//
// List device IDs (the 6-hex-character id the firmware prints at boot).
inline bool isRevoked(const char* id) {
  static const char* const kRevoked[] = REVOKED_DEVICE_IDS;
  const size_t n = sizeof(kRevoked) / sizeof(kRevoked[0]);
  for (size_t i = 0; i < n; ++i) {
    if (kRevoked[i] && kRevoked[i][0] && strcmp(kRevoked[i], id) == 0) {
      return true;
    }
  }
  return false;
}

inline bool attest(Preferences& prefs) {
#if !ATTESTATION_ENABLED
  (void)prefs;
  return true;
#else
  if (isRevoked(deviceId())) {
    Serial.printf("[prov] device %s is REVOKED -- updates refused\n",
                  deviceId());
    return false;
  }

  char stored[17] = {0};
  const size_t got = prefs.getBytes("devtok", stored, sizeof(stored) - 1);

  char expect[17] = {0};
  if (!expectedToken(expect, sizeof(expect))) {
    Serial.println("[prov] HMAC calculation failed; refusing attestation");
    return false;
  }

  if (got < 16) {
    Serial.println("[prov] NO DEVICE TOKEN -- this unit is not attested.");
    Serial.printf("[prov] expected token for this MAC: %s\n", expect);
    Serial.println("[prov] provision with tools/provision.py, or ignore if this");
    Serial.println("[prov] is your own board. Updates will be refused.");
    return false;
  }
  stored[16] = 0;

  if (!tokensEqual(stored, expect, 16)) {
    Serial.println("[prov] DEVICE TOKEN MISMATCH -- not attested.");
    // Deliberately does NOT print the expected value here. On a genuine unit the
    // token is already correct, so anyone seeing this message is either a cloner
    // or has moved a token between boards; handing them the answer helps only
    // the former.
    return false;
  }
  return true;
#endif
}

// Write a token. Only reachable over the serial console during production, and
// only when none is set, so it cannot be used to re-badge a returned unit.
inline bool provisionToken(Preferences& prefs, const char* token) {
  if (!token || strlen(token) != 16) return false;
  char existing[17] = {0};
  if (prefs.getBytes("devtok", existing, sizeof(existing) - 1) >= 16) {
    Serial.println("[prov] already provisioned, refusing to overwrite");
    return false;
  }
  prefs.putBytes("devtok", token, 16);
  Serial.println("[prov] token stored");
  return true;
}

}  // namespace laundry

// ---------------------------------------------------------------------------
// ESCALATING TO eFUSE HMAC (the version that actually resists cloning)
// ---------------------------------------------------------------------------
// The scheme above is defeated by one flash dump. If cloning becomes a real
// commercial problem, the ESP32-C6 has the primitive to fix it properly:
//
//   1. Generate a 256-bit key per device.
//   2. Burn it into an eFuse key block with purpose HMAC_UP, READ-PROTECTED:
//        espefuse.py burn_key BLOCK_KEY0 key.bin HMAC_UP
//      Software can then ASK the hardware to compute HMACs with that key, but
//      can never read the key itself. A flash dump yields nothing.
//   3. Firmware calls esp_hmac_calculate() over a challenge and compares.
//
// Trade-offs to weigh before doing it:
//   - The eFuse burn is PERMANENT. Get the key wrong and that unit can never
//     attest (though it stays reflashable, unlike a Secure Boot mistake).
//   - You must keep a per-device key database. Losing it is unrecoverable.
//   - Production gains a step per unit and a database to protect.
//
// Worth it when you are selling in volume and clones are costing you money.
// Not worth it for the first hundred units.
