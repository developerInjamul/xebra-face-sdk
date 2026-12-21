#include "core/api/far.h"
#include "core/common/license_verifier.h"
#include "core/effects/effect_crypto.h"
#include "core/effects/effect_package.h"

#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <string>

#define FAR_CHECK(cond)                                                          \
  do {                                                                           \
    if (!(cond)) {                                                               \
      std::fprintf(stderr, "Check failed at %s:%d: %s\n", __FILE__, __LINE__,    \
                   #cond);                                                       \
      std::abort();                                                              \
    }                                                                            \
  } while (false)

namespace {

void test_license_token_signing_and_grace() {
  const std::string secret = "test-secret";
  far::licensing::LicenseClaims claims;
  claims.app_id = "com.example.app";
  claims.issued_at_sec = 1000;
  claims.expires_at_sec = 2000;
  claims.offline_grace_sec = 500;

  const std::string token = far::licensing::LicenseVerifier::SignToken(claims, secret);

  // Valid within active window
  auto ok1 = far::licensing::LicenseVerifier::VerifyToken(token, 1500, secret, false);
  FAR_CHECK(ok1.ok());
  FAR_CHECK(ok1.value().app_id == "com.example.app");

  // Valid within offline grace window (2000 < 2300 <= 2500)
  auto ok2 = far::licensing::LicenseVerifier::VerifyToken(token, 2300, secret, false);
  FAR_CHECK(ok2.ok());

  // Expired beyond grace window (2600 > 2500)
  auto exp = far::licensing::LicenseVerifier::VerifyToken(token, 2600, secret, false);
  FAR_CHECK(!exp.ok());
  FAR_CHECK(exp.status().code() == far::StatusCode::LicenseError);

  // Tampered token rejected
  std::string tampered = token;
  tampered.back() = (tampered.back() == '0') ? '1' : '0';
  auto bad_sig = far::licensing::LicenseVerifier::VerifyToken(tampered, 1500, secret, false);
  FAR_CHECK(!bad_sig.ok());
  FAR_CHECK(bad_sig.status().code() == far::StatusCode::LicenseError);

  // C API far_engine_create rejects invalid license_token with FAR_STATUS_LICENSE_ERROR
  far_config_t cfg = far_config_default();
  cfg.license_token = "FAR1.invalid.token";
  far_engine_t engine = nullptr;
  FAR_CHECK(far_engine_create(&cfg, &engine) == FAR_STATUS_LICENSE_ERROR);
  FAR_CHECK(engine == nullptr);
}

void test_far_encrypted_package_roundtrip() {
  const std::string json = R"({
    "version": 1,
    "name": "Encrypted Glasses",
    "nodes": [
      { "id": "g1", "type": "accessory_3d", "anchor": "nose_tip", "enabled": true }
    ]
  })";

  const std::string enc = far::effects::EffectCrypto::Encrypt(json, "");
  FAR_CHECK(far::effects::EffectCrypto::IsEncryptedEnvelope(enc));

  auto pkg_res = far::effects::EffectPackage::ParseFromString(enc);
  FAR_CHECK(pkg_res.ok());
  FAR_CHECK(pkg_res.value().name == "Encrypted Glasses");
  FAR_CHECK(pkg_res.value().nodes.size() == 1u);

  // Tampered ciphertext fails integrity check
  std::string bad_enc = enc;
  bad_enc.back() = (bad_enc.back() == 'a') ? 'b' : 'a';
  auto bad_res = far::effects::EffectPackage::ParseFromString(bad_enc);
  FAR_CHECK(!bad_res.ok());
}

}  // namespace

int main() {
  test_license_token_signing_and_grace();
  test_far_encrypted_package_roundtrip();
  return 0;
}
