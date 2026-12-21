#include "core/render/face_mesh.h"

namespace far {
namespace render {

std::vector<MeshVertex> FaceMeshBuilder::BuildVertices(const tracking::FaceTrackOutput& face) {
  std::vector<MeshVertex> verts;
  verts.reserve(face.landmarks.size());
  for (const auto& lm : face.landmarks) {
    MeshVertex v;
    v.pos_xy[0] = lm.x * 2.0f - 1.0f;
    v.pos_xy[1] = 1.0f - lm.y * 2.0f;
    v.uv[0] = lm.x;
    v.uv[1] = lm.y;
    verts.push_back(v);
  }
  return verts;
}

const std::vector<uint16_t>& FaceMeshBuilder::CanonicalIndices() {
  // Minimal canonical facial region fan (eyes, nose, mouth, face oval)
  static const std::vector<uint16_t> kIndices = {
      10, 33, 1, 10, 1, 263, 33, 13, 1, 1, 13, 263, 33, 152, 13, 13, 152, 263,
  };
  return kIndices;
}

}  // namespace render
}  // namespace far
