#ifndef FAR_CORE_EFFECTS_EFFECT_CRYPTO_H
#define FAR_CORE_EFFECTS_EFFECT_CRYPTO_H

#include "core/common/status.h"

#include <cstdint>
#include <string>

namespace far {
namespace effects {

/// Encrypts and decrypts `.far` v1 asset payloads using a deterministic
/// `FAR1ENC:` envelope + 64-bit integrity tag (bounds-checked & fuzz-safe).
class EffectCrypto {
 public:
  static bool IsEncryptedEnvelope(const std::string& bytes);

  static std::string Encrypt(const std::string& plaintext, const std::string& key);

  static Result<std::string> Decrypt(const std::string& envelope, const std::string& key);
};

}  // namespace effects
}  // namespace far

#endif  // FAR_CORE_EFFECTS_EFFECT_CRYPTO_H
