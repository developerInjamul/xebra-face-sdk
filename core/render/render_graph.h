#ifndef FAR_CORE_RENDER_RENDER_GRAPH_H
#define FAR_CORE_RENDER_RENDER_GRAPH_H

#include "core/api/far.h"
#include "core/beauty/beauty_processor.h"
#include "core/common/status.h"
#include "core/effects/effect_runtime.h"
#include "core/tracking/tracker_types.h"
#include "gpu/gpu_device.h"

#include <vector>

namespace far {
namespace render {

/// Minimal Step 02 render graph executing Pass 1 (Ingest) and Passthrough.
///
/// Holds the current output pooled texture so it remains valid until the next
/// Execute() or ReleaseGpu() call.
class RenderGraph {
 public:
  RenderGraph() = default;
  ~RenderGraph() = default;

  RenderGraph(const RenderGraph&) = delete;
  RenderGraph& operator=(const RenderGraph&) = delete;

  /// Executes Ingest + optional Beauty (Smooth, Reshape) + Effects + Passthrough on `device`.
  Result<gpu::TextureHandle> Execute(
      gpu::GpuDevice& device,
      const far_frame_t& in_frame,
      const beauty::BeautyFramePlan* beauty_plan = nullptr,
      const std::vector<effects::EffectRenderPlan>* effect_plans = nullptr,
      const tracking::TrackingResult* tracking = nullptr);

  /// Releases any pooled textures held by the graph and tears down `device` GPU resources.
  void ReleaseGpu(gpu::GpuDevice& device);

 private:
  gpu::TextureHandle last_output_{};
};

}  // namespace render
}  // namespace far

#endif  // FAR_CORE_RENDER_RENDER_GRAPH_H
