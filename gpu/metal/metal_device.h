#ifndef FAR_GPU_METAL_METAL_DEVICE_H
#define FAR_GPU_METAL_METAL_DEVICE_H

#include "gpu/gpu_device.h"

#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace far {
namespace gpu {

/// Metal implementation of `GpuDevice` for iOS and macOS.
///
/// Uses `CVMetalTextureCache` for zero-copy `CVPixelBuffer` ingest and
/// pooled `MTLTexture` intermediate targets.
class MetalDevice final : public GpuDevice {
 public:
  MetalDevice() = default;
  ~MetalDevice() override;

  MetalDevice(const MetalDevice&) = delete;
  MetalDevice& operator=(const MetalDevice&) = delete;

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
  struct Impl;
  Impl* impl_ = nullptr;
  bool initialized_ = false;
  std::unordered_map<std::string, uint64_t> pass_timers_ns_;
};

}  // namespace gpu
}  // namespace far

#endif  // FAR_GPU_METAL_METAL_DEVICE_H
