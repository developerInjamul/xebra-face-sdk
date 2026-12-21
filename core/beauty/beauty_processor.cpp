#include "core/beauty/beauty_processor.h"

#include <cmath>

namespace far {
namespace beauty {

BeautyFramePlan BeautyProcessor::BuildPlan(const far_beauty_params_t& params,
                                           const tracking::TrackingResult* tracking) {
  BeautyFramePlan plan;
  plan.skin_smooth = Clamp(params.skin_smooth, 0.0f, 1.0f);
  plan.whiten = Clamp(params.whiten, 0.0f, 1.0f);

  const float face_slim = Clamp(params.face_slim, 0.0f, 1.0f);
  const float eye_enlarge = Clamp(params.eye_enlarge, 0.0f, 1.0f);
  const float nose_slim = Clamp(params.nose_slim, 0.0f, 1.0f);
  const float chin_length = Clamp(params.chin_length, -1.0f, 1.0f);

  const bool wants_smooth = (plan.skin_smooth > 0.001f || plan.whiten > 0.001f);
  const bool wants_reshape = (face_slim > 0.001f || eye_enlarge > 0.001f ||
                              nose_slim > 0.001f || std::fabs(chin_length) > 0.001f);

  if (!wants_smooth && !wants_reshape) {
    return plan;
  }

  // If no face is tracked yet, apply uniform smoothing fallback without
  // hardcoded static eye/mouth holes (which would leave dark spots on the face).
  if (tracking == nullptr || tracking->faces.empty() || !tracking->faces[0].is_tracked) {
    plan.run_smoothing = wants_smooth;
    plan.mask.valid = wants_smooth;
    plan.mask.eye_radius = 0.0f;
    return plan;
  }

  const tracking::FaceTrackOutput& face = tracking->faces[0];
  plan.mask = SkinMaskGenerator::ComputeParams(face);
  plan.run_smoothing = wants_smooth && plan.mask.valid;

  if (wants_reshape && face.bbox.IsValid()) {
    plan.run_reshape = true;
    plan.reshape.enabled = true;
    plan.reshape.face_center = plan.mask.face_center;
    plan.reshape.left_eye = plan.mask.left_eye_center;
    plan.reshape.right_eye = plan.mask.right_eye_center;
    plan.reshape.face_radius = std::fmax(face.bbox.width, face.bbox.height) * 0.5f;
    plan.reshape.nose_tip = (face.landmarks.size() >= 468u)
                                ? Vec2f{face.landmarks[1].x, face.landmarks[1].y}
                                : Vec2f{plan.mask.face_center.x,
                                        face.bbox.y + face.bbox.height * 0.55f};
    plan.reshape.chin = (face.landmarks.size() >= 468u)
                            ? Vec2f{face.landmarks[152].x, face.landmarks[152].y}
                            : Vec2f{plan.mask.face_center.x,
                                    face.bbox.y + face.bbox.height * 0.92f};
    plan.reshape.face_slim = face_slim;
    plan.reshape.eye_enlarge = eye_enlarge;
    plan.reshape.nose_slim = nose_slim;
    plan.reshape.chin_length = chin_length;
  }

  return plan;
}

}  // namespace beauty
}  // namespace far
