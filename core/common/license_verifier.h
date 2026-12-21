#ifndef FAR_CORE_COMMON_LICENSE_VERIFIER_H
#define FAR_CORE_COMMON_LICENSE_VERIFIER_H

#include "core/common/status.h"

#include <cstdint>
#include <string>

namespace far {
namespace licensing {

struct LicenseClaims {
  std::string app_id;
  int64_t issued_at_sec = 0;
  int64_t expires_at_sec = 0;
  int64_t offline_grace_sec = 7 * 24 * 3600;  // 7-day offline grace default
};

/// Verifies signed SDK license tokens offline (with grace window) strictly off the render path.
///
/// Token format (v1): "FAR1:<app_id>:<issued_sec>:<expires_sec>:<grace_sec>:<fnv64_hex_sig>"
class LicenseVerifier {
 public:
  /// Signs a v1 token (for tests / local tooling).
  static std::string SignToken(const LicenseClaims& claims, const std::string& secret);

  /// Verifies a token against `now_epoch_sec` and `secret`.
  /// Empty or "dev-token" is allowed only when `allow_dev_bypass` is true.
  static Result<LicenseClaims> VerifyToken(const std::string& token,
                                           int64_t now_epoch_sec,
                                           const std::string& secret,
                                           bool allow_dev_bypass = true);
};

}  // namespace licensing
}  // namespace far

#endif  // FAR_CORE_COMMON_LICENSE_VERIFIER_H
