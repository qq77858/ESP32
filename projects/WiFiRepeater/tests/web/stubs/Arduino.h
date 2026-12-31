#pragma once
#include <string>
#define PROGMEM
class String {
  std::string s;
public:
  String()=default;
  String(const char* x):s(x){}
  String(std::string x):s(std::move(x)){}
  size_t length() const {return s.length();}
  void reserve(size_t n){s.reserve(n);}
  char operator[](size_t n)const{return s[n];}
  String& operator+=(char x){s+=x;return *this;}
  String& operator+=(const char* x){s+=x;return *this;}
  bool operator==(const char* x)const{return s==x;}
  String operator+(const String& x)const{return s+x.s;}
  const std::string& str()const{return s;}
};
