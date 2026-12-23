#ifndef FAR_GPU_GLES_GLES_DEVICE_H
#define FAR_GPU_GLES_GLES_DEVICE_H

#include "gpu/gles/texture_pool.h"
#include "gpu/gpu_device.h"

#include <cstdint>
#include <string>
#include <unordered_map>

namespace far {
namespace gpu {

/// OpenGL ES 3.0 implementation of `GpuDevice` for Android.
///
/// Must be used strictly on the single EGL context owner thread.
class GlesDevice final : public GpuDevice {
 public:
  GlesDevice() = default;
  ~GlesDevice() override;

  GlesDevice(const GlesDevice&) = delete;
  GlesDevice& operator=(const GlesDevice&) = delete;

  Status Initialize() override;
  void ReleaseGpuResources() override;

  Result<TextureHandle> CreateTexture(const TextureDesc& desc) override;
  void DestroyTexture(TextureHandle handle) override;

  Result<TextureHandle> AcquirePooledTexture(const TextureDesc& desc) override;
  void ReleasePooledTexture(TextureHandle handle) override;

  Status BeginPass(const RenderPassDesc& desc) override;
  Status EndPass() override;

  Status DrawIngest(const IngestParams& params) override;
  Status DrawPassthrough(TextureHandle source, TextureHandle target) override;
  Status DrawBeautySmooth(const BeautySmoothParams& params) override;
  Status DrawFaceReshape(const FaceReshapeParams& params) override;
  Status DrawSprite2D(const Sprite2DParams& params) override;
  Status DrawMakeup(const MakeupParams& params) override;
  Status DrawAccessory3D(const Accessory3DParams& params) override;

  uint64_t ReadGpuTimerNs(const char* pass_name) override;

  bool IsInitialized() const { return initialized_; }

 private:
  struct TimerState {
    uint32_t query_ids[2] = {0u, 0u};
    int write_index = 0;
    bool active = false;
    uint64_t last_ns = 0u;
  };

  void BeginTimer(const char* pass_name);
  void EndTimer(const char* pass_name);

  bool initialized_ = false;
  bool timer_query_supported_ = false;
  GlesTexturePool pool_;

  uint32_t fbo_ = 0u;
  uint32_t quad_vao_ = 0u;
  uint32_t quad_vbo_ = 0u;
  uint32_t mesh_vao_ = 0u;
  uint32_t mesh_vbo_ = 0u;
  uint32_t mesh_ibo_ = 0u;

  uint32_t ingest_oes_program_ = 0u;
  uint32_t ingest_2d_program_ = 0u;
  uint32_t passthrough_program_ = 0u;
  uint32_t beauty_blur_h_program_ = 0u;
  uint32_t beauty_smooth_program_ = 0u;
  uint32_t face_reshape_program_ = 0u;
  uint32_t sprite2d_program_ = 0u;
  uint32_t makeup_program_ = 0u;
  uint32_t lip_mesh_program_ = 0u;
  uint32_t accessory3d_program_ = 0u;

  std::string active_pass_name_;
  std::unordered_map<std::string, TimerState> timers_;
};

}  // namespace gpu
}  // namespace far

#endif  // FAR_GPU_GLES_GLES_DEVICE_H
