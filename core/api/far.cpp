#include "core/api/far.h"

#include "core/beauty/beauty_processor.h"
#include "core/common/license_verifier.h"
#include "core/common/log.h"
#include "core/common/math.h"
#include "core/effects/effect_package.h"
#include "core/effects/effect_runtime.h"
#include "core/render/render_graph.h"
#include "core/tracking/face_tracker.h"
#include "gpu/gpu_device.h"

#include <algorithm>
#include <cmath>
#include <ctime>
#include <exception>
#include <memory>
#include <mutex>
#include <new>
#include <string>
#include <unordered_map>
#include <vector>

struct far_effect {
  std::unique_ptr<far::effects::EffectRuntime> runtime;
};

struct far_engine {
  far_config_t config{};
  std::string model_dir;
  std::string license_token;
  std::string last_error;
  bool initialized = false;
  bool gpu_initialized = false;

  std::mutex state_mutex;
  far_beauty_params_t beauty_params{};
  std::vector<std::unique_ptr<far_effect>> effects;
  far::tracking::FaceTracker face_tracker;
  far::tracking::TrackingResult latest_tracking;
  bool has_tracking = false;

  std::unique_ptr<far::gpu::GpuDevice> gpu_device;
  far::render::RenderGraph render_graph;
};

namespace {

constexpr const char* kVersionString = "1.0.0";
constexpr uint32_t kMaxSupportedFaces = 16u;

bool validate_config(const far_config_t& cfg, std::string& out_error) {
  if (cfg.struct_size != sizeof(far_config_t)) {
    out_error = "Invalid far_config_t::struct_size";
    return false;
  }

  if (cfg.log_level < FAR_LOG_LEVEL_NONE || cfg.log_level > FAR_LOG_LEVEL_DEBUG) {
    out_error = "Invalid far_config_t::log_level";
    return false;
  }

  if (cfg.max_faces == 0u || cfg.max_faces > kMaxSupportedFaces) {
    out_error = "far_config_t::max_faces must be between 1 and 16";
    return false;
  }

  if (cfg.enable_gpu > 1u) {
    out_error = "far_config_t::enable_gpu must be 0 or 1";
    return false;
  }

  if (cfg.quality_tier < FAR_QUALITY_TIER_AUTO || cfg.quality_tier > FAR_QUALITY_TIER_HIGH) {
    out_error = "Invalid far_config_t::quality_tier";
    return false;
  }

  return true;
}

bool validate_frame(const far_frame_t& frame, std::string& out_error) {
  if (frame.struct_size != sizeof(far_frame_t)) {
    out_error = "Invalid far_frame_t::struct_size";
    return false;
  }
  if (frame.width == 0u || frame.height == 0u) {
    out_error = "far_frame_t width and height must be non-zero";
    return false;
  }
  if (frame.format < FAR_PIXEL_FORMAT_RGBA8888 ||
      frame.format > FAR_PIXEL_FORMAT_EXTERNAL_OES) {
    out_error = "Invalid far_frame_t::format";
    return false;
  }
  if (frame.rotation_degrees != 0 && frame.rotation_degrees != 90 &&
      frame.rotation_degrees != 180 && frame.rotation_degrees != 270) {
    out_error = "far_frame_t::rotation_degrees must be 0, 90, 180, or 270";
    return false;
  }
  if (frame.is_mirrored > 1u) {
    out_error = "far_frame_t::is_mirrored must be 0 or 1";
    return false;
  }
  if (frame.data == nullptr && frame.texture_id == 0u && frame.native_handle == nullptr) {
    out_error = "far_frame_t must provide data, texture_id, or native_handle";
    return false;
  }
  return true;
}

bool validate_beauty_params(const far_beauty_params_t& params, std::string& out_error) {
  if (params.struct_size != sizeof(far_beauty_params_t)) {
    out_error = "Invalid far_beauty_params_t::struct_size";
    return false;
  }
  return true;
}

far::LogLevel to_internal_log_level(far_log_level_t level) {
  switch (level) {
    case FAR_LOG_LEVEL_NONE:
      return far::LogLevel::None;
    case FAR_LOG_LEVEL_ERROR:
      return far::LogLevel::Error;
    case FAR_LOG_LEVEL_WARN:
      return far::LogLevel::Warn;
    case FAR_LOG_LEVEL_INFO:
      return far::LogLevel::Info;
    case FAR_LOG_LEVEL_DEBUG:
      return far::LogLevel::Debug;
    default:
      return far::LogLevel::Warn;
  }
}

void set_error(far_engine_t engine, const std::string& msg) {
  if (engine != nullptr) {
    engine->last_error = msg;
  }
}

}  // namespace

