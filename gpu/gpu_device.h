#ifndef FAR_GPU_GPU_DEVICE_H
#define FAR_GPU_GPU_DEVICE_H

#include "core/common/status.h"

#include <cstdint>
#include <memory>

namespace far {
namespace gpu {

/// Canonical Coordinate & UV Contract (Locked for GLES 3.0 & Metal parity):
///
/// 1. Normalized Device Coordinates (NDC):
///    - X: [-1.0 (left), +1.0 (right)]
///    - Y: [-1.0 (bottom), +1.0 (top)]
///    - Z: [0.0, 1.0] (depth passes normalize to [0, 1])
/// 2. Texture UV Origin (Passes 2..N):
///    - UV (0.0, 0.0) is bottom-left; UV (1.0, 1.0) is top-right across all
///      internal render targets.
///    - Pass 1 (Ingest) is solely responsible for applying `transform_matrix[16]`,
///      `rotation_degrees`, `is_mirrored`, and platform origin adjustments
///      (Android SurfaceTexture OES vs. iOS CVPixelBuffer top-left origin) so
///      Pass 2+ always sees upright, un-mirrored canonical RGBA textures.
/// 3. External Sampler Isolation:
///    - `samplerExternalOES` is strictly forbidden outside Pass 1 (Ingest).
///      Passes 2..N use standard `sampler2D` only.

enum class TextureFormat {
  RGBA8 = 0,
  R8 = 1,
  Depth16 = 2,
};

enum class TextureUsage : uint32_t {
  Sampled = 1u << 0,
  RenderTarget = 1u << 1,
  ExternalInput = 1u << 2,
};

inline uint32_t operator|(TextureUsage a, TextureUsage b) {
  return static_cast<uint32_t>(a) | static_cast<uint32_t>(b);
}

struct TextureDesc {
  uint32_t width = 0;
  uint32_t height = 0;
  TextureFormat format = TextureFormat::RGBA8;
  uint32_t usage_flags = static_cast<uint32_t>(TextureUsage::Sampled);
};

struct TextureHandle {
  uint64_t id = 0;
  uint32_t width = 0;
  uint32_t height = 0;
  TextureFormat format = TextureFormat::RGBA8;
  void* native_handle = nullptr;

