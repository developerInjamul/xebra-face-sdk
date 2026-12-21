#include "core/render/render_graph.h"

#include <cstdio>
#include <cstdlib>
#include <vector>

#define FAR_CHECK(cond)                                                          \
  do {                                                                           \
    if (!(cond)) {                                                               \
      std::fprintf(stderr, "Check failed at %s:%d: %s\n", __FILE__, __LINE__,    \
                   #cond);                                                       \
      std::abort();                                                              \
    }                                                                            \
  } while (false)

namespace {

class MockGpuDevice final : public far::gpu::GpuDevice {
 public:
  far::Status Initialize() override {
    ++init_calls;
    initialized = true;
    return far::Status::Ok();
  }

  void ReleaseGpuResources() override {
    ++release_gpu_calls;
    initialized = false;
    active_textures = 0;
  }

  far::Result<far::gpu::TextureHandle> CreateTexture(const far::gpu::TextureDesc& desc) override {
    return AcquirePooledTexture(desc);
  }

  void DestroyTexture(far::gpu::TextureHandle handle) override {
    ReleasePooledTexture(handle);
  }

  far::Result<far::gpu::TextureHandle> AcquirePooledTexture(
      const far::gpu::TextureDesc& desc) override {
    ++active_textures;
    far::gpu::TextureHandle h;
    h.id = next_id++;
    h.width = desc.width;
    h.height = desc.height;
    h.format = desc.format;
    return h;
  }

  void ReleasePooledTexture(far::gpu::TextureHandle handle) override {
    if (handle.IsValid() && active_textures > 0) {
      --active_textures;
    }
  }

  far::Status BeginPass(const far::gpu::RenderPassDesc&) override { return far::Status::Ok(); }
  far::Status EndPass() override { return far::Status::Ok(); }

  far::Status DrawIngest(const far::gpu::IngestParams& params) override {
    last_ingest = params;
    ++ingest_calls;
    return far::Status::Ok();
  }

  far::Status DrawPassthrough(far::gpu::TextureHandle source,
                              far::gpu::TextureHandle target) override {
    last_passthrough_src = source;
    last_passthrough_dst = target;
    ++passthrough_calls;
    return far::Status::Ok();
  }

  far::Status DrawBeautySmooth(const far::gpu::BeautySmoothParams&) override {
    ++beauty_smooth_calls;
    return far::Status::Ok();
  }

  far::Status DrawFaceReshape(const far::gpu::FaceReshapeParams&) override {
    ++face_reshape_calls;
    return far::Status::Ok();
  }

  far::Status DrawSprite2D(const far::gpu::Sprite2DParams&) override {
    ++sprite2d_calls;
    return far::Status::Ok();
  }

  far::Status DrawMakeup(const far::gpu::MakeupParams&) override {
    ++makeup_calls;
    return far::Status::Ok();
  }

  far::Status DrawAccessory3D(const far::gpu::Accessory3DParams&) override {
    ++accessory3d_calls;
    return far::Status::Ok();
  }

  uint64_t ReadGpuTimerNs(const char*) override { return 1200000u; }

  bool initialized = false;
  int init_calls = 0;
  int release_gpu_calls = 0;
  int ingest_calls = 0;
  int passthrough_calls = 0;
  int beauty_smooth_calls = 0;
  int face_reshape_calls = 0;
  int sprite2d_calls = 0;
  int makeup_calls = 0;
  int accessory3d_calls = 0;
  int active_textures = 0;
  uint64_t next_id = 100u;
  far::gpu::IngestParams last_ingest{};
  far::gpu::TextureHandle last_passthrough_src{};
  far::gpu::TextureHandle last_passthrough_dst{};
};

void test_render_graph_rotation_and_pooling() {
  MockGpuDevice mock;
  far::render::RenderGraph graph;

  far_frame_t frame = far_frame_default();
  frame.width = 1280u;
  frame.height = 720u;
  frame.format = FAR_PIXEL_FORMAT_EXTERNAL_OES;
  frame.texture_id = 42u;
  frame.rotation_degrees = 90;
  frame.is_mirrored = 1u;

  auto res1 = graph.Execute(mock, frame);
  FAR_CHECK(res1.ok());
  FAR_CHECK(mock.init_calls == 1);
  FAR_CHECK(mock.ingest_calls == 1);
  FAR_CHECK(mock.passthrough_calls == 1);
  FAR_CHECK(mock.last_ingest.is_external_oes);
  FAR_CHECK(mock.last_ingest.is_mirrored);
  FAR_CHECK(mock.last_ingest.rotation_degrees == 90);
  // 90-degree rotation swaps 1280x720 -> 720x1280
  FAR_CHECK(res1.value().width == 720u);
  FAR_CHECK(res1.value().height == 1280u);
  // Only the returned output texture remains held between frames
  FAR_CHECK(mock.active_textures == 1);

  // Second frame releases previous output texture and holds only the new one
  auto res2 = graph.Execute(mock, frame);
  FAR_CHECK(res2.ok());
  FAR_CHECK(mock.active_textures == 1);
  FAR_CHECK(res2.value().id != res1.value().id);

  graph.ReleaseGpu(mock);
  FAR_CHECK(mock.release_gpu_calls == 1);
  FAR_CHECK(mock.active_textures == 0);
}

void test_render_graph_with_beauty_and_effects() {
  MockGpuDevice mock;
  far::render::RenderGraph graph;

  far_frame_t frame = far_frame_default();
  frame.width = 720u;
  frame.height = 1280u;
  frame.format = FAR_PIXEL_FORMAT_EXTERNAL_OES;
  frame.texture_id = 7u;

  far::beauty::BeautyFramePlan beauty;
  beauty.run_smoothing = true;
  beauty.skin_smooth = 0.5f;

  far::effects::EffectRenderPlan eff;
  far::effects::ActiveEffectNode n1;
  n1.id = "s1";
  n1.type = far::effects::EffectNodeType::Sprite2D;
  far::effects::ActiveEffectNode n2;
  n2.id = "m1";
  n2.type = far::effects::EffectNodeType::Makeup;
  far::effects::ActiveEffectNode n3;
  n3.id = "a1";
  n3.type = far::effects::EffectNodeType::Accessory3D;
  eff.active_nodes = {n1, n2, n3};

  std::vector<far::effects::EffectRenderPlan> plans = {eff};
  auto res = graph.Execute(mock, frame, &beauty, &plans);
  FAR_CHECK(res.ok());
  FAR_CHECK(mock.beauty_smooth_calls == 1);
  FAR_CHECK(mock.sprite2d_calls == 1);
  FAR_CHECK(mock.makeup_calls == 1);
  FAR_CHECK(mock.accessory3d_calls == 1);
  FAR_CHECK(mock.active_textures == 1);

  graph.ReleaseGpu(mock);
  FAR_CHECK(mock.active_textures == 0);
}

}  // namespace

int main() {
  test_render_graph_rotation_and_pooling();
  test_render_graph_with_beauty_and_effects();
  return 0;
}
