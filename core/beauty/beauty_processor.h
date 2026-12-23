#ifndef FAR_CORE_BEAUTY_BEAUTY_PROCESSOR_H
#define FAR_CORE_BEAUTY_BEAUTY_PROCESSOR_H

#include "core/api/far.h"
#include "core/beauty/skin_mask.h"
#include "core/tracking/tracker_types.h"

namespace far {
namespace beauty {

struct ReshapeUniforms {
  bool enabled = false;
  Vec2f face_center{0.5f, 0.5f};
  Vec2f left_eye{0.4f, 0.42f};
  Vec2f right_eye{0.6f, 0.42f};
  Vec2f nose_tip{0.5f, 0.54f};
  Vec2f chin{0.5f, 0.80f};
  Vec2f forehead_pt{0.5f, 0.22f};
  Vec2f mouth_center{0.5f, 0.65f};
  Vec2f mouth_l{0.42f, 0.65f};
  Vec2f mouth_r{0.58f, 0.65f};
  float face_radius = 0.25f;
  float face_slim = 0.0f;
  float eye_enlarge = 0.0f;
  float nose_slim = 0.0f;
  float chin_length = 0.0f;
  float v_face = 0.0f;
  float cheekbone = 0.0f;
  float forehead = 0.0f;
  float mouth_size = 0.0f;
  float smile = 0.0f;
};

struct BeautyFramePlan {
  bool run_smoothing = false;
  bool run_reshape = false;
  float skin_smooth = 0.0f;
  float whiten = 0.0f;
  float rosy = 0.0f;
  float acne = 0.0f;
  float clarity = 0.0f;
  float sharpen = 0.0f;
  float face_3d = 0.0f;
  float bright_eye = 0.0f;
  float teeth_whiten = 0.0f;
  float dark_circle = 0.0f;
  float wrinkles = 0.0f;
  SkinMaskParams mask{};
  ReshapeUniforms reshape{};
};

/// Translates `far_beauty_params_t` + `TrackingResult` into GPU pass parameters.
class BeautyProcessor {
 public:
  static BeautyFramePlan BuildPlan(const far_beauty_params_t& params,
                                   const tracking::TrackingResult* tracking);
};

}  // namespace beauty
}  // namespace far

#endif  // FAR_CORE_BEAUTY_BEAUTY_PROCESSOR_H
