#include "core/common/license_verifier.h"

#include <cstdio>
#include <cstdlib>
#include <sstream>
#include <vector>

namespace far {
namespace licensing {

namespace {

// Deterministic keyed FNV-1a 64-bit MAC for zero-dependency offline token verification
// (Step 09 skeleton; swap in Ed25519/libsodium in production release build).
uint64_t ComputeKeyedMac64(const std::string& payload, const std::string& secret) {
  uint64_t hash = 14695981039346656037ULL;
  for (unsigned char c : secret) {
    hash ^= c;
    hash *= 1099511628211ULL;
  }
  hash ^= 0xFFu;
  hash *= 1099511628211ULL;
  for (unsigned char c : payload) {
    hash ^= c;
    hash *= 1099511628211ULL;
  }
  return hash;
}

std::string ToHex64(uint64_t v) {
  char buf[17];
  std::snprintf(buf, sizeof(buf), "%016llx", static_cast<unsigned long long>(v));
  return std::string(buf);
}

std::vector<std::string> SplitToken(const std::string& s) {
  std::vector<std::string> parts;
  std::stringstream ss(s);
  std::string item;
  while (std::getline(ss, item, ':')) {
    parts.push_back(item);
  }
  return parts;
}

bool ParseInt64(const std::string& s, int64_t& out) {
  if (s.empty()) return false;
  char* end = nullptr;
  const long long v = std::strtoll(s.c_str(), &end, 10);
  if (end == s.c_str() || *end != '\0') return false;
  out = static_cast<int64_t>(v);
  return true;
}

}  // namespace

std::string LicenseVerifier::SignToken(const LicenseClaims& claims, const std::string& secret) {
  const std::string payload = "FAR1:" + claims.app_id + ":" +
                              std::to_string(claims.issued_at_sec) + ":" +
                              std::to_string(claims.expires_at_sec) + ":" +
                              std::to_string(claims.offline_grace_sec);
  return payload + ":" + ToHex64(ComputeKeyedMac64(payload, secret));
}

Result<LicenseClaims> LicenseVerifier::VerifyToken(const std::string& token,
                                                   int64_t now_epoch_sec,
                                                   const std::string& secret,
                                                   bool allow_dev_bypass) {
  if (token.empty() || token == "dev-token") {
    if (allow_dev_bypass) {
      return LicenseClaims{};
    }
    return Status::LicenseError("Missing commercial license token");
  }

  const auto parts = SplitToken(token);
  if (parts.size() != 6u || parts[0] != "FAR1" || parts[1].empty()) {
    return Status::LicenseError("Malformed license token format");
  }

  LicenseClaims claims;
  claims.app_id = parts[1];
  if (!ParseInt64(parts[2], claims.issued_at_sec) ||
      !ParseInt64(parts[3], claims.expires_at_sec) ||
      !ParseInt64(parts[4], claims.offline_grace_sec)) {
    return Status::LicenseError("Invalid timestamps in license token");
  }

  const std::string payload = parts[0] + ":" + parts[1] + ":" + parts[2] + ":" + parts[3] + ":" + parts[4];
  const std::string expected_sig = ToHex64(ComputeKeyedMac64(payload, secret));
  if (parts[5] != expected_sig) {
    return Status::LicenseError("License token signature mismatch");
  }

  const int64_t hard_deadline = claims.expires_at_sec + claims.offline_grace_sec;
  if (now_epoch_sec > hard_deadline) {
    return Status::LicenseError("License token expired beyond offline grace window");
  }

  return claims;
}

}  // namespace licensing
}  // namespace far
