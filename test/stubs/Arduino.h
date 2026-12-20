#pragma once
#include <string>
#include <cstdint>
struct String : std::string {
  using std::string::string;
  String(const std::string &value) : std::string(value) {}
  bool isEmpty() const { return empty(); }
};
struct FakeSerial { void println(const char *) {} };
inline FakeSerial Serial;
