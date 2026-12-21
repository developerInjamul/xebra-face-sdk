#ifndef FAR_GPU_GLES_TEXTURE_POOL_H
#define FAR_GPU_GLES_TEXTURE_POOL_H

#include "gpu/gpu_device.h"

#include <cstdint>
#include <vector>

namespace far {
namespace gpu {

/// Reuses intermediate OpenGL ES textures across frames to avoid per-frame
/// glGenTextures / glDeleteTextures allocations.
class GlesTexturePool {
 public:
  GlesTexturePool() = default;
  ~GlesTexturePool();

  GlesTexturePool(const GlesTexturePool&) = delete;
  GlesTexturePool& operator=(const GlesTexturePool&) = delete;

  /// Acquires an unused texture matching `desc` or allocates a new one.
  Result<TextureHandle> Acquire(const TextureDesc& desc);

  /// Returns a texture back to the pool for reuse on subsequent frames.
  void Release(TextureHandle handle);

  /// Deletes all pooled GL textures (must be called on the active GL context thread).
  void Clear();

  size_t TotalCount() const { return entries_.size(); }

 private:
  struct Entry {
    TextureDesc desc{};
    uint32_t gl_id = 0u;
    bool in_use = false;
  };

  std::vector<Entry> entries_;
};

}  // namespace gpu
}  // namespace far

#endif  // FAR_GPU_GLES_TEXTURE_POOL_H
