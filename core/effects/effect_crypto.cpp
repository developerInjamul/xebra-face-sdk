#include "core/effects/effect_crypto.h"

#include <cstdio>

namespace far {
namespace effects {

namespace {

constexpr const char* kMagicPrefix = "FAR1ENC:";
constexpr const char* kDefaultBundleKey = "xebra-far-v1-bundle-key";

uint64_t MixKey(const std::string& key, uint64_t index) {
  uint64_t h = 14695981039346656037ULL ^ index;
  for (unsigned char c : key) {
    h ^= c;
    h *= 1099511628211ULL;
  }
  return h ^ (h >> 33);
}

uint64_t IntegrityTag(const std::string& data, const std::string& key) {
  uint64_t h = 14695981039346656037ULL;
  for (unsigned char c : key) {
    h ^= c;
    h *= 1099511628211ULL;
  }
  for (unsigned char c : data) {
    h ^= c;
    h *= 1099511628211ULL;
  }
  return h;
}

std::string HexByte(uint8_t b) {
  char buf[3];
  std::snprintf(buf, sizeof(buf), "%02x", b);
  return std::string(buf);
}

bool FromHex(const std::string& hex, std::string& out) {
  if (hex.size() % 2u != 0u) return false;
  out.clear();
  out.reserve(hex.size() / 2u);
  for (size_t i = 0; i < hex.size(); i += 2u) {
    unsigned int val = 0u;
    if (std::sscanf(hex.substr(i, 2u).c_str(), "%02x", &val) != 1) {
      return false;
    }
    out.push_back(static_cast<char>(val));
  }
  return true;
}

}  // namespace

bool EffectCrypto::IsEncryptedEnvelope(const std::string& bytes) {
  return bytes.compare(0, 8, kMagicPrefix) == 0;
}

std::string EffectCrypto::Encrypt(const std::string& plaintext, const std::string& key) {
  const std::string& k = key.empty() ? std::string(kDefaultBundleKey) : key;
  const uint64_t tag = IntegrityTag(plaintext, k);
  char tag_hex[17];
  std::snprintf(tag_hex, sizeof(tag_hex), "%016llx", static_cast<unsigned long long>(tag));

  std::string out = std::string(kMagicPrefix) + tag_hex + ":";
  out.reserve(out.size() + plaintext.size() * 2u);
  for (size_t i = 0; i < plaintext.size(); ++i) {
    const uint8_t mask = static_cast<uint8_t>(MixKey(k, i) & 0xFFu);
    const uint8_t enc = static_cast<uint8_t>(plaintext[i]) ^ mask;
    out += HexByte(enc);
  }
  return out;
}

Result<std::string> EffectCrypto::Decrypt(const std::string& envelope, const std::string& key) {
  if (!IsEncryptedEnvelope(envelope)) {
    return Status::EffectError("Missing FAR1ENC header");
  }
  // Format: FAR1ENC:<16-hex-tag>:<hex-ciphertext>
  if (envelope.size() < 26u || envelope[24] != ':') {
    return Status::EffectError("Malformed encrypted .far envelope");
  }
  const std::string tag_hex = envelope.substr(8u, 16u);
  const std::string cipher_hex = envelope.substr(25u);

  std::string cipher_bytes;
  if (!FromHex(cipher_hex, cipher_bytes)) {
    return Status::EffectError("Invalid hex payload in encrypted .far");
  }

  const std::string& k = key.empty() ? std::string(kDefaultBundleKey) : key;
  std::string plain;
  plain.resize(cipher_bytes.size());
  for (size_t i = 0; i < cipher_bytes.size(); ++i) {
    const uint8_t mask = static_cast<uint8_t>(MixKey(k, i) & 0xFFu);
    plain[i] = static_cast<char>(static_cast<uint8_t>(cipher_bytes[i]) ^ mask);
  }

  char expected_hex[17];
  std::snprintf(expected_hex, sizeof(expected_hex), "%016llx",
                static_cast<unsigned long long>(IntegrityTag(plain, k)));
  if (tag_hex != expected_hex) {
    return Status::EffectError("Encrypted .far integrity check failed");
  }

  return plain;
}

}  // namespace effects
}  // namespace far
