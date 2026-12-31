#pragma once
#include "Arduino.h"
#include <string>
#include <map>
class WebServer {
 public:
  std::map<std::string,std::string> requestHeaders;
  std::string suppliedPassword;
  int responseStatus=0;
  String header(const char* name) { return String(requestHeaders[name].c_str()); }
  bool authenticate(const char* user,const char* pass) {
    return std::string(user)=="admin" && suppliedPassword==pass;
  }
  void sendHeader(const char*,const char*) {}
  void send(int status,const char*,const char*) { responseStatus=status; }
};
