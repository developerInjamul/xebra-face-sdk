#ifndef FAR_API_FAR_H
#define FAR_API_FAR_H

#include <stddef.h>
#include <stdint.h>

#if defined(_WIN32) || defined(__CYGWIN__)
  #if defined(FAR_BUILDING_SHARED)
    #define FAR_API __declspec(dllexport)
  #elif defined(FAR_USE_SHARED)
    #define FAR_API __declspec(dllimport)
  #else
    #define FAR_API
  #endif
#else
  #if defined(__GNUC__) || defined(__clang__)
    #define FAR_API __attribute__((visibility("default")))
  #else
    #define FAR_API
  #endif
#endif

#ifdef __cplusplus
extern "C" {
#endif

#define FAR_VERSION_MAJOR 0u
#define FAR_VERSION_MINOR 1u
#define FAR_VERSION_PATCH 0u

/**
 * @brief Opaque handle to a Face AR engine instance.
 */
typedef struct far_engine* far_engine_t;

/**
 * @brief Status codes returned by Face AR SDK C API functions.
 */
typedef enum far_status {
  FAR_STATUS_OK = 0,
  FAR_STATUS_INVALID_ARGUMENT = 1,
  FAR_STATUS_OUT_OF_MEMORY = 2,
  FAR_STATUS_NOT_INITIALIZED = 3,
  FAR_STATUS_UNSUPPORTED = 4,
  FAR_STATUS_INTERNAL_ERROR = 5
} far_status_t;

/**
 * @brief Logging verbosity levels for the Face AR engine.
 */
typedef enum far_log_level {
  FAR_LOG_LEVEL_NONE = 0,
  FAR_LOG_LEVEL_ERROR = 1,
  FAR_LOG_LEVEL_WARN = 2,
  FAR_LOG_LEVEL_INFO = 3,
  FAR_LOG_LEVEL_DEBUG = 4
} far_log_level_t;

/**
 * @brief Semantic version numbers of the Face AR SDK.
 */
typedef struct far_version {
  uint32_t major;
  uint32_t minor;
  uint32_t patch;
} far_version_t;

/**
 * @brief Configuration parameters for creating a Face AR engine instance.
 *
 * Always initialize with far_config_default() before customizing fields so that
 * struct_size and reserved fields remain ABI-compatible across SDK versions.
 */
typedef struct far_config {
  uint32_t struct_size;
  far_log_level_t log_level;
  uint32_t max_faces;
  uint32_t enable_gpu;
} far_config_t;

/**
 * @brief Returns the SDK semantic version numbers.
 *
 * @param out_version Non-null pointer to receive the version struct.
 * @return FAR_STATUS_OK on success, or FAR_STATUS_INVALID_ARGUMENT if out_version is NULL.
 */
FAR_API far_status_t far_get_version(far_version_t* out_version);

/**
 * @brief Returns a null-terminated human-readable SDK version string (e.g. "0.1.0").
 */
FAR_API const char* far_version_string(void);

/**
 * @brief Returns a null-terminated string describing a far_status_t code.
 */
FAR_API const char* far_status_string(far_status_t status);

/**
 * @brief Returns a default-initialized far_config_t with struct_size populated.
 */
FAR_API far_config_t far_config_default(void);

/**
 * @brief Creates and initializes a new Face AR engine instance.
 *
 * @param config Optional configuration pointer. Pass NULL to use default settings.
 * @param out_engine Non-null pointer to receive the created engine handle.
 * @return FAR_STATUS_OK on success, or an error status on failure.
 */
FAR_API far_status_t far_engine_create(const far_config_t* config, far_engine_t* out_engine);

/**
 * @brief Destroys a Face AR engine instance and releases its resources.
 *
 * Safe to call with NULL.
 */
FAR_API void far_engine_destroy(far_engine_t engine);

/**
 * @brief Returns the last error message recorded on the engine instance.
 *
 * Returns an empty string if no error has occurred, or a static fallback
 * message if engine is NULL. The returned pointer remains valid until the
 * next API call on the same engine or far_engine_destroy().
 */
FAR_API const char* far_engine_get_last_error(far_engine_t engine);

#ifdef __cplusplus
}
#endif

#endif  // FAR_API_FAR_H
