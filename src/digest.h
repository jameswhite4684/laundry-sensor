// digest.h - HTTP Digest authentication (RFC 2617).
//
// WHY DIGEST AND NOT BASIC
// ------------------------
// HTTP Basic sends base64(user:password). Base64 is an encoding, not a cipher --
// anyone sniffing the network reads the password directly. That would be worse
// than no authentication at all here, because the same password protects the
// setup access point, so leaking it over the LAN hands over the device itself.
//
// Digest is challenge-response: the server issues a nonce, the client returns
// MD5(HA1:nonce:nc:cnonce:qop:HA2), and THE PASSWORD NEVER CROSSES THE WIRE.
//
// WHY BOTHER WHEN TLS IS ALSO ENABLED
// -----------------------------------
// Because the certificate is self-signed, the very first connection is trust-on-
// first-use: a customer who has not yet pinned the fingerprint could be talking to
// an attacker. TLS gives them no protection in that window. Digest does -- an
// attacker who terminates that first connection still never receives the password.
// Defence in depth for the one moment the outer layer is weakest.
//
// ON MD5
// ------
// MD5 is broken for collision resistance. That is not what it is doing here.
// Digest depends on preimage resistance -- recovering the password from a hash --
// against which MD5 has no practical break. Browsers implement MD5 digest and
// essentially none implement the SHA-256 variant from RFC 7616, so this is the
// interoperable choice rather than the theoretically pretty one.
//
// Digest's real weakness is that a captured challenge/response pair permits an
// OFFLINE attack, and this deserves more care than "our password is random".
//
// Random defeats a DICTIONARY. It does not defeat a full keyspace search, and MD5
// runs at roughly 100 billion hashes a second on one modern GPU. At the original
// 10 characters from a 31-symbol alphabet -- 49.5 bits -- that was about an hour.
//
// AP_PASSWORD_LEN is now 16, which is 79 bits and puts the same attack out of
// reach. See config.h for the arithmetic and SECURITY.md for the threat path;
// test/test_auththrottle.cpp enforces a 72-bit floor.
//
// TLS is what stops the exchange being captured in the first place. Digest and TLS
// are not redundant here: TLS protects the transcript, digest protects the password
// during the trust-on-first-use window before the customer has pinned the
// certificate.

#pragma once

#include <stddef.h>
#include <stdint.h>
#include <string.h>

namespace laundry {

// ---------------------------------------------------------------------------
// MD5. Self-contained so this whole module is testable on a PC without mbedTLS.
// RFC 1321.
// ---------------------------------------------------------------------------
struct Md5 {
  uint32_t state[4];
  uint64_t bitCount;
  uint8_t buf[64];
  size_t bufLen;

  void init() {
    state[0] = 0x67452301;
    state[1] = 0xefcdab89;
    state[2] = 0x98badcfe;
    state[3] = 0x10325476;
    bitCount = 0;
    bufLen = 0;
  }

  static uint32_t rol(uint32_t x, int c) { return (x << c) | (x >> (32 - c)); }

