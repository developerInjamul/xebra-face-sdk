#ifndef FAR_CORE_BEAUTY_SKIN_MASK_H
#define FAR_CORE_BEAUTY_SKIN_MASK_H

#include "core/common/math.h"
#include "core/tracking/tracker_types.h"

#include <cstdint>
#include <vector>

namespace far {
namespace beauty {

/// Compact normalized ellipse/ROI representation for GPU skin mask shader
/// (face oval inclusion minus eyes, eyebrows, nostrils, and lips).
struct SkinMaskParams {
  bool valid = false;
  Vec2f face_center{0.5f, 0.5f};
  Vec2f face_radii{0.25f, 0.35f};
  Vec2f left_eye_center{0.4f, 0.42f};
  Vec2f right_eye_center{0.6f, 0.42f};
  float eye_radius = 0.05f;
  Vec2f mouth_center{0.5f, 0.65f};
  Vec2f mouth_radii{0.09f, 0.045f};
  Vec2f forehead_center{0.5f, 0.30f};
  Vec2f nose_bridge{0.5f, 0.48f};
  Vec2f left_cheek{0.35f, 0.54f};
  Vec2f right_cheek{0.65f, 0.54f};
  float mouth_open = 0.0f;
};

/// Generates an R8 CPU skin mask (for testing/fallback) and GPU SkinMaskParams
/// from tracked 468-point face landmarks.
class SkinMaskGenerator {
 public:
  static SkinMaskParams ComputeParams(const tracking::FaceTrackOutput& face);

  /// Rasterizes a soft [0..255] R8 mask at (width x height) for verification or CPU fallback.
  static std::vector<uint8_t> RasterizeR8(const SkinMaskParams& params,
                                          uint32_t width,
                                          uint32_t height);
};

}  // namespace beauty
}  // namespace far

#endif  // FAR_CORE_BEAUTY_SKIN_MASK_H
