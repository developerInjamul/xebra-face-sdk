#include "core/beauty/skin_mask.h"

#include <algorithm>
#include <cmath>

namespace far {
namespace beauty {

namespace {

float SmoothStep(float edge0, float edge1, float x) {
  const float t = Clamp((x - edge0) / (edge1 - edge0), 0.0f, 1.0f);
  return t * t * (3.0f - 2.0f * t);
}

float EllipseDist(Vec2f p, Vec2f center, Vec2f radii) {
  const float rx = std::fmax(radii.x, 1e-4f);
  const float ry = std::fmax(radii.y, 1e-4f);
  const float dx = (p.x - center.x) / rx;
  const float dy = (p.y - center.y) / ry;
  return std::sqrt(dx * dx + dy * dy);
}

}  // namespace

SkinMaskParams SkinMaskGenerator::ComputeParams(const tracking::FaceTrackOutput& face) {
  SkinMaskParams out;
  if (!face.is_tracked || !face.bbox.IsValid()) {
    return out;
  }

  out.valid = true;
  out.face_center = {face.bbox.x + face.bbox.width * 0.5f,
                     face.bbox.y + face.bbox.height * 0.5f};
  out.face_radii = {face.bbox.width * 0.45f, face.bbox.height * 0.48f};

  // Use canonical 468-point MediaPipe landmark indices when full mesh is present.
  if (face.landmarks.size() >= 468u) {
    // True iris/pupil centers = midpoint of outer & inner eye corners
    out.left_eye_center = {(face.landmarks[33].x + face.landmarks[133].x) * 0.5f,
                           (face.landmarks[33].y + face.landmarks[133].y) * 0.5f};
    out.right_eye_center = {(face.landmarks[362].x + face.landmarks[263].x) * 0.5f,
                            (face.landmarks[362].y + face.landmarks[263].y) * 0.5f};
    const float iod = (out.right_eye_center - out.left_eye_center).Length();
    out.eye_radius = std::fmax(iod * 0.22f, 0.02f);

    out.mouth_center = {(face.landmarks[13].x + face.landmarks[14].x) * 0.5f,
                        (face.landmarks[13].y + face.landmarks[14].y) * 0.5f};
    const float mouth_w = std::fabs(face.landmarks[291].x - face.landmarks[61].x);
    const float mouth_h = std::fabs(face.landmarks[17].y - face.landmarks[0].y);
    out.mouth_radii = {std::fmax(mouth_w * 0.52f, iod * 0.30f),
                       std::fmax(mouth_h * 0.55f, iod * 0.13f)};
    const float inner_open = std::fabs(face.landmarks[14].y - face.landmarks[13].y);
    out.mouth_open = Clamp((inner_open / std::fmax(mouth_w, 1e-4f)) * 4.5f, 0.0f, 1.0f);

    out.forehead_center = {face.landmarks[151].x, face.landmarks[151].y};
    out.nose_bridge = {(face.landmarks[6].x + face.landmarks[1].x) * 0.5f,
                       (face.landmarks[6].y + face.landmarks[1].y) * 0.5f};
    out.left_cheek = {face.landmarks[116].x, face.landmarks[116].y};
    out.right_cheek = {face.landmarks[345].x, face.landmarks[345].y};
  } else {
    out.left_eye_center = {face.bbox.x + face.bbox.width * 0.35f,
                           face.bbox.y + face.bbox.height * 0.38f};
    out.right_eye_center = {face.bbox.x + face.bbox.width * 0.65f,
                            face.bbox.y + face.bbox.height * 0.38f};
    out.eye_radius = face.bbox.width * 0.11f;
    out.mouth_center = {out.face_center.x, face.bbox.y + face.bbox.height * 0.72f};
    out.mouth_radii = {face.bbox.width * 0.20f, face.bbox.height * 0.08f};
    out.forehead_center = {out.face_center.x, face.bbox.y + face.bbox.height * 0.22f};
    out.nose_bridge = {out.face_center.x, face.bbox.y + face.bbox.height * 0.48f};
    out.left_cheek = {face.bbox.x + face.bbox.width * 0.32f, face.bbox.y + face.bbox.height * 0.55f};
    out.right_cheek = {face.bbox.x + face.bbox.width * 0.68f, face.bbox.y + face.bbox.height * 0.55f};
    out.mouth_open = 0.0f;
  }

  return out;
}

std::vector<uint8_t> SkinMaskGenerator::RasterizeR8(const SkinMaskParams& params,
                                                    uint32_t width,
                                                    uint32_t height) {
  std::vector<uint8_t> mask(static_cast<size_t>(width) * height, 0u);
  if (!params.valid || width == 0u || height == 0u) {
    return mask;
  }

  for (uint32_t y = 0u; y < height; ++y) {
    const float v = (static_cast<float>(y) + 0.5f) / static_cast<float>(height);
    for (uint32_t x = 0u; x < width; ++x) {
      const float u = (static_cast<float>(x) + 0.5f) / static_cast<float>(width);
      const Vec2f p{u, v};

      const float face_d = EllipseDist(p, params.face_center, params.face_radii);
      float w = 1.0f - SmoothStep(0.80f, 1.0f, face_d);

      const float le_d = EllipseDist(p, params.left_eye_center,
                                     {params.eye_radius, params.eye_radius * 0.75f});
      const float re_d = EllipseDist(p, params.right_eye_center,
                                     {params.eye_radius, params.eye_radius * 0.75f});
      const float m_d = EllipseDist(p, params.mouth_center, params.mouth_radii);

      w *= SmoothStep(0.75f, 1.15f, le_d);
      w *= SmoothStep(0.75f, 1.15f, re_d);
      w *= SmoothStep(0.75f, 1.15f, m_d);

      mask[static_cast<size_t>(y) * width + x] =
          static_cast<uint8_t>(Clamp(w * 255.0f, 0.0f, 255.0f));
    }
  }
  return mask;
}

}  // namespace beauty
}  // namespace far
