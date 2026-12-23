#ifndef FAR_CORE_EFFECTS_EFFECT_PACKAGE_H
#define FAR_CORE_EFFECTS_EFFECT_PACKAGE_H

#include "core/common/status.h"

#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace far {
namespace effects {

constexpr uint32_t kFarEffectFormatVersion = 1u;
constexpr size_t kMaxEffectFileBytes = 4u * 1024u * 1024u;  // 4 MB manifest cap (fuzz-safe)
constexpr size_t kMaxEffectNodes = 64u;
constexpr size_t kMaxEffectTriggers = 32u;

enum class EffectNodeType {
  Sprite2D = 0,
  Accessory3D = 1,
  Makeup = 2,
  Beauty = 3,
};

enum class TriggerCondition {
  Always = 0,
  MouthOpen = 1,
  Blink = 2,
  HeadTurnLeft = 3,
  HeadTurnRight = 4,
  Tap = 5,
  Timer = 6,
};

struct EffectNode {
  std::string id;
  EffectNodeType type = EffectNodeType::Sprite2D;
  std::string asset_path;
  std::string anchor = "face_center";
  float opacity = 1.0f;
  float scale = 1.0f;
  float color_rgba[4] = {0.78f, 0.14f, 0.26f, 1.0f};
  bool depth_occlusion = false;
  bool initially_enabled = true;
};

struct EffectTrigger {
  std::string id;
  TriggerCondition condition = TriggerCondition::Always;
  float threshold = 0.5f;
  std::string target_node_id;
  bool enable_on_trigger = true;
};

struct EffectPackage {
  uint32_t version = kFarEffectFormatVersion;
  std::string name;
  std::string signature;
  std::vector<EffectNode> nodes;
  std::vector<EffectTrigger> triggers;
  std::unordered_map<std::string, float> default_params;

  /// Parses and validates a declarative .far v1 JSON manifest safely (fuzz-hardened).
  static Result<EffectPackage> ParseFromString(const std::string& json_text);

  /// Loads and validates a .far v1 manifest from disk.
  static Result<EffectPackage> LoadFromFile(const std::string& path);
};

}  // namespace effects
}  // namespace far

#endif  // FAR_CORE_EFFECTS_EFFECT_PACKAGE_H
