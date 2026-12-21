#ifndef FAR_CORE_TRACKING_TRACKER_TYPES_H
#define FAR_CORE_TRACKING_TRACKER_TYPES_H

#include "core/common/math.h"

#include <array>
#include <cstdint>
#include <vector>

namespace far {
namespace tracking {

constexpr size_t kNumBlendshapes = 52u;
constexpr size_t kCanonicalLandmarkCount = 468u;

/// Locked per-face tracker output contract (Decision 05).
struct FaceTrackOutput {
  uint32_t face_id = 0u;
  bool is_tracked = false;
  float confidence = 0.0f;
  Rectf bbox{};
  std::vector<Vec3f> landmarks;
  Mat4f head_pose = Mat4f::Identity();
  std::array<float, kNumBlendshapes> blendshapes{};
  int64_t timestamp_ns = 0;
};

struct TrackingResult {
  int64_t timestamp_ns = 0;
  std::vector<FaceTrackOutput> faces;
  double inference_ms = 0.0;
};

/// CPU-accessible input frame handed from Render -> Inference (never an OES texture).
struct InferenceInputFrame {
  uint32_t width = 0u;
  uint32_t height = 0u;
  int64_t timestamp_ns = 0;
  std::vector<uint8_t> luma_or_rgba;
};

}  // namespace tracking
}  // namespace far

#endif  // FAR_CORE_TRACKING_TRACKER_TYPES_H