  void transform(const uint8_t* p) {
    static const uint32_t K[64] = {
        0xd76aa478, 0xe8c7b756, 0x242070db, 0xc1bdceee, 0xf57c0faf, 0x4787c62a,
        0xa8304613, 0xfd469501, 0x698098d8, 0x8b44f7af, 0xffff5bb1, 0x895cd7be,
        0x6b901122, 0xfd987193, 0xa679438e, 0x49b40821, 0xf61e2562, 0xc040b340,
        0x265e5a51, 0xe9b6c7aa, 0xd62f105d, 0x02441453, 0xd8a1e681, 0xe7d3fbc8,
        0x21e1cde6, 0xc33707d6, 0xf4d50d87, 0x455a14ed, 0xa9e3e905, 0xfcefa3f8,
        0x676f02d9, 0x8d2a4c8a, 0xfffa3942, 0x8771f681, 0x6d9d6122, 0xfde5380c,
        0xa4beea44, 0x4bdecfa9, 0xf6bb4b60, 0xbebfbc70, 0x289b7ec6, 0xeaa127fa,
        0xd4ef3085, 0x04881d05, 0xd9d4d039, 0xe6db99e5, 0x1fa27cf8, 0xc4ac5665,
        0xf4292244, 0x432aff97, 0xab9423a7, 0xfc93a039, 0x655b59c3, 0x8f0ccc92,
        0xffeff47d, 0x85845dd1, 0x6fa87e4f, 0xfe2ce6e0, 0xa3014314, 0x4e0811a1,
        0xf7537e82, 0xbd3af235, 0x2ad7d2bb, 0xeb86d391};
    static const int S[64] = {7, 12, 17, 22, 7, 12, 17, 22, 7, 12, 17, 22, 7, 12,
                              17, 22, 5, 9, 14, 20, 5, 9, 14, 20, 5, 9, 14, 20, 5,
                              9, 14, 20, 4, 11, 16, 23, 4, 11, 16, 23, 4, 11, 16,
                              23, 4, 11, 16, 23, 6, 10, 15, 21, 6, 10, 15, 21, 6,
                              10, 15, 21, 6, 10, 15, 21};
    uint32_t M[16];
    for (int i = 0; i < 16; ++i) {
      M[i] = (uint32_t)p[i * 4] | ((uint32_t)p[i * 4 + 1] << 8) |
             ((uint32_t)p[i * 4 + 2] << 16) | ((uint32_t)p[i * 4 + 3] << 24);
    }
    uint32_t A = state[0], B = state[1], C = state[2], D = state[3];
    for (int i = 0; i < 64; ++i) {
      uint32_t F;
      int g;
      if (i < 16) {
        F = (B & C) | (~B & D);
        g = i;
      } else if (i < 32) {
        F = (D & B) | (~D & C);
        g = (5 * i + 1) % 16;
      } else if (i < 48) {
        F = B ^ C ^ D;
        g = (3 * i + 5) % 16;
      } else {
        F = C ^ (B | ~D);
        g = (7 * i) % 16;
      }
      F = F + A + K[i] + M[g];
      A = D;
      D = C;
      C = B;
      B = B + rol(F, S[i]);
    }
    state[0] += A;
    state[1] += B;
    state[2] += C;
    state[3] += D;
  }

  void update(const void* data, size_t len) {
    const uint8_t* p = (const uint8_t*)data;
    bitCount += (uint64_t)len * 8;
    while (len) {
      const size_t take = (64 - bufLen) < len ? (64 - bufLen) : len;
      memcpy(buf + bufLen, p, take);
      bufLen += take;
      p += take;
      len -= take;
      if (bufLen == 64) {
        transform(buf);
        bufLen = 0;
      }
    }
  }

