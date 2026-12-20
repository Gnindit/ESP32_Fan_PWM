#pragma once
#include "Arduino.h"
#include <map>
struct Preferences {
  inline static std::map<std::string, String> strings;
  inline static std::map<std::string, uint16_t> numbers;
  inline static bool failWrites = false;
  inline static int writes = 0;
  bool begin(const char *, bool) { return true; }
  bool isKey(const char *key) { return strings.count(key); }
  String getString(const char *key, const String &fallback = "") { return isKey(key) ? strings[key] : fallback; }
  size_t putString(const char *key, const String &value) { if (!failWrites) { strings[key] = value; writes++; } return value.size(); }
  uint16_t getUShort(const char *key, uint16_t fallback) { return numbers.count(key) ? numbers[key] : fallback; }
  void putUShort(const char *key, uint16_t value) { if (!failWrites) { numbers[key] = value; writes++; } }
  void end() {}
};
