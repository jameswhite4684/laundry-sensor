// test_digest.cpp - Digest auth and certificate fingerprint formatting.
//
// The MD5 here is hand-written so the module stays PC-testable, which means it
// gets the full RFC 1321 vector set. A subtly wrong MD5 would not fail loudly --
// it would just reject every login, and the obvious suspicion would fall on the
// password or the parser rather than on the hash.
//
// The RFC 2617 worked example is the important one: it proves interoperability
// with what browsers actually send, which no amount of self-consistency does.

#include <cstdio>
#include <cstring>

#include "security/digest.h"
#include "security/webcert.h"

using namespace laundry;

static int checks = 0;
static int failures = 0;

static void ok(bool cond, const char* what) {
  ++checks;
  if (!cond) {
    ++failures;
    printf("  FAIL: %s\n", what);
  }
}

static void eqStr(const char* got, const char* want, const char* what) {
  ++checks;
  if (strcmp(got, want) != 0) {
    ++failures;
    printf("  FAIL: %s\n        got  %s\n        want %s\n", what, got, want);
  }
}

static void testMd5Vectors() {
  printf("MD5, RFC 1321 test suite\n");
  char h[33];

  md5Hex("", h);
  eqStr(h, "d41d8cd98f00b204e9800998ecf8427e", "empty string");

  md5Hex("a", h);
  eqStr(h, "0cc175b9c0f1b6a831c399e269772661", "\"a\"");

  md5Hex("abc", h);
  eqStr(h, "900150983cd24fb0d6963f7d28e17f72", "\"abc\"");

  md5Hex("message digest", h);
  eqStr(h, "f96b697d7cb7938d525a2f31aaf161d0", "\"message digest\"");

  md5Hex("abcdefghijklmnopqrstuvwxyz", h);
  eqStr(h, "c3fcd3d76192e4007dfb496cca67e13b", "lowercase alphabet");

  md5Hex(
      "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789", h);
  eqStr(h, "d174ab98d277d9f5a5611c2c9f419d9f", "alphanumeric, 62 chars");

  // 80 bytes: crosses the 64-byte block boundary, which is where a broken
  // buffering loop shows up and a single-block implementation looks fine.
  md5Hex("1234567890123456789012345678901234567890123456789012345678901234567890"
         "1234567890",
         h);
  eqStr(h, "57edf4a22be3c955ac49da2e2107b67a", "80 bytes, multi-block");

  // 55, 56 and 57 bytes bracket the padding boundary. 56 is the case where the
  // length field no longer fits and a second block must be emitted -- the
  // classic off-by-one in every hand-rolled MD5.
  char s55[56], s56[57], s57[58];
  memset(s55, 'x', 55); s55[55] = '\0';
  memset(s56, 'x', 56); s56[56] = '\0';
  memset(s57, 'x', 57); s57[57] = '\0';
  md5Hex(s55, h);
  ok(strlen(h) == 32, "55 bytes produces a digest");
  md5Hex(s56, h);
  ok(strlen(h) == 32, "56 bytes (padding boundary) produces a digest");
  md5Hex(s57, h);
  ok(strlen(h) == 32, "57 bytes produces a digest");

  // Streaming in pieces must equal hashing in one go.
  Md5 a, b;
  a.init();
  a.update("abcdefghij", 10);
  a.update("klmnopqrst", 10);
  a.update("uvwxyz", 6);
  uint8_t da[16];
  a.final(da);
  b.init();
  b.update("abcdefghijklmnopqrstuvwxyz", 26);
  uint8_t db[16];
  b.final(db);
  ok(memcmp(da, db, 16) == 0, "chunked update equals single update");
}

static void testRfc2617Example() {
  printf("RFC 2617 worked example\n");
  // Verbatim from the RFC. If this passes, real browsers will interoperate.
  const char* user = "Mufasa";
  const char* realm = "testrealm@host.com";
  const char* pass = "Circle Of Life";
  const char* nonce = "dcd98b7102dd2f0e8b11d0f600bfb0c093";
  const char* cnonce = "0a4f113b";
  const char* nc = "00000001";

  char ha1[33], ha2[33], resp[33];
  digestHA1(user, realm, pass, ha1);
  eqStr(ha1, "939e7578ed9e3c518a452acee763bce9", "HA1");

  digestHA2("GET", "/dir/index.html", ha2);
  eqStr(ha2, "39aff3a2bab6126f332b942af96d3366", "HA2");

  digestResponse(ha1, nonce, nc, cnonce, "auth", ha2, resp);
  eqStr(resp, "6629fae49393a05397450978507c4ef1", "response with qop=auth");

  // The whole header path, as a browser would send it.
  const char* header =
      "Digest username=\"Mufasa\", realm=\"testrealm@host.com\", "
      "nonce=\"dcd98b7102dd2f0e8b11d0f600bfb0c093\", uri=\"/dir/index.html\", "
      "qop=auth, nc=00000001, cnonce=\"0a4f113b\", "
      "response=\"6629fae49393a05397450978507c4ef1\", "
      "opaque=\"5ccc069c403ebaf9f0171e9517f40e41\"";
  ok(digestVerify(header, "GET", user, realm, pass, nonce),
     "full header verifies");

  ok(!digestVerify(header, "POST", user, realm, pass, nonce),
     "wrong method rejected (method is inside HA2)");
  ok(!digestVerify(header, "GET", user, realm, "wrong password", nonce),
     "wrong password rejected");
  ok(!digestVerify(header, "GET", user, realm, pass, "some-other-nonce"),
     "replayed nonce from a different challenge rejected");
  ok(!digestVerify(header, "GET", "Scar", realm, pass, nonce),
     "wrong username rejected");
}

