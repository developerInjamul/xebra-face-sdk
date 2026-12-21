#ifndef FAR_CORE_RENDER_FACE_MESH_H
#define FAR_CORE_RENDER_FACE_MESH_H

#include "core/common/math.h"
#include "core/tracking/tracker_types.h"

#include <cstdint>
#include <vector>

namespace far {
namespace render {

struct MeshVertex {
  float pos_xy[2] = {0.0f, 0.0f};
  float uv[2] = {0.0f, 0.0f};
};

/// Indexed canonical face mesh builder for UV-mapped PNG makeup & depth occlusion.
class FaceMeshBuilder {
 public:
  static std::vector<MeshVertex> BuildVertices(const tracking::FaceTrackOutput& face);
  static const std::vector<uint16_t>& CanonicalIndices();
};

}  // namespace render
}  // namespace far

#endif  // FAR_CORE_RENDER_FACE_MESH_H
