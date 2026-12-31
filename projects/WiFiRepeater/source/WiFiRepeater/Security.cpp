#include "Security.h"
#include "ProvisionRecord.h"
#include <nvs.h>
#include <nvs_flash.h>
#include <esp_random.h>
#include <bootloader_random.h>
#include <esp_wifi.h>
#include <cstring>
#include <utility>

// A personalized build supplies an ignored header in its PRIVATE sketch copy.
// A public/generic build contains neither macro nor any preset password.
#ifdef __has_include
#if __has_include("PrivateProvisioning.h")
#include "PrivateProvisioning.h"
#endif
#endif
#if defined(WR_INITIAL_ADMIN_PASSWORD) != defined(WR_PROVISION_ID)
#error "Private provisioning requires both password and receipt ID"
#endif

namespace wr {
namespace {
constexpr const char* SECURITY_NAMESPACE = "wr-sec";
constexpr const char* ADMIN_RECORD_KEY = "admin_v2";
constexpr const char* LEGACY_ADMIN_KEY = "admin";

class ScopedNvs {
 public:
  explicit ScopedNvs(const char* name, nvs_open_mode_t mode) {
    err = nvs_open(name, mode, &handle);
  }
  ~ScopedNvs() { if (err == ESP_OK) nvs_close(handle); }
  nvs_handle_t handle{};
  esp_err_t err{};
  ScopedNvs(const ScopedNvs&) = delete;
  ScopedNvs& operator=(const ScopedNvs&) = delete;
};

enum class ReadResult { Found, Missing, Error };

// Distinguish actual absence from wrong value type, truncation or storage
// errors; malformed credential state must never turn into a fresh password.
ReadResult readString(nvs_handle_t handle, const char* key, std::string& result,
                      size_t maxLen) {
  char buf[provisioning::MAX_RECORD_LEN + 1];
  if (maxLen > provisioning::MAX_RECORD_LEN) return ReadResult::Error;
  size_t length = maxLen + 1;
  esp_err_t err = nvs_get_str(handle, key, buf, &length);
  if (err == ESP_ERR_NVS_NOT_FOUND) return ReadResult::Missing;
  if (err != ESP_OK || length == 0 || length > maxLen + 1 || buf[length-1] != '\0')
    return ReadResult::Error;
  result.assign(buf, length-1);
  return ReadResult::Found;
}

bool saveAndVerify(nvs_handle_t handle, const char* key, const std::string& value,
                   size_t maxLen) {
  if (value.empty() || value.size() > maxLen ||
      nvs_set_str(handle, key, value.c_str()) != ESP_OK ||
      nvs_commit(handle) != ESP_OK) return false;
  std::string actual;
  return readString(handle, key, actual, maxLen) == ReadResult::Found && actual == value;
}

String hex128(const uint8_t (&bytes)[16]) {
  static const char hexDigits[] = "0123456789abcdef";
  char out[33];
  for (size_t i = 0; i < sizeof(bytes); ++i) {
    out[2*i] = hexDigits[bytes[i] >> 4];
    out[2*i+1] = hexDigits[bytes[i] & 15];
  }
  out[32] = 0;
  return String(out);
}

String randomHex128() {
  uint8_t bytes[16];
  // Security.begin() is an early-boot operation before ANY Wi-Fi, Bluetooth,
  // or ADC initialization. Espressif requires explicit RF-off entropy before
  // using the HWRNG in this mode and disabling it before starting RF/ADC.
  bootloader_random_enable();
  esp_fill_random(bytes, sizeof(bytes));
  bootloader_random_disable();
  return hex128(bytes);
}

String randomHex128Live() {
  // Never toggle bootloader SAR ADC entropy while the Wi-Fi RF subsystem is
  // active. This API is used in the synchronous Wi-Fi WebServer loop.
  wifi_mode_t mode = WIFI_MODE_NULL;
  uint8_t channel = 0;
  wifi_second_chan_t secondary = WIFI_SECOND_CHAN_NONE;
  if (esp_wifi_get_mode(&mode) != ESP_OK || mode == WIFI_MODE_NULL ||
      esp_wifi_get_channel(&channel, &secondary) != ESP_OK || channel == 0)
    return String();
  uint8_t bytes[16];
  esp_fill_random(bytes, sizeof(bytes)); // RF enables the hardware entropy source
  return hex128(bytes);
}

bool passwordEqual(const String& lhs, const String& rhs) {
  const size_t aLen = lhs.length(), bLen = rhs.length();
  if (aLen > 63 || bLen > 63) return false;
  uint8_t a[63] = {}, b[63] = {};
  if (aLen) memcpy(a, lhs.c_str(), aLen);
  if (bLen) memcpy(b, rhs.c_str(), bLen);
  // Compare all 63 possible positions instead of a password-dependent prefix.
  // Length and content contribute to the same final difference.
  volatile unsigned diff = unsigned(aLen ^ bLen);
  for (size_t i = 0; i < sizeof(a); ++i) diff |= unsigned(a[i] ^ b[i]);
  return diff == 0;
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
  recordPresent_ = false;
  password_ = "";
  csrf_ = "";

  ScopedNvs prefs(SECURITY_NAMESPACE, NVS_READWRITE);
  if (prefs.err != ESP_OK) return false;

  provisioning::Record record;
  std::string encoded;
  const ReadResult readRecord = readString(
      prefs.handle, ADMIN_RECORD_KEY, encoded, provisioning::MAX_RECORD_LEN);
  if (readRecord == ReadResult::Error ||
      (readRecord == ReadResult::Found && !provisioning::decode(encoded, record)))
    return false; // fail closed; never replace an unreadable custom credential
  recordPresent_ = readRecord == ReadResult::Found;

#if defined(WR_INITIAL_ADMIN_PASSWORD) && defined(WR_PROVISION_ID)
  // Use explicit sizes so accidental embedded NUL in a C literal is rejected.
  // Do not print the private password, ID, or NVS content during provisioning.
  static const char requestedPassword[] = WR_INITIAL_ADMIN_PASSWORD;
  static const char requestedId[] = WR_PROVISION_ID;
  const std::string requested(requestedPassword, sizeof(requestedPassword)-1);
  const std::string id(requestedId, sizeof(requestedId)-1);
  const provisioning::ProvisionResult provision = provisioning::apply(record, id, requested);
  if (provision == provisioning::ProvisionResult::Apply) {
    // Credential and receipts commit as ONE NVS entry. An interrupted boot
    // can retry the same ID if no record was committed; it won't override
    // a later change after the receipt is committed.
    if (!provisioning::encode(record, encoded) ||
        !saveAndVerify(prefs.handle, ADMIN_RECORD_KEY, encoded, provisioning::MAX_RECORD_LEN))
      return false;
    generated_ = true;
  } else if (provision != provisioning::ProvisionResult::AlreadyApplied) {
    return false; // invalid private input or full receipt history
  }
  password_ = String(record.password.c_str());
  recordPresent_ = true;
#else
  if (readRecord == ReadResult::Found) {
    // Prior custom provisioning takes precedence over an old radar credential.
    password_ = String(record.password.c_str());
  } else {
    // Preserve known RC1 behavior only when no custom record exists.
    // Never write anything to the legacy LD2410C namespace.
    ScopedNvs oldPrefs("radar", NVS_READONLY);
    std::string inherited;
    if (oldPrefs.err == ESP_OK) {
      const ReadResult oldRead = readString(oldPrefs.handle, LEGACY_ADMIN_KEY, inherited, 63);
      if (oldRead == ReadResult::Error) return false;
      if (oldRead == ReadResult::Found && !provisioning::lowercaseHex(inherited, 16))
        return false;
      if (oldRead == ReadResult::Found) password_ = String(inherited.c_str());
    } else if (oldPrefs.err != ESP_ERR_NVS_NOT_FOUND) {
      return false;
    }
    if (!password_.length()) {
      // The pre-RC2 generic firmware stores its 32-hex random password here.
      std::string existing;
      const ReadResult oldRandom = readString(prefs.handle, LEGACY_ADMIN_KEY, existing, 63);
      if (oldRandom == ReadResult::Error) return false;
      if (oldRandom == ReadResult::Found) {
        if (!provisioning::lowercaseHex(existing, 32)) return false;
        password_ = String(existing.c_str());
      } else {
        password_ = randomHex128();
        existing.assign(password_.c_str(), password_.length());
        if (!provisioning::lowercaseHex(existing, 32) ||
            !saveAndVerify(prefs.handle, LEGACY_ADMIN_KEY, existing, 63)) {
          password_ = "";
          return false;
        }
        generated_ = true;
      }
    }
  }
#endif

  csrf_ = randomHex128();
  ready_ = provisioning::validPassword(std::string(password_.c_str(), password_.length())) &&
           provisioning::lowercaseHex(std::string(csrf_.c_str(), csrf_.length()), 32);

  return ready_;
}

PasswordChangeResult Security::failStorage() {
  // A failed commit/read-back may have applied the new NVS value; using the
  // stale runtime credential after that is unsafe. Refuse all web auth until
  // reboot reopens and validates the actual stored state.
  ready_ = false;
  password_ = "";
  csrf_ = "";
  return PasswordChangeResult::STORAGE;
}

PasswordChangeResult Security::changePassword(
    const String& current, const String& replacement) {
  if (!ready_) return PasswordChangeResult::NOT_READY;
  if (!passwordEqual(current, password_)) return PasswordChangeResult::AUTH_FAILED;
  if (!provisioning::validPassword(std::string(replacement.c_str(), replacement.length())) ||
      passwordEqual(replacement, password_))
    return PasswordChangeResult::INVALID;

  // Allocate/validate the candidate and fresh session capability BEFORE making
  // any durable change. A repeated RNG result is treated as unavailable.
  String candidate(replacement);
  String token = randomHex128Live();
  if (!passwordEqual(candidate, replacement) ||
      !provisioning::lowercaseHex(std::string(token.c_str(), token.length()), 32) ||
      token.equalsConstantTime(csrf_))
    return PasswordChangeResult::NOT_READY;

  ScopedNvs prefs(SECURITY_NAMESPACE, NVS_READWRITE);
  if (prefs.err != ESP_OK) return failStorage();
  provisioning::Record record;
  std::string encoded;
  const ReadResult readRecord = readString(
      prefs.handle, ADMIN_RECORD_KEY, encoded, provisioning::MAX_RECORD_LEN);
  if (readRecord == ReadResult::Error ||
      (recordPresent_ != (readRecord == ReadResult::Found)))
    return failStorage();
  if (readRecord == ReadResult::Found) {
    if (!provisioning::decode(encoded, record) ||
        !passwordEqual(String(record.password.c_str()), password_))
      return failStorage();
  } else {
    // Upgrade a no-record legacy/random credential; no receipts exist yet.
    // Never write the old credential key or the radar namespace.
    record.password.assign(password_.c_str(), password_.length());
  }
  const std::string newPassword(candidate.c_str(), candidate.length());
  if (!provisioning::replacePassword(record, newPassword) ||
      !provisioning::encode(record, encoded) ||
      !saveAndVerify(prefs.handle, ADMIN_RECORD_KEY, encoded, provisioning::MAX_RECORD_LEN))
    return failStorage();

  // Commit succeeded and exact NVS record was read back. Revoke the old Basic
  // credentials and CSRF capability before the HTTP handler sends its reply.
  password_ = std::move(candidate);
  csrf_ = std::move(token);
  recordPresent_ = true;
  if (!passwordEqual(password_, replacement) || csrf_.length() != 32)
    return failStorage();
  return PasswordChangeResult::OK;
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
