#include "Security.h"
#include <Preferences.h>
#include <esp_random.h>
#include <bootloader_random.h>

namespace wr {
namespace {
bool isHexPassword(const String& s, size_t length) {
  if (s.length() != length) return false;
  for (size_t i = 0; i < s.length(); ++i) {
    char c = s[i];
    if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) return false;
  }
  return true;
}
bool validPassword(const String& s) {
  return isHexPassword(s, 16) || isHexPassword(s, 32);
}

String randomHex128() {
  uint8_t bytes[16];
  // Security.begin() is an early-boot operation before ANY Wi-Fi, Bluetooth,
  // or ADC initialization. Espressif requires explicit RF-off entropy before
  // using the HWRNG in this mode and disabling it before starting RF/ADC.
  bootloader_random_enable();
  esp_fill_random(bytes, sizeof(bytes));
  bootloader_random_disable();
  static const char hexDigits[] = "0123456789abcdef";
  char out[33];
  for (size_t i = 0; i < sizeof(bytes); ++i) {
    out[2*i] = hexDigits[bytes[i] >> 4];
    out[2*i+1] = hexDigits[bytes[i] & 15];
  }
  out[32] = 0;
  return String(out);
}

void securityHeaders(WebServer& server) {
  server.sendHeader("Cache-Control", "no-store");
  server.sendHeader("X-Content-Type-Options", "nosniff");
  server.sendHeader("X-Frame-Options", "DENY");
}
} // namespace

bool Security::begin() {
  ready_ = false;
  generated_ = false;
  password_ = "";
  csrf_ = "";

  // Preserve the exact known credential across OTA transitions from the v1.2.0
  // LD2410C app. NEVER alter its namespace; the old app may be booted again.
  Preferences oldPrefs;
  if (oldPrefs.begin("radar", true)) {
    const String inherited = oldPrefs.getString("admin", "");
    oldPrefs.end();
    if (isHexPassword(inherited, 16)) password_ = inherited;
  }

  if (!validPassword(password_)) {
    Preferences prefs;
    if (!prefs.begin("wr-sec", false)) return false;
    password_ = prefs.getString("admin", "");
    if (!isHexPassword(password_, 32)) {
      password_ = randomHex128();
      if (!isHexPassword(password_, 32) ||
          prefs.putString("admin", password_) != password_.length() ||
          prefs.getString("admin", "") != password_) {
        prefs.end();
        password_ = "";
        return false;
      }
      generated_ = true;
    }
    prefs.end();
  }

  csrf_ = randomHex128();
  ready_ = validPassword(password_) && isHexPassword(csrf_, 32);
  return ready_;
}

bool Security::authorized(WebServer& server) const {
  if (!ready_) return false;
  if (!server.header("Authorization").startsWith("Basic ")) return false;
  return server.authenticate("admin", password_.c_str());
}

bool Security::tokenValid(WebServer& server) const {
  if (!ready_) return false;
  String token = server.header("X-CSRF-Token");
  // Legacy clients can obtain the same capability from an authenticated page.
  // If both headers are supplied, the current header is authoritative.
  if (!token.length()) token = server.header("X-OTA-Token");
  return token.length() == csrf_.length() && token.equalsConstantTime(csrf_);
}

bool Security::require(WebServer& server, bool mutation) {
  securityHeaders(server);
  if (!authorized(server)) {
    server.sendHeader("WWW-Authenticate", "Basic realm=\"WiFi-Repeater\"");
    server.send(401, "application/json", "{\"ok\":false,\"error\":\"Authentication required\"}");
    return false;
  }
  if (mutation && !tokenValid(server)) {
    server.send(403, "application/json", "{\"ok\":false,\"error\":\"Invalid session token\"}");
    return false;
  }
  return true;
}

} // namespace wr
