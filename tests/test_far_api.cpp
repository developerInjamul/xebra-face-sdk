#include "core/api/far.h"

#include <cstring>
#include <iostream>
#include <string>
#include <vector>

namespace {

struct TestFailure {
  std::string test_name;
  std::string message;
};

std::vector<TestFailure> g_failures;

#define FAR_EXPECT_TRUE(cond)                                                     \
  do {                                                                            \
    if (!(cond)) {                                                                \
      g_failures.push_back({test_name, std::string("Expected true: ") + #cond}); \
      return;                                                                     \
    }                                                                             \
  } while (false)

#define FAR_EXPECT_EQ(a, b)                                                                     \
  do {                                                                                          \
    if (!((a) == (b))) {                                                                        \
      g_failures.push_back({test_name, std::string("Expected ") + #a + " == " + #b});           \
      return;                                                                                   \
    }                                                                                           \
  } while (false)

#define FAR_EXPECT_NE(a, b)                                                                     \
  do {                                                                                          \
    if (!((a) != (b))) {                                                                        \
      g_failures.push_back({test_name, std::string("Expected ") + #a + " != " + #b});           \
      return;                                                                                   \
    }                                                                                           \
  } while (false)

void test_version_reporting() {
  const char* test_name = "VersionReporting";

  far_version_t version{};
  FAR_EXPECT_EQ(far_get_version(&version), FAR_STATUS_OK);
  FAR_EXPECT_EQ(version.major, FAR_VERSION_MAJOR);
  FAR_EXPECT_EQ(version.minor, FAR_VERSION_MINOR);
  FAR_EXPECT_EQ(version.patch, FAR_VERSION_PATCH);

  const char* version_str = far_version_string();
  FAR_EXPECT_NE(version_str, nullptr);
  FAR_EXPECT_TRUE(std::strlen(version_str) > 0);
  FAR_EXPECT_EQ(std::string(version_str), "0.1.0");

  FAR_EXPECT_EQ(far_get_version(nullptr), FAR_STATUS_INVALID_ARGUMENT);
}

void test_engine_creation_with_default_and_null_config() {
  const char* test_name = "EngineCreationValid";

  far_engine_t engine_default = nullptr;
  const far_config_t cfg = far_config_default();
  FAR_EXPECT_EQ(far_engine_create(&cfg, &engine_default), FAR_STATUS_OK);
  FAR_EXPECT_NE(engine_default, nullptr);
  FAR_EXPECT_EQ(std::string(far_engine_get_last_error(engine_default)), "");
  far_engine_destroy(engine_default);

  far_engine_t engine_null_cfg = nullptr;
  FAR_EXPECT_EQ(far_engine_create(nullptr, &engine_null_cfg), FAR_STATUS_OK);
  FAR_EXPECT_NE(engine_null_cfg, nullptr);
  far_engine_destroy(engine_null_cfg);
}

void test_engine_creation_with_custom_config() {
  const char* test_name = "EngineCreationCustom";

  far_config_t cfg = far_config_default();
  cfg.log_level = FAR_LOG_LEVEL_DEBUG;
  cfg.max_faces = 4u;
  cfg.enable_gpu = 0u;

  far_engine_t engine = nullptr;
  FAR_EXPECT_EQ(far_engine_create(&cfg, &engine), FAR_STATUS_OK);
  FAR_EXPECT_NE(engine, nullptr);
  far_engine_destroy(engine);
}

void test_engine_destruction_null_safe() {
  const char* test_name = "EngineDestructionNullSafe";

  far_engine_destroy(nullptr);
  const char* err = far_engine_get_last_error(nullptr);
  FAR_EXPECT_NE(err, nullptr);
  FAR_EXPECT_TRUE(std::strlen(err) > 0);
}

void test_invalid_configuration() {
  const char* test_name = "InvalidConfiguration";

  // Null output pointer
  const far_config_t valid_cfg = far_config_default();
  FAR_EXPECT_EQ(far_engine_create(&valid_cfg, nullptr), FAR_STATUS_INVALID_ARGUMENT);

  // Invalid struct_size
  far_config_t bad_size = valid_cfg;
  bad_size.struct_size = 0u;
  far_engine_t engine = reinterpret_cast<far_engine_t>(0x1);
  FAR_EXPECT_EQ(far_engine_create(&bad_size, &engine), FAR_STATUS_INVALID_ARGUMENT);
  FAR_EXPECT_EQ(engine, nullptr);

  // Invalid max_faces (0)
  far_config_t zero_faces = valid_cfg;
  zero_faces.max_faces = 0u;
  FAR_EXPECT_EQ(far_engine_create(&zero_faces, &engine), FAR_STATUS_INVALID_ARGUMENT);
  FAR_EXPECT_EQ(engine, nullptr);

  // Invalid max_faces (too large)
  far_config_t too_many_faces = valid_cfg;
  too_many_faces.max_faces = 999u;
  FAR_EXPECT_EQ(far_engine_create(&too_many_faces, &engine), FAR_STATUS_INVALID_ARGUMENT);
  FAR_EXPECT_EQ(engine, nullptr);

  // Invalid log_level
  far_config_t bad_log = valid_cfg;
  bad_log.log_level = static_cast<far_log_level_t>(99);
  FAR_EXPECT_EQ(far_engine_create(&bad_log, &engine), FAR_STATUS_INVALID_ARGUMENT);
  FAR_EXPECT_EQ(engine, nullptr);

  // Invalid enable_gpu flag
  far_config_t bad_gpu = valid_cfg;
  bad_gpu.enable_gpu = 2u;
  FAR_EXPECT_EQ(far_engine_create(&bad_gpu, &engine), FAR_STATUS_INVALID_ARGUMENT);
  FAR_EXPECT_EQ(engine, nullptr);
}

void test_status_strings() {
  const char* test_name = "StatusStrings";

  FAR_EXPECT_EQ(std::string(far_status_string(FAR_STATUS_OK)), "OK");
  FAR_EXPECT_EQ(std::string(far_status_string(FAR_STATUS_INVALID_ARGUMENT)), "Invalid argument");
  FAR_EXPECT_EQ(std::string(far_status_string(FAR_STATUS_OUT_OF_MEMORY)), "Out of memory");
  FAR_EXPECT_EQ(std::string(far_status_string(FAR_STATUS_NOT_INITIALIZED)), "Not initialized");
  FAR_EXPECT_EQ(std::string(far_status_string(FAR_STATUS_UNSUPPORTED)), "Unsupported");
  FAR_EXPECT_EQ(std::string(far_status_string(FAR_STATUS_INTERNAL_ERROR)), "Internal error");
}

}  // namespace

int main() {
  using TestFn = void (*)();
  const std::vector<std::pair<const char*, TestFn>> tests = {
      {"VersionReporting", test_version_reporting},
      {"EngineCreationValid", test_engine_creation_with_default_and_null_config},
      {"EngineCreationCustom", test_engine_creation_with_custom_config},
      {"EngineDestructionNullSafe", test_engine_destruction_null_safe},
      {"InvalidConfiguration", test_invalid_configuration},
      {"StatusStrings", test_status_strings},
  };

  for (const auto& [name, fn] : tests) {
    const size_t before = g_failures.size();
    fn();
    if (g_failures.size() == before) {
      std::cout << "[PASS] " << name << '\n';
    } else {
      std::cout << "[FAIL] " << name << '\n';
    }
  }

  if (!g_failures.empty()) {
    std::cerr << "\nFailures:\n";
    for (const auto& f : g_failures) {
      std::cerr << "  " << f.test_name << ": " << f.message << '\n';
    }
    return 1;
  }

  std::cout << "\nAll " << tests.size() << " test suites passed.\n";
  return 0;
}
