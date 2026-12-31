#pragma once
#include "Arduino.h"
class WebServer {
  public:
  String authorization,csrf,expectedPassword;
  int status=0;
  void sendHeader(const char*, const char*) {}
  String header(const char* key) {
    std::string s(key);
    if(s=="Authorization")return authorization;
    if(s=="X-CSRF-Token")return csrf;
    return String();
  }
  bool authenticate(const char*, const char* p) { return expectedPassword.equalsConstantTime(String(p)); }
  void send(int s,const char*,const char*) {status=s;}
};
