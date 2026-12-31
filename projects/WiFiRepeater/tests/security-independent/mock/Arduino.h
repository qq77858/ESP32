#pragma once
#include <cstddef>
#include <cstdint>
#include <string>
class String {
  std::string v_;
 public:
  String() {}
  String(const char*s):v_(s?s:""){}
  const char* c_str() const { return v_.c_str(); }
  std::size_t length() const { return v_.size(); }
  bool startsWith(const char*s) const {return v_.compare(0,std::char_traits<char>::length(s),s)==0;}
  bool equalsConstantTime(const String&s) const {return v_==s.v_;}
};
