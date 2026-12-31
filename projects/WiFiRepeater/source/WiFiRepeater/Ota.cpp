#include "Ota.h"
#include <Update.h>
#include <esp_ota_ops.h>
#include <esp_partition.h>
#include <string.h>

namespace wr {
namespace {
bool parseDecimal(const String& s, size_t limit, size_t& value) {
  value = 0;
  if (!s.length()) return false;
  for (size_t i = 0; i < s.length(); ++i) {
    char c = s[i];
    if (c < '0' || c > '9') return false;
    unsigned digit = unsigned(c - '0');
    if (value > limit / 10 ||
        (value == limit / 10 && digit > limit % 10)) return false;
    value = 10 * value + digit;
  }
  return true;
}

bool isKnownSlot(const esp_partition_t* p) {
  if (!p || p->type != ESP_PARTITION_TYPE_APP || p->size != OtaImageGate::MAX_SLOT)
    return false;
  return (p->subtype == ESP_PARTITION_SUBTYPE_APP_OTA_0 && p->address == 0x10000) ||
         (p->subtype == ESP_PARTITION_SUBTYPE_APP_OTA_1 && p->address == 0x150000);
}
void jsonError(WebServer& server, int status, const char* why) {
  // All errors originate from fixed local strings, never user/form text.
  String body = F("{\"ok\":false,\"error\":\"");
  body += why; body += F("\"}");
  server.send(status, "application/json", body);
}
} // namespace

void Ota::registerRoutes(WebServer& server, Security& security) {
  server_ = &server;
  security_ = &security;
  server.on("/api/ota", HTTP_POST, [this]() { finish(); }, [this]() { upload(); });
}

void Ota::fail(const char* why, int status) {
  if (!error_) { error_ = why; httpError_ = status; }
  complete_ = false;
  // Abort only the Update session we own.
  if (begun_) { Update.abort(); begun_ = false; }
}

void Ota::clear() {
  if (begun_) { Update.abort(); begun_ = false; }
  seen_ = false;
  complete_ = false;
  expected_ = received_ = headerLen_ = 0;
  error_ = nullptr;
  httpError_ = 400;
}

void Ota::upload() {
  WebServer& server = *server_;
  HTTPUpload& u = server.upload();
  if (u.status == UPLOAD_FILE_START) {
    // A multipart POST may contain multiple file parts. Reject the complete
    // request rather than commit whichever file happens to come last.
    if (seen_) { fail("Exactly one firmware field is required"); return; }
    clear();
    seen_ = true;
    if (!security_->authorized(server) || !security_->tokenValid(server)) {
      fail("Unauthorized upload", 403); return;
    }
    if (rebootPending_ || Update.isRunning()) { fail("Device busy", 409); return; }
    if (u.name != "firmware") { fail("Wrong multipart form field"); return; }
    const esp_partition_t* running = esp_ota_get_running_partition();
    const esp_partition_t* next = esp_ota_get_next_update_partition(nullptr);
    if (!isKnownSlot(running) || !isKnownSlot(next) ||
        running->address == next->address) {
      fail("OTA partition layout is not compatible", 409); return;
    }
    if (!parseDecimal(server.header("X-Firmware-Size"), next->size, expected_) ||
        expected_ < OtaImageGate::MIN_IMAGE) {
      fail("Invalid firmware size"); return;
    }
    gate_.reset(expected_);
    return;
  }
  if (u.status == UPLOAD_FILE_ABORTED) { fail("Upload aborted"); return; }
  if (!seen_ || error_) return;

  if (u.status == UPLOAD_FILE_WRITE) {
    if (!gate_.feed(u.buf, u.currentSize)) { fail(gate_.diagnostic()); return; }
    size_t i = 0;
    if (headerLen_ < sizeof(header_)) {
      size_t take = u.currentSize;
      if (take > sizeof(header_) - headerLen_) take = sizeof(header_) - headerLen_;
      memcpy(header_ + headerLen_, u.buf, take);
      headerLen_ += take;
      i = take;
      // Defer Update.begin until header and app descriptor are validated.
      if (headerLen_ == sizeof(header_)) {
        if (!gate_.headerValidated()) { fail("Invalid application header"); return; }
        if (!Update.begin(expected_, U_FLASH)) { fail("Could not begin OTA", 500); return; }
        begun_ = true;
        if (Update.write(header_, sizeof(header_)) != sizeof(header_)) {
          fail("Could not write application header", 500); return;
        }
      }
    }
    if (i < u.currentSize &&
        (!begun_ || Update.write(u.buf + i, u.currentSize - i) != u.currentSize - i)) {
      fail("Flash write failed", 500); return;
    }
    received_ += u.currentSize;
    return;
  }
  if (u.status == UPLOAD_FILE_END) {
    if (!begun_ || !gate_.complete() || received_ != expected_ || u.totalSize != expected_) {
      fail("Incomplete or malformed application image"); return;
    }
    // Do NOT select a boot partition here: wait for the complete HTTP request.
    complete_ = true;
  }
}

void Ota::finish() {
  WebServer& server = *server_;
  if (!security_->require(server, true)) { clear(); return; }
  if (rebootPending_) { clear(); jsonError(server, 409, "Device busy"); return; }
  if (!seen_ || !complete_ || !begun_ || error_) {
    const char* why = error_ ? error_ : "No complete firmware uploaded";
    int status = error_ ? httpError_ : 400;
    clear();
    jsonError(server, status, why);
    return;
  }
  // Arduino core Update.end(false) verifies complete bytes and selects the
  // target using esp_ota_set_boot_partition (SDK validates the application,
  // including its appended hash). It is not a guarantee of signature trust or
  // of bootloader rollback functionality on this device.
  const bool ok = Update.end(false);
  if (!ok && Update.isRunning()) Update.abort();
  begun_ = false;
  clear();
  if (!ok) { jsonError(server, 400, "Application image verification failed"); return; }

  server.send(200, "application/json",
              "{\"ok\":true,\"message\":\"Verified. Rebooting into new firmware.\"}");
  rebootPending_ = true;
  rebootAt_ = millis();
}

void Ota::tick() {
  // WebServer 2.0.17 parses multipart synchronously inside handleClient().
  // If parsing failed and the request handler did not run, clear/abort any
  // remaining in-progress state before the next request can arrive.
  if (seen_ || begun_) clear();
  if (rebootPending_ && uint32_t(millis() - rebootAt_) >= 1500u) ESP.restart();
}

} // namespace wr
