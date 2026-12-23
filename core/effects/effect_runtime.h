#ifndef FAR_CORE_EFFECTS_EFFECT_RUNTIME_H
#define FAR_CORE_EFFECTS_EFFECT_RUNTIME_H

#include "core/common/math.h"
#include "core/effects/effect_package.h"
#include "core/tracking/tracker_types.h"

#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace far {
namespace effects {

struct ActiveEffectNode {
  std::string id;
  EffectNodeType type = EffectNodeType::Sprite2D;
  std::string asset_path;
  Vec2f anchor_uv{0.5f, 0.5f};
  float scale = 1.0f;
  float opacity = 1.0f;
  float roll_rad = 0.0f;
  float color_rgba[4] = {0.78f, 0.14f, 0.26f, 1.0f};
  bool depth_occlusion = false;
};

struct EffectRenderPlan {
  std::vector<ActiveEffectNode> active_nodes;
};

/// Evaluates declarative triggers and runtime parameters for a loaded EffectPackage.
class EffectRuntime {
 public:
  explicit EffectRuntime(EffectPackage package);

  void SetParam(const std::string& name, float value);
  float GetParam(const std::string& name, float fallback = 0.0f) const;

  void NotifyTap();

  EffectRenderPlan Evaluate(const tracking::TrackingResult* tracking,
                            int64_t timestamp_ns);

  const EffectPackage& Package() const { return package_; }

 private:
  bool CheckCondition(const EffectTrigger& trig,
                      const tracking::FaceTrackOutput* face,
                      double elapsed_sec) const;

  EffectPackage package_;
  std::unordered_map<std::string, float> params_;
  std::unordered_map<std::string, bool> node_enabled_;
  bool tap_pending_ = false;
  int64_t start_timestamp_ns_ = 0;
};

}  // namespace effects
}  // namespace far

#endif  // FAR_CORE_EFFECTS_EFFECT_RUNTIME_H