extern "C" {

far_status_t far_get_version(far_version_t* out_version) {
  if (out_version == nullptr) {
    return FAR_STATUS_INVALID_ARGUMENT;
  }

  out_version->major = FAR_VERSION_MAJOR;
  out_version->minor = FAR_VERSION_MINOR;
  out_version->patch = FAR_VERSION_PATCH;
  return FAR_STATUS_OK;
}

const char* far_version_string(void) {
  return kVersionString;
}

const char* far_status_string(far_status_t status) {
  switch (status) {
    case FAR_STATUS_OK:
      return "OK";
    case FAR_STATUS_INVALID_ARGUMENT:
      return "Invalid argument";
    case FAR_STATUS_OUT_OF_MEMORY:
      return "Out of memory";
    case FAR_STATUS_NOT_INITIALIZED:
      return "Not initialized";
    case FAR_STATUS_UNSUPPORTED:
      return "Unsupported";
    case FAR_STATUS_INTERNAL_ERROR:
      return "Internal error";
    case FAR_STATUS_LICENSE_ERROR:
      return "License error";
    case FAR_STATUS_GPU_ERROR:
      return "GPU error";
    case FAR_STATUS_MODEL_ERROR:
      return "Model error";
    case FAR_STATUS_EFFECT_ERROR:
      return "Effect error";
    default:
      return "Unknown status";
  }
}

far_config_t far_config_default(void) {
  far_config_t cfg{};
  cfg.struct_size = static_cast<uint32_t>(sizeof(far_config_t));
  cfg.log_level = FAR_LOG_LEVEL_WARN;
  cfg.max_faces = 1u;
  cfg.enable_gpu = 1u;
  cfg.model_dir = nullptr;
  cfg.license_token = nullptr;
  cfg.quality_tier = FAR_QUALITY_TIER_AUTO;
  return cfg;
}

far_frame_t far_frame_default(void) {
  far_frame_t frame{};
  frame.struct_size = static_cast<uint32_t>(sizeof(far_frame_t));
  frame.format = FAR_PIXEL_FORMAT_RGBA8888;
  frame.transform_matrix[0] = 1.0f;
  frame.transform_matrix[5] = 1.0f;
  frame.transform_matrix[10] = 1.0f;
  frame.transform_matrix[15] = 1.0f;
  return frame;
}

far_texture_t far_texture_default(void) {
  far_texture_t tex{};
  tex.struct_size = static_cast<uint32_t>(sizeof(far_texture_t));
  tex.format = FAR_PIXEL_FORMAT_RGBA8888;
  return tex;
}

far_beauty_params_t far_beauty_params_default(void) {
  far_beauty_params_t params{};
  params.struct_size = static_cast<uint32_t>(sizeof(far_beauty_params_t));
  return params;
}

far_status_t far_engine_create(const far_config_t* config, far_engine_t* out_engine) {
  if (out_engine == nullptr) {
    return FAR_STATUS_INVALID_ARGUMENT;
  }

  *out_engine = nullptr;

  const far_config_t effective_config = (config != nullptr) ? *config : far_config_default();

  std::string validation_error;
  if (!validate_config(effective_config, validation_error)) {
    return FAR_STATUS_INVALID_ARGUMENT;
  }

  if (effective_config.license_token != nullptr && effective_config.license_token[0] != '\0') {
    const int64_t now_sec = static_cast<int64_t>(std::time(nullptr));
    const far::Result<far::licensing::LicenseClaims> lic_res =
        far::licensing::LicenseVerifier::VerifyToken(
            effective_config.license_token, now_sec, "xebra-license-v1-secret", true);
    if (!lic_res.ok()) {
      return FAR_STATUS_LICENSE_ERROR;
    }
  }

  try {
    auto* engine = new far_engine();
    engine->config = effective_config;
    if (effective_config.model_dir != nullptr) {
      engine->model_dir = effective_config.model_dir;
      engine->config.model_dir = engine->model_dir.c_str();
    }
    if (effective_config.license_token != nullptr) {
      engine->license_token = effective_config.license_token;
      engine->config.license_token = engine->license_token.c_str();
    }
    engine->beauty_params = far_beauty_params_default();
    engine->initialized = true;
    far::SetLogLevel(to_internal_log_level(effective_config.log_level));
    *out_engine = engine;
    return FAR_STATUS_OK;
  } catch (const std::bad_alloc&) {
    return FAR_STATUS_OUT_OF_MEMORY;
  } catch (const std::exception&) {
    return FAR_STATUS_INTERNAL_ERROR;
  } catch (...) {
    return FAR_STATUS_INTERNAL_ERROR;
  }
}

void far_engine_destroy(far_engine_t engine) {
  delete engine;
}

far_status_t far_engine_process(far_engine_t engine,
                                const far_frame_t* in_frame,
                                far_texture_t* out_texture) {
  if (engine == nullptr || !engine->initialized) {
    return FAR_STATUS_NOT_INITIALIZED;
  }
  if (in_frame == nullptr || out_texture == nullptr) {
    set_error(engine, "in_frame and out_texture must be non-null");
    return FAR_STATUS_INVALID_ARGUMENT;
  }
  if (out_texture->struct_size != sizeof(far_texture_t)) {
    set_error(engine, "Invalid far_texture_t::struct_size");
    return FAR_STATUS_INVALID_ARGUMENT;
  }

  try {
    std::string err;
    if (!validate_frame(*in_frame, err)) {
      set_error(engine, err);
      return FAR_STATUS_INVALID_ARGUMENT;
    }

    // Snapshot thread-safe beauty, tracking & effect state for this frame.
    far_beauty_params_t active_beauty{};
    far::tracking::TrackingResult tracking_snapshot{};
    bool use_tracking = false;
    std::vector<far::effects::EffectRenderPlan> effect_plans;
    {
      std::lock_guard<std::mutex> lock(engine->state_mutex);
      active_beauty = engine->beauty_params;
      if (engine->has_tracking) {
        tracking_snapshot = engine->latest_tracking;
        use_tracking = true;
      }
      const far::tracking::TrackingResult* tr_ptr = use_tracking ? &tracking_snapshot : nullptr;
      effect_plans.reserve(engine->effects.size());
      for (auto& eff : engine->effects) {
        if (eff && eff->runtime) {
          effect_plans.push_back(eff->runtime->Evaluate(tr_ptr, in_frame->timestamp_ns));
        }
      }
    }
    const far::tracking::TrackingResult* tr_ptr = use_tracking ? &tracking_snapshot : nullptr;
    const far::beauty::BeautyFramePlan beauty_plan =
        far::beauty::BeautyProcessor::BuildPlan(active_beauty, tr_ptr);

    if (engine->config.enable_gpu != 0u && in_frame->texture_id != 0u) {
      if (!engine->gpu_device) {
        engine->gpu_device = far::gpu::CreateDefaultGpuDevice();
      }
      if (engine->gpu_device) {
        engine->gpu_initialized = true;
        far::Result<far::gpu::TextureHandle> render_res =
            engine->render_graph.Execute(*engine->gpu_device, *in_frame, &beauty_plan,
                                         &effect_plans,
                                         engine->has_tracking ? &engine->latest_tracking : nullptr);
        if (!render_res.ok()) {
          set_error(engine, render_res.status().message());
          return render_res.status().ToCStatus();
        }
        const far::gpu::TextureHandle& tex = render_res.value();
        out_texture->width = tex.width;
        out_texture->height = tex.height;
        out_texture->format = FAR_PIXEL_FORMAT_RGBA8888;
        out_texture->texture_id = static_cast<uint32_t>(tex.id);
        out_texture->native_handle = tex.native_handle;
        engine->last_error.clear();
        return FAR_STATUS_OK;
      }
    }

    if (engine->config.enable_gpu != 0u && !engine->gpu_initialized) {
      engine->gpu_initialized = true;
    }

    // Step 01 passthrough stub: propagate frame geometry and texture handles.
    out_texture->width = in_frame->width;
    out_texture->height = in_frame->height;
    out_texture->format = FAR_PIXEL_FORMAT_RGBA8888;
    out_texture->texture_id = in_frame->texture_id;
    out_texture->native_handle = in_frame->native_handle;
    engine->last_error.clear();
    return FAR_STATUS_OK;
  } catch (const std::bad_alloc&) {
    set_error(engine, "Out of memory during frame processing");
    return FAR_STATUS_OUT_OF_MEMORY;
  } catch (const std::exception& ex) {
    set_error(engine, ex.what());
    return FAR_STATUS_INTERNAL_ERROR;
  } catch (...) {
    set_error(engine, "Unknown internal error during frame processing");
    return FAR_STATUS_INTERNAL_ERROR;
  }
}

far_status_t far_engine_release_gpu(far_engine_t engine) {
  if (engine == nullptr) {
    return FAR_STATUS_OK;
  }
  if (!engine->initialized) {
    return FAR_STATUS_NOT_INITIALIZED;
  }
  if (engine->gpu_device) {
    engine->render_graph.ReleaseGpu(*engine->gpu_device);
  }
  engine->gpu_initialized = false;
  engine->last_error.clear();
  return FAR_STATUS_OK;
}

far_status_t far_set_beauty(far_engine_t engine, const far_beauty_params_t* params) {
  if (engine == nullptr || !engine->initialized) {
    return FAR_STATUS_NOT_INITIALIZED;
  }
  if (params == nullptr) {
    set_error(engine, "far_beauty_params_t pointer is NULL");
    return FAR_STATUS_INVALID_ARGUMENT;
  }

  try {
    std::string err;
    if (!validate_beauty_params(*params, err)) {
      set_error(engine, err);
      return FAR_STATUS_INVALID_ARGUMENT;
    }

    far_beauty_params_t clamped = *params;
    clamped.skin_smooth = far::Clamp(clamped.skin_smooth, 0.0f, 1.0f);
    clamped.face_slim = far::Clamp(clamped.face_slim, 0.0f, 1.0f);
    clamped.eye_enlarge = far::Clamp(clamped.eye_enlarge, 0.0f, 1.0f);
    clamped.nose_slim = far::Clamp(clamped.nose_slim, 0.0f, 1.0f);
    clamped.chin_length = far::Clamp(clamped.chin_length, -1.0f, 1.0f);
    clamped.whiten = far::Clamp(clamped.whiten, 0.0f, 1.0f);
    clamped.rosy = far::Clamp(clamped.rosy, 0.0f, 1.0f);
    clamped.acne = far::Clamp(clamped.acne, 0.0f, 1.0f);
    clamped.clarity = far::Clamp(clamped.clarity, 0.0f, 1.0f);
    clamped.sharpen = far::Clamp(clamped.sharpen, 0.0f, 1.0f);
    clamped.face_3d = far::Clamp(clamped.face_3d, 0.0f, 1.0f);
    clamped.bright_eye = far::Clamp(clamped.bright_eye, 0.0f, 1.0f);
    clamped.teeth_whiten = far::Clamp(clamped.teeth_whiten, 0.0f, 1.0f);
    clamped.dark_circle = far::Clamp(clamped.dark_circle, 0.0f, 1.0f);
    clamped.wrinkles = far::Clamp(clamped.wrinkles, 0.0f, 1.0f);
    clamped.v_face = far::Clamp(clamped.v_face, 0.0f, 1.0f);
    clamped.cheekbone = far::Clamp(clamped.cheekbone, 0.0f, 1.0f);
    clamped.forehead = far::Clamp(clamped.forehead, -1.0f, 1.0f);
    clamped.mouth_size = far::Clamp(clamped.mouth_size, -1.0f, 1.0f);
    clamped.smile = far::Clamp(clamped.smile, 0.0f, 1.0f);

    std::lock_guard<std::mutex> lock(engine->state_mutex);
    engine->beauty_params = clamped;
    return FAR_STATUS_OK;
  } catch (const std::exception& ex) {
    set_error(engine, ex.what());
    return FAR_STATUS_INTERNAL_ERROR;
  } catch (...) {
    set_error(engine, "Unknown internal error in far_set_beauty");
    return FAR_STATUS_INTERNAL_ERROR;
  }
}

far_status_t far_effect_load(far_engine_t engine,
                             const char* path,
                             far_effect_t* out_effect) {
  if (engine == nullptr || !engine->initialized) {
    return FAR_STATUS_NOT_INITIALIZED;
  }
  if (path == nullptr || path[0] == '\0' || out_effect == nullptr) {
    set_error(engine, "Invalid effect path or out_effect pointer");
    return FAR_STATUS_INVALID_ARGUMENT;
  }

  *out_effect = nullptr;

  try {
    far::Result<far::effects::EffectPackage> pkg_res =
        far::effects::EffectPackage::LoadFromFile(path);
    if (!pkg_res.ok()) {
      set_error(engine, pkg_res.status().message());
      return pkg_res.status().ToCStatus();
    }

    auto effect = std::make_unique<far_effect>();
    effect->runtime = std::make_unique<far::effects::EffectRuntime>(std::move(pkg_res.value()));
    far_effect_t raw = effect.get();

    std::lock_guard<std::mutex> lock(engine->state_mutex);
    engine->effects.push_back(std::move(effect));
    *out_effect = raw;
    return FAR_STATUS_OK;
  } catch (const std::bad_alloc&) {
    set_error(engine, "Out of memory loading effect");
    return FAR_STATUS_OUT_OF_MEMORY;
  } catch (const std::exception& ex) {
    set_error(engine, ex.what());
    return FAR_STATUS_EFFECT_ERROR;
  } catch (...) {
    set_error(engine, "Unknown error loading effect");
    return FAR_STATUS_EFFECT_ERROR;
  }
}

far_status_t far_effect_unload(far_engine_t engine, far_effect_t effect) {
  if (engine == nullptr || !engine->initialized) {
    return FAR_STATUS_NOT_INITIALIZED;
  }
  if (effect == nullptr) {
    return FAR_STATUS_OK;
  }

  try {
    std::lock_guard<std::mutex> lock(engine->state_mutex);
    auto it = std::find_if(engine->effects.begin(), engine->effects.end(),
                           [effect](const std::unique_ptr<far_effect>& item) {
                             return item.get() == effect;
                           });
    if (it == engine->effects.end()) {
      set_error(engine, "Effect handle does not belong to this engine");
      return FAR_STATUS_INVALID_ARGUMENT;
    }
    engine->effects.erase(it);
    return FAR_STATUS_OK;
  } catch (...) {
    set_error(engine, "Unknown error unloading effect");
    return FAR_STATUS_INTERNAL_ERROR;
  }
}

far_status_t far_set_effect_param(far_engine_t engine,
                                  far_effect_t effect,
                                  const char* name,
                                  float value) {
  if (engine == nullptr || !engine->initialized) {
    return FAR_STATUS_NOT_INITIALIZED;
  }
  if (effect == nullptr || name == nullptr || name[0] == '\0') {
    set_error(engine, "Invalid effect handle or parameter name");
    return FAR_STATUS_INVALID_ARGUMENT;
  }

  try {
    std::lock_guard<std::mutex> lock(engine->state_mutex);
    auto it = std::find_if(engine->effects.begin(), engine->effects.end(),
                           [effect](const std::unique_ptr<far_effect>& item) {
                             return item.get() == effect;
                           });
    if (it == engine->effects.end()) {
      set_error(engine, "Effect handle does not belong to this engine");
      return FAR_STATUS_INVALID_ARGUMENT;
    }
    if ((*it)->runtime) {
      (*it)->runtime->SetParam(name, value);
    }
    return FAR_STATUS_OK;
  } catch (const std::bad_alloc&) {
    return FAR_STATUS_OUT_OF_MEMORY;
  } catch (...) {
    return FAR_STATUS_INTERNAL_ERROR;
  }
}

far_status_t far_engine_update_face(far_engine_t engine,
                                    int64_t timestamp_ns,
                                    float confidence,
                                    float bbox_x,
                                    float bbox_y,
                                    float bbox_w,
                                    float bbox_h,
                                    float left_eye_x,
                                    float left_eye_y,
                                    float right_eye_x,
                                    float right_eye_y,
                                    float nose_x,
                                    float nose_y,
                                    float mouth_x,
                                    float mouth_y,
                                    float chin_x,
                                    float chin_y,
                                    float head_roll_deg) {
  if (engine == nullptr || !engine->initialized) {
    return FAR_STATUS_NOT_INITIALIZED;
  }

  try {
    far::tracking::FaceTrackOutput obs;
    if (confidence > 0.0f && bbox_w > 0.0f && bbox_h > 0.0f) {
      obs.is_tracked = true;
      obs.confidence = confidence;
      obs.bbox = {bbox_x, bbox_y, bbox_w, bbox_h};
      const float rad = head_roll_deg * (3.14159265358979323846f / 180.0f);
      const float c = std::cos(rad);
      const float s = std::sin(rad);
      obs.head_pose = far::Mat4f::Identity();
      obs.head_pose.m[0] = c;
      obs.head_pose.m[1] = s;
      obs.head_pose.m[4] = -s;
      obs.head_pose.m[5] = c;
      obs.landmarks.resize(far::tracking::kCanonicalLandmarkCount,
                           {bbox_x + bbox_w * 0.5f, bbox_y + bbox_h * 0.5f, 0.0f});
      // Populate canonical MediaPipe landmark slots used by Beauty & Effects
      obs.landmarks[1] = {nose_x, nose_y, 0.0f};
      obs.landmarks[10] = {bbox_x + bbox_w * 0.5f, bbox_y + bbox_h * 0.08f, 0.0f};
      obs.landmarks[13] = {mouth_x, mouth_y, 0.0f};
      obs.landmarks[14] = {mouth_x, mouth_y, 0.0f};
      obs.landmarks[33] = {left_eye_x, left_eye_y, 0.0f};
      obs.landmarks[152] = {chin_x, chin_y, 0.0f};
      obs.landmarks[263] = {right_eye_x, right_eye_y, 0.0f};
    }

    std::lock_guard<std::mutex> lock(engine->state_mutex);
    engine->latest_tracking =
        engine->face_tracker.UpdateWithObservation(obs.is_tracked ? &obs : nullptr, timestamp_ns);
    engine->has_tracking = !engine->latest_tracking.faces.empty();
    return FAR_STATUS_OK;
  } catch (...) {
    return FAR_STATUS_INTERNAL_ERROR;
  }
}

far_status_t far_engine_update_mesh(far_engine_t engine,
                                    int64_t timestamp_ns,
                                    float confidence,
                                    const float* landmarks_xyz,
                                    uint32_t landmark_count,
                                    float head_roll_deg,
                                    float head_yaw_deg) {
  if (engine == nullptr || !engine->initialized) {
    return FAR_STATUS_NOT_INITIALIZED;
  }

  try {
    far::tracking::FaceTrackOutput obs;
    if (confidence > 0.0f && landmarks_xyz != nullptr && landmark_count >= 468u) {
      obs.is_tracked = true;
      obs.confidence = confidence;
      obs.landmarks.resize(landmark_count);
      float min_x = 1.0f, min_y = 1.0f, max_x = 0.0f, max_y = 0.0f;
      for (uint32_t i = 0u; i < landmark_count; ++i) {
        const float x = landmarks_xyz[i * 3u + 0u];
        const float y = landmarks_xyz[i * 3u + 1u];
        const float z = landmarks_xyz[i * 3u + 2u];
        obs.landmarks[i] = {x, y, z};
        min_x = std::min(min_x, x);
        min_y = std::min(min_y, y);
        max_x = std::max(max_x, x);
        max_y = std::max(max_y, y);
      }
      obs.bbox = {min_x, min_y, std::max(max_x - min_x, 0.01f), std::max(max_y - min_y, 0.01f)};

      const float r = head_roll_deg * (3.14159265358979323846f / 180.0f);
      const float y_ang = head_yaw_deg * (3.14159265358979323846f / 180.0f);
      obs.head_pose = far::Mat4f::Identity();
      obs.head_pose.m[0] = std::cos(r);
      obs.head_pose.m[1] = std::sin(r);
      obs.head_pose.m[4] = -std::sin(r);
      obs.head_pose.m[5] = std::cos(r);
      obs.head_pose.m[8] = std::sin(y_ang);  // Yaw stored in m[8] per EffectRuntime contract
    }

    std::lock_guard<std::mutex> lock(engine->state_mutex);
    engine->latest_tracking =
        engine->face_tracker.UpdateWithObservation(obs.is_tracked ? &obs : nullptr, timestamp_ns);
    engine->has_tracking = !engine->latest_tracking.faces.empty();
    return FAR_STATUS_OK;
  } catch (...) {
    return FAR_STATUS_INTERNAL_ERROR;
  }
}

const char* far_engine_get_last_error(far_engine_t engine) {
  if (engine == nullptr) {
    return "Engine handle is NULL";
  }
  return engine->last_error.c_str();
}

}  // extern "C"
