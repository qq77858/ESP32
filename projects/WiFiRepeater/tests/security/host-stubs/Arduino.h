#pragma once
#include <string>
#include <cstddef>
#include <cstdint>
class String {
 public:
  String() = default;
  String(const char* s): s_(s?s:"") {}
  const char* c_str() const { return s_.c_str(); }
  std::size_t length() const { return s_.size(); }
  bool startsWith(const char* prefix) const { return s_.find(prefix)==0; }
  bool equalsConstantTime(const String& x) const { return s_==x.s_; }
 private:
  std::string s_;
};
