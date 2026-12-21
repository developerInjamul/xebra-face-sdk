#include "core/effects/effect_package.h"
#include "core/effects/effect_runtime.h"

#include <cstdio>
#include <cstdlib>
#include <string>

#define FAR_CHECK(cond)                                                          \
  do {                                                                           \
    if (!(cond)) {                                                               \
      std::fprintf(stderr, "Check failed at %s:%d: %s\n", __FILE__, __LINE__,    \
                   #cond);                                                       \
      std::abort();                                                              \
    }                                                                            \
  } while (false)

namespace {

void test_parse_valid_and_triggers() {
  const std::string json = R"({
    "version": 1,
    "name": "Mouth Fire",
    "signature": "sig-abc",
    "params": { "intensity": 0.8 },
    "nodes": [
      { "id": "fire", "type": "sprite_2d", "asset": "fire.png", "anchor": "mouth", "enabled": false }
    ],
    "triggers": [
      { "id": "t1", "condition": "mouth_open", "threshold": 0.5, "target_node": "fire", "enable": true }
    ]
  })";

  auto res = far::effects::EffectPackage::ParseFromString(json);
  FAR_CHECK(res.ok());
  FAR_CHECK(res.value().name == "Mouth Fire");
  FAR_CHECK(res.value().nodes.size() == 1u);
  FAR_CHECK(res.value().triggers.size() == 1u);

  far::effects::EffectRuntime runtime(res.value());

  // Closed mouth -> fire node stays disabled
  far::tracking::TrackingResult tr;
  far::tracking::FaceTrackOutput face;
  face.is_tracked = true;
  face.bbox = {0.2f, 0.2f, 0.6f, 0.6f};
  face.blendshapes[25] = 0.1f;
  tr.faces.push_back(face);

  auto plan1 = runtime.Evaluate(&tr, 100000000LL);
  FAR_CHECK(plan1.active_nodes.empty());

  // Open mouth -> trigger activates fire node with intensity scaling
  tr.faces[0].blendshapes[25] = 0.75f;
  runtime.SetParam("intensity", 0.5f);
  auto plan2 = runtime.Evaluate(&tr, 133333333LL);
  FAR_CHECK(plan2.active_nodes.size() == 1u);
  FAR_CHECK(plan2.active_nodes[0].id == "fire");
  FAR_CHECK(plan2.active_nodes[0].opacity > 0.49f && plan2.active_nodes[0].opacity < 0.51f);
}

void test_fuzz_malformed_manifests_never_crash() {
  const char* bad_inputs[] = {
      "",
      "{",
      "[]",
      "{\"version\": 99, \"name\": \"x\"}",
      "{\"version\": 1, \"name\": \"\"}",
      "{\"version\": 1, \"name\": \"x\", \"nodes\": [{}]}",
      "{\"version\": 1, \"name\": \"x\", \"nodes\": \"not_array\"}",
      "{\"version\": 1, \"name\": \"x\"} trailing",
      "{\"version\": 1, \"name\": \"x\", \"triggers\": [{\"condition\": \"bad_cond\"}]}",
  };
  for (const char* bad : bad_inputs) {
    auto res = far::effects::EffectPackage::ParseFromString(bad);
    FAR_CHECK(!res.ok());
  }
}

}  // namespace

int main() {
  test_parse_valid_and_triggers();
  test_fuzz_malformed_manifests_never_crash();
  return 0;
}
