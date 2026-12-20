#ifndef FAR_GPU_GPU_DEVICE_H
#define FAR_GPU_GPU_DEVICE_H

#include "core/common/status.h"

#include <cstdint>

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

  /// Returns the elapsed GPU time in nanoseconds for the last completed pass (0 if unavailable).
  virtual uint64_t ReadGpuTimerNs(const char* pass_name) = 0;
};

}  // namespace gpu
}  // namespace far

#endif  // FAR_GPU_GPU_DEVICE_H
