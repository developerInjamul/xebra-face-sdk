#include "core/effects/effect_runtime.h"

#include <algorithm>
#include <cmath>

namespace far {
namespace effects {

namespace {

// Standard ARKit-compatible blendshape indices
constexpr size_t kBlendEyeBlinkLeft = 9u;
constexpr size_t kBlendEyeBlinkRight = 10u;
constexpr size_t kBlendJawOpen = 25u;

Vec2f ResolveAnchorUv(const std::string& anchor, const tracking::FaceTrackOutput* face) {
  if (face == nullptr || !face->is_tracked) {
    return {0.5f, 0.5f};
  }
  if (anchor == "forehead" && face->landmarks.size() >= 468u) {
    return {face->landmarks[10].x, face->landmarks[10].y};
  }
  if (anchor == "eye_bridge" && face->landmarks.size() >= 468u) {
    const float lx = (face->landmarks[33].x + face->landmarks[133].x) * 0.5f;
    const float ly = (face->landmarks[33].y + face->landmarks[133].y) * 0.5f;
    const float rx = (face->landmarks[362].x + face->landmarks[263].x) * 0.5f;
    const float ry = (face->landmarks[362].y + face->landmarks[263].y) * 0.5f;
    return {(lx + rx) * 0.5f, (ly + ry) * 0.5f};
  }
  if (anchor == "nose_tip" && face->landmarks.size() >= 468u) {
    return {face->landmarks[1].x, face->landmarks[1].y};
  }
  if (anchor == "mouth" && face->landmarks.size() >= 468u) {
    return {(face->landmarks[13].x + face->landmarks[14].x) * 0.5f,
            (face->landmarks[13].y + face->landmarks[14].y) * 0.5f};
  }
  if (face->bbox.IsValid()) {
    return {face->bbox.x + face->bbox.width * 0.5f,
            face->bbox.y + face->bbox.height * 0.5f};
  }
  return {0.5f, 0.5f};
}

}  // namespace

EffectRuntime::EffectRuntime(EffectPackage package)
    : package_(std::move(package)), params_(package_.default_params) {
  for (const auto& node : package_.nodes) {
    node_enabled_[node.id] = node.initially_enabled;
  }
}

void EffectRuntime::SetParam(const std::string& name, float value) {
  params_[name] = value;
}

float EffectRuntime::GetParam(const std::string& name, float fallback) const {
  auto it = params_.find(name);
  return (it != params_.end()) ? it->second : fallback;
}

void EffectRuntime::NotifyTap() {
  tap_pending_ = true;
}

bool EffectRuntime::CheckCondition(const EffectTrigger& trig,
                                   const tracking::FaceTrackOutput* face,
                                   double elapsed_sec) const {
  switch (trig.condition) {
    case TriggerCondition::Always:
      return true;
    case TriggerCondition::Tap:
      return tap_pending_;
    case TriggerCondition::Timer:
      return elapsed_sec >= static_cast<double>(trig.threshold);
    case TriggerCondition::MouthOpen:
      return face != nullptr && face->blendshapes[kBlendJawOpen] >= trig.threshold;
    case TriggerCondition::Blink:
      return face != nullptr &&
             (face->blendshapes[kBlendEyeBlinkLeft] >= trig.threshold ||
              face->blendshapes[kBlendEyeBlinkRight] >= trig.threshold);
    case TriggerCondition::HeadTurnLeft:
      return face != nullptr && face->head_pose.m[8] <= -trig.threshold;
    case TriggerCondition::HeadTurnRight:
      return face != nullptr && face->head_pose.m[8] >= trig.threshold;
    default:
      return false;
  }
}

EffectRenderPlan EffectRuntime::Evaluate(const tracking::TrackingResult* tracking,
                                         int64_t timestamp_ns) {
  if (start_timestamp_ns_ == 0 && timestamp_ns > 0) {
    start_timestamp_ns_ = timestamp_ns;
  }
  const double elapsed_sec =
      (timestamp_ns > start_timestamp_ns_)
          ? static_cast<double>(timestamp_ns - start_timestamp_ns_) * 1e-9
          : 0.0;

  const tracking::FaceTrackOutput* face =
      (tracking != nullptr && !tracking->faces.empty() && tracking->faces[0].is_tracked)
          ? &tracking->faces[0]
          : nullptr;

  for (const auto& trig : package_.triggers) {
    if (CheckCondition(trig, face, elapsed_sec)) {
      if (!trig.target_node_id.empty()) {
        node_enabled_[trig.target_node_id] = trig.enable_on_trigger;
      }
    }
  }
  tap_pending_ = false;

  const float global_intensity = Clamp(GetParam("intensity", 1.0f), 0.0f, 1.0f);
  float roll_rad = 0.0f;
  if (face != nullptr) {
    roll_rad = std::atan2(face->head_pose.m[1], face->head_pose.m[0]);
  }

  EffectRenderPlan plan;
  for (const auto& node : package_.nodes) {
    auto en_it = node_enabled_.find(node.id);
    if (en_it == node_enabled_.end() || !en_it->second) {
      continue;
    }
    ActiveEffectNode active;
    active.id = node.id;
    active.type = node.type;
    active.asset_path = node.asset_path;
    active.anchor_uv = ResolveAnchorUv(node.anchor, face);
    active.scale = node.scale;
    active.opacity = Clamp(node.opacity * global_intensity, 0.0f, 1.0f);
    active.roll_rad = roll_rad;
    for (int c = 0; c < 4; ++c) {
      active.color_rgba[c] = node.color_rgba[c];
    }
    active.depth_occlusion = node.depth_occlusion;
    plan.active_nodes.push_back(std::move(active));
  }
  return plan;
}

}  // namespace effects
}  // namespace far
