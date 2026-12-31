#pragma once
#include <Arduino.h>
#include <WebServer.h>
#include "Security.h"
#include "OtaImageGate.h"

namespace wr {

class Ota {
 public:
  void registerRoutes(WebServer& server, Security& security);
  // Call from the single main-loop thread after server.handleClient() returns.
  void tick();
  bool busy() const { return seen_ || begun_ || rebootPending_; }
 private:
  WebServer* server_ = nullptr;
  Security* security_ = nullptr;
  bool seen_ = false, begun_ = false, complete_ = false, rebootPending_ = false;
  uint32_t rebootAt_ = 0;
  size_t expected_ = 0, received_ = 0, headerLen_ = 0;
  uint8_t header_[36]{};
  const char* error_ = nullptr;
  int httpError_ = 400;
  OtaImageGate gate_;
  void upload();
  void finish();
  void fail(const char* why, int status = 400);
  void clear();
};

} // namespace wr
