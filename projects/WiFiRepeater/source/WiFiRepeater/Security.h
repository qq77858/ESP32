#pragma once
#include <Arduino.h>
#include <WebServer.h>

namespace wr {

// A boot-local CSRF capability; every access still requires HTTP Basic auth.
// Keep the web listener on trusted local networks; HTTP Basic is NOT encrypted.
class Security {
 public:
  // EARLY BOOT only: RF (Wi-Fi/Bluetooth) and ADC must not be initialized.
  bool begin();
  bool require(WebServer& server, bool mutation = false);
  // Non-responding check for multipart upload callbacks.
  bool authorized(WebServer& server) const;
  bool tokenValid(WebServer& server) const;
  String csrfToken() const { return csrf_; }
  String setupPassword() const { return password_; }
  String adminUser() const { return String("admin"); }
  bool newlyProvisioned() const { return generated_; }

 private:
  String password_;
  String csrf_;
  bool ready_ = false;
  bool generated_ = false;
};

} // namespace wr
