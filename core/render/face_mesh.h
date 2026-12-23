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
  float alpha = 1.0f;
};

struct ReshapeMeshData {
  std::vector<MeshVertex> vertices;
  std::vector<uint16_t> indices;
};

/// Indexed canonical face mesh builder for mesh-based reshape, UV makeup, and depth occlusion.
class FaceMeshBuilder {
 public:
  static std::vector<MeshVertex> BuildVertices(const tracking::FaceTrackOutput& face);
  static const std::vector<uint16_t>& CanonicalIndices();
  static const std::vector<uint16_t>& LipIndices();

  /// Builds a 3-ring feathered lip mesh (outer border -> saturated mid-lip -> inner border)
  /// so lipstick blends softly without jagged polygon edges or painting teeth.
  static ReshapeMeshData BuildFeatheredLipMesh(const tracking::FaceTrackOutput& face);

  /// Builds a high-density 2D screen-space triangle grid whose vertices are displaced by 468-pt landmarks.
  /// Vertices outside the face contour have zero displacement (zero background distortion).
  static ReshapeMeshData BuildReshapeGrid(const tracking::FaceTrackOutput& face,
                                          float face_slim,
                                          float eye_enlarge,
                                          float nose_slim,
                                          float chin_length,
                                          float aspect,
                                          uint32_t grid_cols = 48u,
                                          uint32_t grid_rows = 64u,
                                          float v_face = 0.0f,
                                          float cheekbone = 0.0f,
                                          float forehead = 0.0f,
                                          float mouth_size = 0.0f,
                                          float smile = 0.0f);
};

}  // namespace render
}  // namespace far

#endif  // FAR_CORE_RENDER_FACE_MESH_H
