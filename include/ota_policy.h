#pragma once
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace OtaPolicy {
struct Version { unsigned int major = 0, minor = 0, patch = 0; bool development = false; };
inline bool parseVersion(const char *text, Version &version, bool allowDevelopment = false) {
  if (!text) return false;
  if (*text == 'v') ++text;
  unsigned int values[3] = {};
  for (int part = 0; part < 3; ++part) {
    if (*text < '0' || *text > '9') return false;
    while (*text >= '0' && *text <= '9') {
      values[part] = values[part] * 10 + (*text++ - '0');
      if (values[part] > 99999) return false;
    }
    if (part != 2 && *text++ != '.') return false;
  }
  const bool development = std::strcmp(text, "-dev") == 0;
  if (*text && !(allowDevelopment && development)) return false;
  version = {values[0], values[1], values[2], development};
  return true;
}
inline bool newer(const char *candidate, const char *installed) {
  Version next, current;
  if (!parseVersion(candidate, next) || !parseVersion(installed, current, true)) return false;
  if (next.major != current.major) return next.major > current.major;
  if (next.minor != current.minor) return next.minor > current.minor;
  if (next.patch != current.patch) return next.patch > current.patch;
  return current.development;
}
inline bool allowedUrl(const char *url) {
  if (!url || std::strncmp(url, "https://", 8) != 0) return false;
  const char *host = url + 8;
  const char *end = std::strchr(host, '/');
  if (!end) return false;
  const char *allowed[] = {"api.github.com", "github.com", "release-assets.githubusercontent.com", "objects.githubusercontent.com"};
  for (const char *domain : allowed) {
    if (std::size_t(end - host) == std::strlen(domain) && std::strncmp(host, domain, end - host) == 0) return true;
  }
  return false;
}
inline bool validSha256(const char *hash) {
  if (!hash || std::strlen(hash) != 64) return false;
  for (int i = 0; i < 64; ++i) if (!((hash[i] >= '0' && hash[i] <= '9') || (hash[i] >= 'a' && hash[i] <= 'f'))) return false;
  return true;
}
inline bool validEsp32Header(const uint8_t *header, std::size_t length) {
  return header && length >= 24 && header[0] == 0xe9 && header[12] == 0 && header[13] == 0;
}

}
