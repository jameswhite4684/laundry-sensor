#include "security/webcert.h"

#include <stdio.h>
#include <string>

namespace {
int checks = 0;
int failures = 0;

void check(bool condition, const char* message) {
  ++checks;
  if (condition) {
    printf("[PASS] %s\n", message);
  } else {
    printf("[FAIL] %s\n", message);
    ++failures;
  }
}
}  // namespace

int main() {
  using laundry::validCertificateFqdn;

  check(validCertificateFqdn("sensor.example.com"), "accepts a DNS FQDN");
  check(validCertificateFqdn("Sensor.Example.COM"), "accepts case-insensitive DNS");
  check(validCertificateFqdn("sensor.internal"), "allows private DNS suffixes");
  check(validCertificateFqdn("xn--sensor-9za.example"),
        "allows IDN names in ASCII punycode");
  check(!validCertificateFqdn(nullptr), "rejects a null hostname");
  check(!validCertificateFqdn(""), "rejects an empty hostname");
  check(!validCertificateFqdn("sensor"), "requires a fully qualified name");
  check(!validCertificateFqdn("192.168.1.42"), "rejects IPv4 addresses");
  check(!validCertificateFqdn("sensor.local."), "rejects trailing dots");
  check(!validCertificateFqdn("*.example.com"), "rejects wildcard names");
  check(!validCertificateFqdn("_sensor.example.com"),
        "rejects underscores");
  check(!validCertificateFqdn("sensor..example.com"),
        "rejects empty labels");
  check(!validCertificateFqdn("-sensor.example.com"),
        "rejects labels beginning with a hyphen");
  check(!validCertificateFqdn("sensor-.example.com"),
        "rejects labels ending with a hyphen");
  check(!validCertificateFqdn("sensor.123"), "rejects numeric top-level labels");

  const std::string longLabel(64, 'a');
  check(!validCertificateFqdn((longLabel + ".example").c_str()),
        "rejects labels longer than 63 characters");
  const std::string longName =
      std::string(63, 'a') + "." + std::string(63, 'b') + "." +
      std::string(63, 'c') + "." + std::string(62, 'd');
  check(!validCertificateFqdn(longName.c_str()),
        "rejects names longer than 253 characters");

  printf("\n%d checks, %d failures\n", checks, failures);
  return failures ? 1 : 0;
}
