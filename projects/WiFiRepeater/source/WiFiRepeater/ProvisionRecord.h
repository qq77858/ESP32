#pragma once
#include <algorithm>
#include <cstddef>
#include <string>
#include <vector>

namespace wr {
namespace provisioning {

// Each receipt is an independent randomly generated 128-bit provisioning ID
// in 32 lowercase hexadecimal digits. IDs are retained to make reapplying old
// personalized images idempotent, even after a newer password was selected.
static constexpr std::size_t MAX_RECEIPTS = 16;
static constexpr std::size_t MAX_RECORD_LEN = 640;

inline bool lowercaseHex(const std::string& s, std::size_t len) {
  if (s.size() != len) return false;
  for (char c : s)
    if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) return false;
  return true;
}

inline bool validPassword(const std::string& password) {
  if (password.size() < 8 || password.size() > 63) return false;
  for (unsigned char c : password) {
    // WPA2 printable ASCII; the legacy local USB "info" prints JSON.
    // Reject controls, quote and backslash so that field stays JSON-safe.
    if (c < 32u || c > 126u || c == '"' || c == '\\') return false;
  }
  return true;
}

struct Record {
  std::string password;
  std::vector<std::string> receipts;
};

inline bool validReceipts(const std::vector<std::string>& receipts) {
  if (receipts.size() > MAX_RECEIPTS) return false;
  for (std::size_t i = 0; i < receipts.size(); ++i) {
    const std::string& id = receipts[i];
    if (!lowercaseHex(id, 32)) return false;
    if (std::find(receipts.begin(), receipts.begin()+i, id) != receipts.begin()+i)
      return false;
  }
  return true;
}

// All credential and replay-prevention state is inside one NVS string.
// Record version | comma-separated receipts | password (remaining bytes).
// A pipe or comma in a password is safe because it is parsed as the remainder.
inline bool encode(const Record& record, std::string& encoded) {
  if (!validPassword(record.password) || !validReceipts(record.receipts)) return false;
  std::string out = "WRSEC2|";
  for (std::size_t i = 0; i < record.receipts.size(); ++i) {
    if (i) out += ',';
    out += record.receipts[i];
  }
  out += '|';
  out += record.password;
  if (out.size() > MAX_RECORD_LEN) return false;
  encoded.swap(out);
  return true;
}

inline bool decode(const std::string& encoded, Record& record) {
  const char prefix[] = "WRSEC2|";
  const std::size_t begin = sizeof(prefix) - 1;
  if (encoded.size() > MAX_RECORD_LEN || encoded.compare(0, begin, prefix) != 0)
    return false;
  const std::size_t end = encoded.find('|', begin);
  if (end == std::string::npos) return false;
  Record next;
  if (end != begin) {
    std::size_t pos = begin;
    while (pos < end) {
      std::size_t comma = encoded.find(',', pos);
      if (comma == std::string::npos || comma > end) comma = end;
      next.receipts.push_back(encoded.substr(pos, comma-pos));
      if (next.receipts.size() > MAX_RECEIPTS) return false;
      if (comma == end) break;
      pos = comma + 1;
      if (pos == end) return false; // trailing comma
    }
  }
  next.password = encoded.substr(end+1);
  if (!validPassword(next.password) || !validReceipts(next.receipts)) return false;
  record = next;
  return true;
}

enum class ProvisionResult { Apply, AlreadyApplied, Invalid, ReceiptHistoryFull };

inline ProvisionResult apply(Record& record, const std::string& id,
                             const std::string& newPassword) {
  if (!lowercaseHex(id, 32) || !validPassword(newPassword) ||
      !validReceipts(record.receipts) ||
      (!record.password.empty() && !validPassword(record.password)) ||
      (record.password.empty() && !record.receipts.empty()))
    return ProvisionResult::Invalid;
  if (std::find(record.receipts.begin(), record.receipts.end(), id) != record.receipts.end())
    return ProvisionResult::AlreadyApplied;
  if (record.receipts.size() == MAX_RECEIPTS) return ProvisionResult::ReceiptHistoryFull;
  record.password = newPassword;
  record.receipts.push_back(id);
  return ProvisionResult::Apply;
}

// Future legitimate password changes must retain every receipt.
inline bool replacePassword(Record& record, const std::string& newPassword) {
  if (!validReceipts(record.receipts) || !validPassword(record.password) ||
      !validPassword(newPassword)) return false;
  record.password = newPassword;
  return true;
}

} // namespace provisioning
} // namespace wr