  bool IsValid() const { return id != 0; }
};

struct RenderPassDesc {
  const char* debug_name = "Pass";
  TextureHandle color_target{};
  bool clear_color = false;
  float clear_rgba[4] = {0.0f, 0.0f, 0.0f, 1.0f};
};

struct IngestParams {
  TextureHandle source{};
  TextureHandle target{};
  float transform_matrix[16] = {
      1.0f, 0.0f, 0.0f, 0.0f,
      0.0f, 1.0f, 0.0f, 0.0f,
      0.0f, 0.0f, 1.0f, 0.0f,
      0.0f, 0.0f, 0.0f, 1.0f,
  };
  int32_t rotation_degrees = 0;
  bool is_mirrored = false;
  bool is_external_oes = false;
};

struct BeautySmoothParams {
  TextureHandle source{};
  TextureHandle target{};
  float smooth_strength = 0.0f;
  float whiten_strength = 0.0f;
  float rosy_strength = 0.0f;
  float acne_strength = 0.0f;
  float clarity_strength = 0.0f;
  float sharpen_strength = 0.0f;
  float face_3d_strength = 0.0f;
  float bright_eye_strength = 0.0f;
  float teeth_strength = 0.0f;
  float dark_circle_strength = 0.0f;
  float wrinkles_strength = 0.0f;
  float face_center[2] = {0.5f, 0.5f};
  float face_radii[2] = {0.25f, 0.35f};
  float left_eye[2] = {0.4f, 0.42f};
  float right_eye[2] = {0.6f, 0.42f};
  float eye_radius = 0.05f;
  float mouth_center[2] = {0.5f, 0.65f};
  float mouth_radii[2] = {0.09f, 0.045f};
  float forehead_center[2] = {0.5f, 0.30f};
  float nose_bridge[2] = {0.5f, 0.48f};
  float left_cheek[2] = {0.35f, 0.54f};
  float right_cheek[2] = {0.65f, 0.54f};
  float mouth_open = 0.0f;
};

struct FaceReshapeParams {
  TextureHandle source{};
  TextureHandle target{};
  float face_center[2] = {0.5f, 0.5f};
  float left_eye[2] = {0.4f, 0.42f};
  float right_eye[2] = {0.6f, 0.42f};
  float nose_tip[2] = {0.5f, 0.54f};
  float chin[2] = {0.5f, 0.80f};
  float forehead_pt[2] = {0.5f, 0.22f};
  float mouth_center[2] = {0.5f, 0.65f};
  float mouth_l[2] = {0.42f, 0.65f};
  float mouth_r[2] = {0.58f, 0.65f};
  float face_radius = 0.25f;
  float face_slim = 0.0f;
  float eye_enlarge = 0.0f;
  float nose_slim = 0.0f;
  float chin_length = 0.0f;
  float v_face = 0.0f;
  float cheekbone = 0.0f;
  float forehead = 0.0f;
  float mouth_size = 0.0f;
  float smile = 0.0f;
  // Optional 468-pt landmark-warped grid (stride 4 floats: pos_x, pos_y, u, v).
  const float* mesh_vertices = nullptr;
  uint32_t mesh_vertex_count = 0u;
  const uint16_t* mesh_indices = nullptr;
  uint32_t mesh_index_count = 0u;
};

struct Sprite2DParams {
  TextureHandle source{};
  TextureHandle target{};
  float anchor_uv[2] = {0.5f, 0.5f};
  float size_uv[2] = {0.25f, 0.25f};
  float opacity = 1.0f;
  float roll_rad = 0.0f;
  float tint_rgba[4] = {1.0f, 0.85f, 0.25f, 1.0f};
};

struct MakeupParams {
  TextureHandle source{};
  TextureHandle target{};
  float mouth_center[2] = {0.5f, 0.65f};
  float mouth_radii[2] = {0.09f, 0.045f};
  float left_eye[2] = {0.4f, 0.42f};
  float right_eye[2] = {0.6f, 0.42f};
  float eye_radius = 0.05f;
  float color_rgba[4] = {0.75f, 0.12f, 0.25f, 1.0f};
  float opacity = 0.7f;
  int32_t mode = 0;  // 0 = lipstick, 1 = eyeliner/shadow, 2 = blush
  // Optional 468-pt lip ring mesh (stride 4 floats: pos_x, pos_y, u, v).
  const float* mesh_vertices = nullptr;
  uint32_t mesh_vertex_count = 0u;
  const uint16_t* mesh_indices = nullptr;
  uint32_t mesh_index_count = 0u;
};

struct Accessory3DParams {
  TextureHandle source{};
  TextureHandle target{};
  float anchor_uv[2] = {0.5f, 0.45f};
  float scale = 1.0f;
  float opacity = 1.0f;
  float roll_rad = 0.0f;
  bool depth_occlusion = true;
  float head_pose[16] = {
      1.0f, 0.0f, 0.0f, 0.0f,
      0.0f, 1.0f, 0.0f, 0.0f,
      0.0f, 0.0f, 1.0f, 0.0f,
      0.0f, 0.0f, 0.0f, 1.0f,
  };
};

/// Abstract GPU device interface implemented by `gpu/gles/` (Step 02) and `gpu/metal/` (Step 07).
///
/// Must only be invoked on the host's dedicated GPU context owner thread.
class GpuDevice {
 public:
  virtual ~GpuDevice() = default;

  virtual Status Initialize() = 0;
  virtual void ReleaseGpuResources() = 0;

  virtual Result<TextureHandle> CreateTexture(const TextureDesc& desc) = 0;
  virtual void DestroyTexture(TextureHandle handle) = 0;

  virtual Result<TextureHandle> AcquirePooledTexture(const TextureDesc& desc) = 0;
  virtual void ReleasePooledTexture(TextureHandle handle) = 0;

  virtual Status BeginPass(const RenderPassDesc& desc) = 0;
  virtual Status EndPass() = 0;

  /// Pass 1: Converts external OES / platform camera input into canonical RGBA sampler2D.
  virtual Status DrawIngest(const IngestParams& params) = 0;

  /// Copies `source` (standard sampler2D) to `target` (or FBO 0 if target.id == 0).
  virtual Status DrawPassthrough(TextureHandle source, TextureHandle target) = 0;

  /// Beauty pass: landmark-masked bilateral skin smoothing + tone lift.
  virtual Status DrawBeautySmooth(const BeautySmoothParams& params) = 0;

  /// Beauty pass: landmark-anchored mesh-warp facial reshape.
  virtual Status DrawFaceReshape(const FaceReshapeParams& params) = 0;

  /// Effect pass: 2D face-anchored sprite/sticker overlay.
  virtual Status DrawSprite2D(const Sprite2DParams& params) = 0;

  /// Effect pass: landmark-masked makeup (lipstick, eyeliner, blush).
  virtual Status DrawMakeup(const MakeupParams& params) = 0;

  /// Effect pass: 3D accessory with optional head-mesh depth occlusion.
  virtual Status DrawAccessory3D(const Accessory3DParams& params) = 0;

  /// Returns the elapsed GPU time in nanoseconds for the last completed pass (0 if unavailable).
  virtual uint64_t ReadGpuTimerNs(const char* pass_name) = 0;
};

/// Creates the platform-default GpuDevice (GlesDevice on Android, nullptr on headless host).
std::unique_ptr<GpuDevice> CreateDefaultGpuDevice();

}  // namespace gpu
}  // namespace far

#endif  // FAR_GPU_GPU_DEVICE_H
