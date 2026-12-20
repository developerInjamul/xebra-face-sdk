#include "core/api/far.h"

#include <exception>
#include <new>
#include <string>

struct far_engine {
  far_config_t config{};
  std::string last_error;
  bool initialized = false;
};

namespace {

constexpr const char* kVersionString = "0.1.0";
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

  return true;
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
  return cfg;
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

  try {
    auto* engine = new far_engine();
    engine->config = effective_config;
    engine->initialized = true;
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

const char* far_engine_get_last_error(far_engine_t engine) {
  if (engine == nullptr) {
    return "Engine handle is NULL";
  }
  return engine->last_error.c_str();
}

}  // extern "C"
