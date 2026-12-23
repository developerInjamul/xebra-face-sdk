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

#define FAR_VERSION_MAJOR 1u
#define FAR_VERSION_MINOR 0u
#define FAR_VERSION_PATCH 0u

/**
 * @brief Opaque handle to a Face AR engine instance.
 */
typedef struct far_engine* far_engine_t;

/**
 * @brief Opaque handle to a loaded AR effect package.
 */
typedef struct far_effect* far_effect_t;

/**
 * @brief Status codes returned by Face AR SDK C API functions.
 */
typedef enum far_status {
  FAR_STATUS_OK = 0,
  FAR_STATUS_INVALID_ARGUMENT = 1,
  FAR_STATUS_OUT_OF_MEMORY = 2,
  FAR_STATUS_NOT_INITIALIZED = 3,
  FAR_STATUS_UNSUPPORTED = 4,
  FAR_STATUS_INTERNAL_ERROR = 5,
  FAR_STATUS_LICENSE_ERROR = 6,
  FAR_STATUS_GPU_ERROR = 7,
  FAR_STATUS_MODEL_ERROR = 8,
  FAR_STATUS_EFFECT_ERROR = 9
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
 * @brief Performance/quality tier for adaptive scaling.
 */
typedef enum far_quality_tier {
  FAR_QUALITY_TIER_AUTO = 0,
  FAR_QUALITY_TIER_LOW = 1,
  FAR_QUALITY_TIER_MEDIUM = 2,
  FAR_QUALITY_TIER_HIGH = 3
} far_quality_tier_t;

/**
 * @brief Supported input/output pixel and texture formats.
 */
typedef enum far_pixel_format {
  FAR_PIXEL_FORMAT_RGBA8888 = 0,
  FAR_PIXEL_FORMAT_BGRA8888 = 1,
  FAR_PIXEL_FORMAT_NV21 = 2,
  FAR_PIXEL_FORMAT_NV12 = 3,
  FAR_PIXEL_FORMAT_EXTERNAL_OES = 4
} far_pixel_format_t;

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
 * struct_size and defaults remain ABI-compatible across SDK versions.
 *
 * NOTE: far_engine_create() never touches GPU/EGL contexts. GPU resources are
 * initialized lazily on the first far_engine_process() call.
 */
typedef struct far_config {
  uint32_t struct_size;
  far_log_level_t log_level;
  uint32_t max_faces;
  uint32_t enable_gpu;
  const char* model_dir;
  const char* license_token;
  far_quality_tier_t quality_tier;
} far_config_t;

/**
 * @brief Input camera or video frame descriptor (borrowed for duration of process()).
 *
 * Initialize with far_frame_default(). Pointers inside `data` / `native_handle`
 * are only read during far_engine_process().
 */
typedef struct far_frame {
  uint32_t struct_size;
  uint32_t width;
  uint32_t height;
  uint32_t stride;
  far_pixel_format_t format;
  int64_t timestamp_ns;
  int32_t rotation_degrees;
  uint32_t is_mirrored;
  float transform_matrix[16];
  const uint8_t* data;
  size_t data_size;
  uint32_t texture_id;
  void* native_handle;
} far_frame_t;

/**
 * @brief Output processed texture descriptor.
 *
 * Initialize with far_texture_default(). Handles returned by far_engine_process()
 * remain valid until the next far_engine_process() or far_engine_destroy() call.
 */
typedef struct far_texture {
  uint32_t struct_size;
  uint32_t width;
  uint32_t height;
  far_pixel_format_t format;
  uint32_t texture_id;
  void* native_handle;
} far_texture_t;

/**
 * @brief Real-time beauty filter parameters (normalized ranges).
 *
 * Initialize with far_beauty_params_default().
 */
typedef struct far_beauty_params {
  uint32_t struct_size;
  float skin_smooth;  /* [0.0, 1.0] Fine skin smooth */
  float face_slim;    /* [0.0, 1.0] */
  float eye_enlarge;  /* [0.0, 1.0] */
  float nose_slim;    /* [0.0, 1.0] */
  float chin_length;  /* [-1.0, 1.0] */
  float whiten;       /* [0.0, 1.0] */
  float rosy;         /* [0.0, 1.0] */
  float acne;         /* [0.0, 1.0] */
  float clarity;      /* [0.0, 1.0] */
  float sharpen;      /* [0.0, 1.0] */
  float face_3d;      /* [0.0, 1.0] 3D facial lighting & contour */
  float bright_eye;   /* [0.0, 1.0] */
  float teeth_whiten; /* [0.0, 1.0] */
  float dark_circle;  /* [0.0, 1.0] */
  float wrinkles;     /* [0.0, 1.0] */
  float v_face;       /* [0.0, 1.0] */
  float cheekbone;    /* [0.0, 1.0] */
  float forehead;     /* [-1.0, 1.0] */
  float mouth_size;   /* [-1.0, 1.0] */
  float smile;        /* [0.0, 1.0] */
} far_beauty_params_t;

/**
 * @brief Returns the SDK semantic version numbers.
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
 * @brief Returns a default-initialized far_frame_t with struct_size and identity matrix.
 */
FAR_API far_frame_t far_frame_default(void);

/**
 * @brief Returns a default-initialized far_texture_t with struct_size populated.
 */
FAR_API far_texture_t far_texture_default(void);

/**
 * @brief Returns a default-initialized far_beauty_params_t with struct_size populated.
 */
FAR_API far_beauty_params_t far_beauty_params_default(void);

/**
 * @brief Creates and initializes a new Face AR engine instance (CPU-only; no GPU init).
 */
FAR_API far_status_t far_engine_create(const far_config_t* config, far_engine_t* out_engine);

/**
 * @brief Destroys a Face AR engine instance and releases its resources. Safe with NULL.
 */
FAR_API void far_engine_destroy(far_engine_t engine);

/**
 * @brief Processes a single input frame and populates out_texture.
 *
 * Must be called from the single GPU context owner thread when GPU is enabled.
 */
FAR_API far_status_t far_engine_process(far_engine_t engine,
                                        const far_frame_t* in_frame,
                                        far_texture_t* out_texture);

/**
 * @brief Releases GPU resources owned by the engine (e.g., on EGL context loss).
 *
 * Safe to call on NULL or before any GPU resources are initialized.
 */
FAR_API far_status_t far_engine_release_gpu(far_engine_t engine);

/**
 * @brief Updates beauty parameters in a thread-safe manner (takes effect next frame).
 */
FAR_API far_status_t far_set_beauty(far_engine_t engine, const far_beauty_params_t* params);

/**
 * @brief Loads a declarative .far effect package.
 */
FAR_API far_status_t far_effect_load(far_engine_t engine,
                                     const char* path,
                                     far_effect_t* out_effect);

/**
 * @brief Unloads a previously loaded effect handle. Safe with NULL effect.
 */
FAR_API far_status_t far_effect_unload(far_engine_t engine, far_effect_t effect);

/**
 * @brief Sets a runtime float parameter on a loaded effect in a thread-safe manner.
 */
FAR_API far_status_t far_set_effect_param(far_engine_t engine,
                                          far_effect_t effect,
                                          const char* name,
                                          float value);

/**
 * @brief Pushes a raw platform face observation (normalized [0,1] top-left coords)
 *        into the engine's temporal One-Euro tracker.
 */
FAR_API far_status_t far_engine_update_face(far_engine_t engine,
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
                                            float head_roll_deg);

/**
 * @brief Pushes a dense 3D face mesh (up to 468 normalized [0,1] top-left XYZ points)
 *        into the engine's temporal One-Euro tracker.
 */
FAR_API far_status_t far_engine_update_mesh(far_engine_t engine,
                                            int64_t timestamp_ns,
                                            float confidence,
                                            const float* landmarks_xyz,
                                            uint32_t landmark_count,
                                            float head_roll_deg,
                                            float head_yaw_deg);

/**
 * @brief Returns the last error message recorded on the engine instance.
 */
FAR_API const char* far_engine_get_last_error(far_engine_t engine);

#ifdef __cplusplus
}
#endif

#endif  // FAR_API_FAR_H
