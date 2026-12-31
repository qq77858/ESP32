#pragma once
#include "Arduino.h"
class WebServer {
 public:
  String header(const char*) { return String(); }
  bool authenticate(const char*,const char*) { return false; }
  void sendHeader(const char*,const char*) {}
  void send(int,const char*,const char*) {}
};
