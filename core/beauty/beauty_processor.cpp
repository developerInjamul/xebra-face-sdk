#include "core/beauty/beauty_processor.h"

#include <cmath>

namespace far {
namespace beauty {

BeautyFramePlan BeautyProcessor::BuildPlan(const far_beauty_params_t& params,
                                           const tracking::TrackingResult* tracking) {
  BeautyFramePlan plan;
  plan.skin_smooth = Clamp(params.skin_smooth, 0.0f, 1.0f);
  plan.whiten = Clamp(params.whiten, 0.0f, 1.0f);
  plan.rosy = Clamp(params.rosy, 0.0f, 1.0f);
  plan.acne = Clamp(params.acne, 0.0f, 1.0f);
  plan.clarity = Clamp(params.clarity, 0.0f, 1.0f);
  plan.sharpen = Clamp(params.sharpen, 0.0f, 1.0f);
  plan.face_3d = Clamp(params.face_3d, 0.0f, 1.0f);
  plan.bright_eye = Clamp(params.bright_eye, 0.0f, 1.0f);
  plan.teeth_whiten = Clamp(params.teeth_whiten, 0.0f, 1.0f);
  plan.dark_circle = Clamp(params.dark_circle, 0.0f, 1.0f);
  plan.wrinkles = Clamp(params.wrinkles, 0.0f, 1.0f);

  const float face_slim = Clamp(params.face_slim, 0.0f, 1.0f);
  const float eye_enlarge = Clamp(params.eye_enlarge, 0.0f, 1.0f);
  const float nose_slim = Clamp(params.nose_slim, 0.0f, 1.0f);
  const float chin_length = Clamp(params.chin_length, -1.0f, 1.0f);
  const float v_face = Clamp(params.v_face, 0.0f, 1.0f);
  const float cheekbone = Clamp(params.cheekbone, 0.0f, 1.0f);
  const float forehead_adj = Clamp(params.forehead, -1.0f, 1.0f);
  const float mouth_size = Clamp(params.mouth_size, -1.0f, 1.0f);
  const float smile = Clamp(params.smile, 0.0f, 1.0f);

  const bool wants_smooth =
      (plan.skin_smooth > 0.001f || plan.whiten > 0.001f || plan.rosy > 0.001f ||
       plan.acne > 0.001f || plan.clarity > 0.001f || plan.sharpen > 0.001f ||
       plan.face_3d > 0.001f || plan.bright_eye > 0.001f || plan.teeth_whiten > 0.001f ||
       plan.dark_circle > 0.001f || plan.wrinkles > 0.001f);
  const bool wants_reshape =
      (face_slim > 0.001f || eye_enlarge > 0.001f || nose_slim > 0.001f ||
       std::fabs(chin_length) > 0.001f || v_face > 0.001f || cheekbone > 0.001f ||
       std::fabs(forehead_adj) > 0.001f || std::fabs(mouth_size) > 0.001f || smile > 0.001f);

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
    plan.reshape.left_eye = plan.mask.left_eye_center;
    plan.reshape.right_eye = plan.mask.right_eye_center;

    if (face.landmarks.size() >= 468u) {
      // Derive center & radius from OneEuro-filtered landmarks so raw bbox jitter cannot cause blink/shake.
      const Vec2f forehead{face.landmarks[10].x, face.landmarks[10].y};
      const Vec2f chin{face.landmarks[152].x, face.landmarks[152].y};
      plan.reshape.face_center = {(forehead.x + chin.x) * 0.5f,
                                  (forehead.y + chin.y) * 0.5f};
      const float face_h = (chin - forehead).Length();
      plan.reshape.face_radius = std::fmax(face_h * 0.52f, 0.05f);
      plan.reshape.nose_tip = {face.landmarks[1].x, face.landmarks[1].y};
      plan.reshape.chin = chin;
      plan.reshape.forehead_pt = forehead;
      plan.reshape.mouth_center = plan.mask.mouth_center;
      plan.reshape.mouth_l = {face.landmarks[61].x, face.landmarks[61].y};
      plan.reshape.mouth_r = {face.landmarks[291].x, face.landmarks[291].y};
    } else {
      plan.reshape.face_center = plan.mask.face_center;
      plan.reshape.face_radius = std::fmax(face.bbox.width, face.bbox.height) * 0.5f;
      plan.reshape.nose_tip = {plan.mask.face_center.x,
                               face.bbox.y + face.bbox.height * 0.55f};
      plan.reshape.chin = {plan.mask.face_center.x,
                           face.bbox.y + face.bbox.height * 0.92f};
      plan.reshape.forehead_pt = {plan.mask.face_center.x,
                                  face.bbox.y + face.bbox.height * 0.15f};
      plan.reshape.mouth_center = plan.mask.mouth_center;
      plan.reshape.mouth_l = {plan.mask.mouth_center.x - face.bbox.width * 0.16f,
                              plan.mask.mouth_center.y};
      plan.reshape.mouth_r = {plan.mask.mouth_center.x + face.bbox.width * 0.16f,
                              plan.mask.mouth_center.y};
    }

    const float hold_fade = Clamp(face.confidence / 0.5f, 0.0f, 1.0f);
    plan.reshape.face_slim = face_slim * hold_fade;
    plan.reshape.eye_enlarge = eye_enlarge * hold_fade;
    plan.reshape.nose_slim = nose_slim * hold_fade;
    plan.reshape.chin_length = chin_length * hold_fade;
    plan.reshape.v_face = v_face * hold_fade;
    plan.reshape.cheekbone = cheekbone * hold_fade;
    plan.reshape.forehead = forehead_adj * hold_fade;
    plan.reshape.mouth_size = mouth_size * hold_fade;
    plan.reshape.smile = smile * hold_fade;
  }

  return plan;
}

}  // namespace beauty
}  // namespace far
