#include "core/beauty/beauty_processor.h"
#include "core/beauty/skin_mask.h"
#include "core/render/render_graph.h"

#include <cstdio>
#include <cstdlib>

#define FAR_CHECK(cond)                                                          \
  do {                                                                           \
    if (!(cond)) {                                                               \
      std::fprintf(stderr, "Check failed at %s:%d: %s\n", __FILE__, __LINE__,    \
                   #cond);                                                       \
      std::abort();                                                              \
    }                                                                            \
  } while (false)

namespace {

void test_skin_mask_excludes_eyes_and_mouth() {
  far::tracking::FaceTrackOutput face;
  face.is_tracked = true;
  face.confidence = 0.95f;
  face.bbox = {0.25f, 0.20f, 0.50f, 0.60f};

  const far::beauty::SkinMaskParams params = far::beauty::SkinMaskGenerator::ComputeParams(face);
  FAR_CHECK(params.valid);

  const uint32_t w = 64u;
  const uint32_t h = 64u;
  const auto mask = far::beauty::SkinMaskGenerator::RasterizeR8(params, w, h);
  FAR_CHECK(mask.size() == static_cast<size_t>(w) * h);

  // Cheek/forehead center (inside face oval, away from eyes/mouth) should be > 0
  const uint32_t fx = static_cast<uint32_t>(params.face_center.x * w);
  const uint32_t fy = static_cast<uint32_t>(params.face_center.y * h);
  FAR_CHECK(mask[fy * w + fx] > 180u);

  // Eye center should be strongly masked out (near 0)
  const uint32_t lex = static_cast<uint32_t>(params.left_eye_center.x * w);
  const uint32_t ley = static_cast<uint32_t>(params.left_eye_center.y * h);
  FAR_CHECK(mask[ley * w + lex] < 20u);

  // Background corner should be 0
  FAR_CHECK(mask[0] == 0u);
}

void test_beauty_processor_plan() {
  far_beauty_params_t params = far_beauty_params_default();
  params.skin_smooth = 0.6f;
  params.face_slim = 0.4f;
  params.eye_enlarge = 0.3f;

  // Without tracking: smoothing fallback runs, landmark-anchored reshape is skipped
  const auto plan_no_face = far::beauty::BeautyProcessor::BuildPlan(params, nullptr);
  FAR_CHECK(plan_no_face.run_smoothing);
  FAR_CHECK(!plan_no_face.run_reshape);

  // With tracked face: both smoothing and reshape run
  far::tracking::TrackingResult tr;
  far::tracking::FaceTrackOutput face;
  face.is_tracked = true;
  face.confidence = 0.9f;
  face.bbox = {0.25f, 0.25f, 0.50f, 0.50f};
  tr.faces.push_back(face);

  const auto plan_with_face = far::beauty::BeautyProcessor::BuildPlan(params, &tr);
  FAR_CHECK(plan_with_face.run_smoothing);
  FAR_CHECK(plan_with_face.run_reshape);
  FAR_CHECK(plan_with_face.reshape.face_slim > 0.39f);
  FAR_CHECK(plan_with_face.reshape.eye_enlarge > 0.29f);
}

}  // namespace

int main() {
  test_skin_mask_excludes_eyes_and_mouth();
  test_beauty_processor_plan();
  return 0;
}