  void final(uint8_t out[16]) {
    const uint64_t bits = bitCount;
    uint8_t pad = 0x80;
    update(&pad, 1);
    pad = 0x00;
    while (bufLen != 56) update(&pad, 1);
    uint8_t lenBytes[8];
    for (int i = 0; i < 8; ++i) lenBytes[i] = (uint8_t)(bits >> (8 * i));
    // Feed the length directly; update() would corrupt bitCount.
    memcpy(buf + bufLen, lenBytes, 8);
    transform(buf);
    for (int i = 0; i < 4; ++i) {
      out[i * 4] = (uint8_t)(state[i]);
      out[i * 4 + 1] = (uint8_t)(state[i] >> 8);
      out[i * 4 + 2] = (uint8_t)(state[i] >> 16);
      out[i * 4 + 3] = (uint8_t)(state[i] >> 24);
    }
  }
};

// Lowercase hex, which is what RFC 2617 requires on the wire.
inline void md5Hex(const char* s, char out[33]) {
  Md5 m;
  m.init();
  m.update(s, strlen(s));
  uint8_t d[16];
  m.final(d);
  static const char* hex = "0123456789abcdef";
  for (int i = 0; i < 16; ++i) {
    out[i * 2] = hex[(d[i] >> 4) & 0xF];
    out[i * 2 + 1] = hex[d[i] & 0xF];
  }
  out[32] = '\0';
}

// ---------------------------------------------------------------------------
// Header parsing
// ---------------------------------------------------------------------------

// Pull one parameter out of an Authorization header. Handles both quoted and
// unquoted forms, because clients differ: nc and qop normally arrive bare while
// everything else is quoted, and a parser that assumes quotes fails on curl.
//
// Matches only at a parameter boundary, so asking for "nc" cannot accidentally
// match the tail of "cnonce" -- a bug that would silently break replay counting.
inline bool authParam(const char* header, const char* key, char* out,
                      size_t outLen) {
  if (!header || !key || !out || outLen == 0) return false;
  out[0] = '\0';
  const size_t klen = strlen(key);
  const char* p = header;
  while ((p = strstr(p, key)) != nullptr) {
    const bool atBoundary =
        (p == header) || p[-1] == ' ' || p[-1] == ',' || p[-1] == '\t';
    const char* after = p + klen;
    while (*after == ' ') ++after;
    if (!atBoundary || *after != '=') {
      p += klen;
      continue;
    }
    ++after;  // past '='
    while (*after == ' ') ++after;
    size_t w = 0;
    if (*after == '"') {
      ++after;
      while (*after && *after != '"' && w + 1 < outLen) out[w++] = *after++;
    } else {
      while (*after && *after != ',' && *after != ' ' && w + 1 < outLen)
        out[w++] = *after++;
    }
    out[w] = '\0';
    return w > 0;
  }
  return false;
}

// ---------------------------------------------------------------------------
// The RFC 2617 computation
// ---------------------------------------------------------------------------

// HA1 = MD5(username:realm:password)
inline void digestHA1(const char* user, const char* realm, const char* pass,
                      char out[33]) {
  char buf[192];
  snprintf(buf, sizeof(buf), "%s:%s:%s", user, realm, pass);
  md5Hex(buf, out);
}

// HA2 = MD5(method:uri)
inline void digestHA2(const char* method, const char* uri, char out[33]) {
  char buf[256];
  snprintf(buf, sizeof(buf), "%s:%s", method, uri);
  md5Hex(buf, out);
}

// With qop: MD5(HA1:nonce:nc:cnonce:qop:HA2)
// Without:  MD5(HA1:nonce:HA2)
inline void digestResponse(const char* ha1, const char* nonce, const char* nc,
                           const char* cnonce, const char* qop, const char* ha2,
                           char out[33]) {
  char buf[320];
  if (qop && qop[0]) {
    snprintf(buf, sizeof(buf), "%s:%s:%s:%s:%s:%s", ha1, nonce, nc, cnonce, qop,
             ha2);
  } else {
    snprintf(buf, sizeof(buf), "%s:%s:%s", ha1, nonce, ha2);
  }
  md5Hex(buf, out);
}

// Constant-time comparison of two hex digests. The response is derived from the
// password, so a timing oracle here leaks it a nibble at a time -- the same
// reasoning as tokensEqual() in provision.h.
inline bool digestEqual(const char* a, const char* b) {
  if (!a || !b) return false;
  if (strlen(a) != 32 || strlen(b) != 32) return false;
  uint8_t diff = 0;
  for (int i = 0; i < 32; ++i) {
    char ca = a[i], cb = b[i];
    if (ca >= 'A' && ca <= 'F') ca = (char)(ca - 'A' + 'a');
    if (cb >= 'A' && cb <= 'F') cb = (char)(cb - 'A' + 'a');
    diff |= (uint8_t)(ca ^ cb);
  }
  return diff == 0;
}

// Verify a complete Authorization header against the expected credentials.
// `expectNonce` is the nonce this server issued; a client echoing anything else
// is either replaying an old exchange or talking to a different device.
inline bool digestVerify(const char* header, const char* method,
                         const char* user, const char* realm, const char* pass,
                         const char* expectNonce) {
  if (!header || !method) return false;
  // Reject Basic outright rather than falling through to a failed digest parse,
  // so a downgrade attempt is unambiguous in the logs.
  if (strncmp(header, "Digest", 6) != 0) return false;

  char gotUser[64], gotNonce[48], gotUri[192], gotResp[64];
  char gotNc[16] = {0}, gotCnonce[64] = {0}, gotQop[16] = {0};
  if (!authParam(header, "username", gotUser, sizeof(gotUser))) return false;
  if (!authParam(header, "nonce", gotNonce, sizeof(gotNonce))) return false;
  if (!authParam(header, "uri", gotUri, sizeof(gotUri))) return false;
  if (!authParam(header, "response", gotResp, sizeof(gotResp))) return false;
  authParam(header, "nc", gotNc, sizeof(gotNc));
  authParam(header, "cnonce", gotCnonce, sizeof(gotCnonce));
  authParam(header, "qop", gotQop, sizeof(gotQop));

  if (strcmp(gotUser, user) != 0) return false;
  if (expectNonce && expectNonce[0] && strcmp(gotNonce, expectNonce) != 0)
    return false;

  char ha1[33], ha2[33], want[33];
  digestHA1(user, realm, pass, ha1);
  digestHA2(method, gotUri, ha2);
  digestResponse(ha1, gotNonce, gotNc, gotCnonce, gotQop, ha2, want);
  return digestEqual(want, gotResp);
}

}  // namespace laundry