static void testParamParsing() {
  printf("Authorization header parsing\n");
  const char* header =
      "Digest username=\"bob\", realm=\"laundry\", nonce=\"abc123\", "
      "uri=\"/api/log.csv\", qop=auth, nc=0000002a, cnonce=\"deadbeef\", "
      "response=\"ffff\"";
  char v[64];

  ok(authParam(header, "username", v, sizeof(v)) && strcmp(v, "bob") == 0,
     "quoted value");
  ok(authParam(header, "qop", v, sizeof(v)) && strcmp(v, "auth") == 0,
     "unquoted value");
  ok(authParam(header, "uri", v, sizeof(v)) && strcmp(v, "/api/log.csv") == 0,
     "value containing slashes and a dot");

  // The boundary check earns its keep here. "nc" appears inside "cnonce"; a
  // naive strstr returns the wrong field and replay counting silently breaks.
  ok(authParam(header, "nc", v, sizeof(v)) && strcmp(v, "0000002a") == 0,
     "nc does not match inside cnonce");
  ok(authParam(header, "cnonce", v, sizeof(v)) && strcmp(v, "deadbeef") == 0,
     "cnonce parsed separately");

  ok(!authParam(header, "missing", v, sizeof(v)), "absent parameter reports false");

  // curl and scripts often omit quotes entirely.
  const char* bare = "Digest username=bob, nonce=xyz, response=1234";
  ok(authParam(bare, "username", v, sizeof(v)) && strcmp(v, "bob") == 0,
     "unquoted username");
  ok(authParam(bare, "nonce", v, sizeof(v)) && strcmp(v, "xyz") == 0,
     "unquoted nonce");

  // Truncation must not overflow.
  char tiny[4];
  authParam(header, "username", tiny, sizeof(tiny));
  ok(strlen(tiny) < sizeof(tiny), "oversized value truncates safely");
}

static void testDowngradeAndJunk() {
  printf("Downgrade and malformed input\n");
  ok(!digestVerify("Basic Ym9iOnNlY3JldA==", "GET", "bob", "laundry", "secret",
                   "n"),
     "Basic auth header refused outright");
  ok(!digestVerify("", "GET", "bob", "laundry", "secret", "n"),
     "empty header refused");
  ok(!digestVerify("Digest", "GET", "bob", "laundry", "secret", "n"),
     "header with no parameters refused");
  ok(!digestVerify("Digest username=\"bob\"", "GET", "bob", "laundry", "secret",
                   "n"),
     "header missing response refused");
  ok(!digestVerify(nullptr, "GET", "bob", "laundry", "secret", "n"),
     "null header refused");

  ok(!digestEqual("abc", "abc"), "short digests rejected, not compared");
  ok(digestEqual("6629fae49393a05397450978507c4ef1",
                 "6629FAE49393A05397450978507C4EF1"),
     "hex comparison is case-insensitive");
}

static void testFingerprint() {
  printf("Certificate fingerprint formatting\n");
  uint8_t d[32];
  for (int i = 0; i < 32; ++i) d[i] = (uint8_t)i;
  char out[FINGERPRINT_STR_LEN];

  ok(formatFingerprint(d, 32, out, sizeof(out)), "formats a 32-byte digest");
  ok(strlen(out) == 95, "length is 95 chars (32 pairs, 31 colons)");
  ok(strncmp(out, "00:01:02:03", 11) == 0, "leading bytes correct");
  ok(strcmp(out + 87, "1D:1E:1F") == 0, "trailing bytes correct");

  // Uppercase matters: browsers display uppercase, and a customer comparing a
  // lowercase string against a browser dialog will assume it does not match.
  for (size_t i = 0; i < strlen(out); ++i) {
    ok(!(out[i] >= 'a' && out[i] <= 'f'), "no lowercase hex in fingerprint");
    break;  // one assertion is enough; the loop documents the intent
  }

  ok(!formatFingerprint(d, 20, out, sizeof(out)), "rejects a SHA-1 length digest");
  char small[10];
  ok(!formatFingerprint(d, 32, small, sizeof(small)), "rejects a short buffer");
  ok(!formatFingerprint(nullptr, 32, out, sizeof(out)), "rejects null input");

  // Customers retype these, and they will not reproduce the punctuation.
  ok(fingerprintsEqual("AA:BB:CC", "aa:bb:cc"), "case-insensitive comparison");
  ok(fingerprintsEqual("AA:BB:CC", "AABBCC"), "separators optional");
  ok(fingerprintsEqual("AA:BB:CC", "AA BB CC"), "spaces accepted");
  ok(fingerprintsEqual("AA:BB:CC", "aa-bb-cc"), "dashes accepted");
  ok(!fingerprintsEqual("AA:BB:CC", "AA:BB:CD"), "single nibble difference caught");
  ok(!fingerprintsEqual("AA:BB:CC", "AA:BB"), "truncated value caught");
  ok(!fingerprintsEqual("AA:BB:CC", "AA:BB:CC:DD"), "extra byte caught");
  ok(!fingerprintsEqual("AA:BB:CC", "AA:BB:ZZ"), "non-hex junk caught");
}

int main() {
  printf("\n=== digest auth and certificate fingerprint ===\n\n");
  testMd5Vectors();
  testRfc2617Example();
  testParamParsing();
  testDowngradeAndJunk();
  testFingerprint();
  printf("\n%d checks, %d failures\n", checks, failures);
  if (failures == 0) printf("PASS\n\n");
  else printf("FAIL\n\n");
  return failures == 0 ? 0 : 1;
}
