#include "ota_policy.h"
#include <cassert>
#include <iostream>

int main() {
  using namespace OtaPolicy;
  Version version;
  for (const char *tag : {"v1.0.0", "1.20.300", "v99999.0.1"}) assert(parseVersion(tag, version));
  for (const char *tag : {"", "v1", "1.2", "1.2.3-rc1", "1.2.3/evil", "1.2.3?x", "1.2.3\n", "1.2.-1", "100000.0.0", "v1.0.0-dev"}) assert(!parseVersion(tag, version));
  assert(newer("v1.0.0", "0.1.0-dev"));
  assert(newer("v0.1.0", "0.1.0-dev"));
  assert(newer("v1.10.0", "v1.9.9"));
  assert(!newer("v1.0.0", "1.0.0"));
  assert(!newer("v1.9.9", "v1.10.0"));
  assert(!newer("v1.0.0-rc1", "v0.1.0"));
  for (const char *url : {"https://api.github.com/repos/a", "https://github.com/a", "https://release-assets.githubusercontent.com/a?token=x", "https://objects.githubusercontent.com/a"}) assert(allowedUrl(url));
  for (const char *url : {"http://github.com/a", "https://github.com.evil/a", "https://github.com@evil/a", "https://evil@github.com/a", "https://github.com:443/a", "https://api.github.com", "/relative", "https://example.com/a"}) assert(!allowedUrl(url));
  assert(validSha256("0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef"));
  assert(!validSha256("0123"));
  assert(!validSha256("z123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef"));
  uint8_t header[24] = {0xe9};
  assert(validEsp32Header(header, sizeof(header)));
  assert(!validEsp32Header(header, 23));
  header[12] = 9; assert(!validEsp32Header(header, sizeof(header)));
  header[12] = 0; header[0] = 0; assert(!validEsp32Header(header, sizeof(header)));
  std::cout << "OTA policy tests passed\n";
}
