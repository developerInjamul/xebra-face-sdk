#include "core/api/far.h"

#include <atomic>
#include <cstring>
#include <iostream>
#include <string>
#include <thread>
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
  FAR_EXPECT_EQ(std::string(version_str), "1.0.0");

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
  FAR_EXPECT_EQ(std::string(far_status_string(FAR_STATUS_LICENSE_ERROR)), "License error");
  FAR_EXPECT_EQ(std::string(far_status_string(FAR_STATUS_GPU_ERROR)), "GPU error");
  FAR_EXPECT_EQ(std::string(far_status_string(FAR_STATUS_MODEL_ERROR)), "Model error");
  FAR_EXPECT_EQ(std::string(far_status_string(FAR_STATUS_EFFECT_ERROR)), "Effect error");
}

void test_frame_process_and_gpu_lifecycle() {
  const char* test_name = "FrameProcessAndGpuLifecycle";

  far_config_t cfg = far_config_default();
  cfg.model_dir = "/tmp/models";
  cfg.license_token = "dev-token";
  cfg.quality_tier = FAR_QUALITY_TIER_MEDIUM;

  far_engine_t engine = nullptr;
  FAR_EXPECT_EQ(far_engine_create(&cfg, &engine), FAR_STATUS_OK);

  // Release GPU before any process call must succeed safely.
  FAR_EXPECT_EQ(far_engine_release_gpu(engine), FAR_STATUS_OK);
  FAR_EXPECT_EQ(far_engine_release_gpu(nullptr), FAR_STATUS_OK);

  std::vector<uint8_t> rgba(1280u * 720u * 4u, 255u);
  far_frame_t frame = far_frame_default();
  frame.width = 1280u;
  frame.height = 720u;
  frame.stride = 1280u * 4u;
  frame.data = rgba.data();
  frame.data_size = rgba.size();
  frame.rotation_degrees = 90;
  frame.is_mirrored = 1u;

  far_texture_t out_tex = far_texture_default();
  FAR_EXPECT_EQ(far_engine_process(engine, &frame, &out_tex), FAR_STATUS_OK);
  FAR_EXPECT_EQ(out_tex.width, 1280u);
  FAR_EXPECT_EQ(out_tex.height, 720u);
  FAR_EXPECT_EQ(out_tex.format, FAR_PIXEL_FORMAT_RGBA8888);

  // Invalid frame struct_size & rotation rejected.
  far_frame_t bad_frame = frame;
  bad_frame.struct_size = 0u;
  FAR_EXPECT_EQ(far_engine_process(engine, &bad_frame, &out_tex), FAR_STATUS_INVALID_ARGUMENT);

  bad_frame = frame;
  bad_frame.rotation_degrees = 45;
  FAR_EXPECT_EQ(far_engine_process(engine, &bad_frame, &out_tex), FAR_STATUS_INVALID_ARGUMENT);

  FAR_EXPECT_EQ(far_engine_release_gpu(engine), FAR_STATUS_OK);
  far_engine_destroy(engine);
}

void test_beauty_and_effects_thread_safety() {
  const char* test_name = "BeautyAndEffectsThreadSafety";

  far_engine_t engine = nullptr;
  FAR_EXPECT_EQ(far_engine_create(nullptr, &engine), FAR_STATUS_OK);

  far_effect_t effect = nullptr;
  FAR_EXPECT_EQ(far_effect_load(engine, "effects/sample.far", &effect), FAR_STATUS_OK);
  FAR_EXPECT_NE(effect, nullptr);

  // Reject invalid struct_size on beauty params.
  far_beauty_params_t bad_beauty = far_beauty_params_default();
  bad_beauty.struct_size = 0u;
  FAR_EXPECT_EQ(far_set_beauty(engine, &bad_beauty), FAR_STATUS_INVALID_ARGUMENT);

  std::vector<uint8_t> rgba(64u * 64u * 4u, 128u);
  far_frame_t frame = far_frame_default();
  frame.width = 64u;
  frame.height = 64u;
  frame.stride = 64u * 4u;
  frame.data = rgba.data();
  frame.data_size = rgba.size();

  std::atomic<bool> stop{false};
  std::thread setter([&]() {
    for (int i = 0; i < 1000; ++i) {
      far_beauty_params_t beauty = far_beauty_params_default();
      beauty.skin_smooth = (i % 100) / 100.0f;
      beauty.face_slim = 0.5f;
      far_set_beauty(engine, &beauty);
      far_set_effect_param(engine, effect, "intensity", (i % 10) / 10.0f);
    }
    stop.store(true, std::memory_order_release);
  });

  far_texture_t out_tex = far_texture_default();
  while (!stop.load(std::memory_order_acquire)) {
    FAR_EXPECT_EQ(far_engine_process(engine, &frame, &out_tex), FAR_STATUS_OK);
  }
  setter.join();

  FAR_EXPECT_EQ(far_effect_unload(engine, effect), FAR_STATUS_OK);
  FAR_EXPECT_EQ(far_effect_unload(engine, nullptr), FAR_STATUS_OK);
  far_engine_destroy(engine);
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
      {"FrameProcessAndGpuLifecycle", test_frame_process_and_gpu_lifecycle},
      {"BeautyAndEffectsThreadSafety", test_beauty_and_effects_thread_safety},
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
