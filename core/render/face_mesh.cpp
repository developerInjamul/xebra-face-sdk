#include "core/render/face_mesh.h"

#include <algorithm>
#include <cmath>

namespace far {
namespace render {

namespace {

float Dot(Vec2f a, Vec2f b) { return a.x * b.x + a.y * b.y; }

Vec2f LandmarkToIso(const tracking::FaceTrackOutput& face, size_t idx, float aspect) {
  const auto& lm = face.landmarks[idx];
  return {lm.x * aspect, 1.0f - lm.y};
}

float QuinticFalloff(float k) {
  const float t = std::fmin(std::fmax(k, 0.0f), 1.0f);
  return t * t * t * (t * (t * 6.0f - 15.0f) + 10.0f);
}

float SmoothStep(float edge0, float edge1, float x) {
  const float t = std::fmin(std::fmax((x - edge0) / (edge1 - edge0), 0.0f), 1.0f);
  return t * t * (3.0f - 2.0f * t);
}

Vec2f PullToward(Vec2f p, Vec2f anchor, Vec2f target, float radius, float strength) {
  const float dist = (p - anchor).Length();
  if (dist < radius && radius > 1e-4f) {
    const float w = QuinticFalloff(1.0f - dist / radius);
    return p + (target - anchor) * (strength * w);
  }
  return p;
}

Vec2f EnlargeEye(Vec2f p, Vec2f center, Vec2f right_dir, Vec2f up_dir,
                 float rx, float ry, float amount) {
  const Vec2f d = p - center;
  const float dx = Dot(d, right_dir) / std::fmax(rx, 1e-4f);
  const float dy = Dot(d, up_dir) / std::fmax(ry, 1e-4f);
  const float dist = std::sqrt(dx * dx + dy * dy);
  if (dist < 1.0f) {
    const float w = QuinticFalloff(1.0f - dist);
    return p + d * (amount * 0.18f * w);
  }
  return p;
}

}  // namespace

std::vector<MeshVertex> FaceMeshBuilder::BuildVertices(const tracking::FaceTrackOutput& face) {
  std::vector<MeshVertex> verts;
  verts.reserve(face.landmarks.size());
  for (const auto& lm : face.landmarks) {
    MeshVertex v;
    v.pos_xy[0] = lm.x * 2.0f - 1.0f;
    v.pos_xy[1] = 1.0f - lm.y * 2.0f;
    v.uv[0] = lm.x;
    v.uv[1] = 1.0f - lm.y;
    verts.push_back(v);
  }
  return verts;
}

const std::vector<uint16_t>& FaceMeshBuilder::LipIndices() {
  // Exact MediaPipe 468 outer (20) & inner (20) lip ring stitched into 40 triangles.
  // Inner mouth/teeth remain completely open.
  static const std::vector<uint16_t> kLipIndices = {
      // Upper lip outer->inner
      61, 185, 78,   185, 191, 78,   185, 40, 191,   40, 80, 191,
      40, 39, 80,    39, 81, 80,     39, 37, 81,    37, 82, 81,
      37, 0, 82,     0, 13, 82,      0, 267, 13,    267, 312, 13,
      267, 269, 312, 269, 311, 312,  269, 270, 311, 270, 310, 311,
      270, 409, 310, 409, 415, 310,  409, 291, 415, 291, 308, 415,
      // Lower lip outer->inner
      291, 375, 308, 375, 324, 308,  375, 321, 324, 321, 318, 324,
      321, 405, 318, 405, 402, 318,  405, 314, 402, 314, 317, 402,
      314, 17, 317,  17, 14, 317,    17, 84, 14,    84, 87, 14,
      84, 181, 87,   181, 178, 87,   181, 91, 178,  91, 88, 178,
      91, 146, 88,   146, 95, 88,    146, 61, 95,   61, 78, 95,
  };
  return kLipIndices;
}

ReshapeMeshData FaceMeshBuilder::BuildFeatheredLipMesh(const tracking::FaceTrackOutput& face) {
  ReshapeMeshData out;
  if (face.landmarks.size() < 468u) {
    return out;
  }
  // 20 outer lip landmarks & 20 matching inner lip landmarks in closed-loop order
  static constexpr size_t kOuter[20] = {
      61, 185, 40, 39, 37, 0, 267, 269, 270, 409,
      291, 375, 321, 405, 314, 17, 84, 181, 91, 146
  };
  static constexpr size_t kInner[20] = {
      78, 191, 80, 81, 82, 13, 312, 311, 310, 415,
      308, 324, 318, 402, 317, 14, 87, 178, 88, 95
  };

  out.vertices.reserve(60u);
  auto push_lm = [&](float x, float y, float alpha) {
    MeshVertex mv;
    mv.pos_xy[0] = x * 2.0f - 1.0f;
    mv.pos_xy[1] = 1.0f - y * 2.0f;
    mv.uv[0] = x;
    mv.uv[1] = 1.0f - y;
    mv.alpha = alpha;
    out.vertices.push_back(mv);
  };

  // Ring 0 (0..19): Outer vermilion border (feathered to 0.0)
  for (size_t i = 0; i < 20; ++i) {
    const auto& p = face.landmarks[kOuter[i]];
    push_lm(p.x, p.y, 0.0f);
  }
  // Ring 1 (20..39): Mid-lip core (saturated 1.0)
  for (size_t i = 0; i < 20; ++i) {
    const auto& po = face.landmarks[kOuter[i]];
    const auto& pi = face.landmarks[kInner[i]];
    push_lm((po.x + pi.x) * 0.5f, (po.y + pi.y) * 0.5f, 1.0f);
  }
  // Ring 2 (40..59): Inner lip border (feathered to 0.05 so teeth stay clean)
  for (size_t i = 0; i < 20; ++i) {
    const auto& p = face.landmarks[kInner[i]];
    push_lm(p.x, p.y, 0.05f);
  }

  out.indices.reserve(20u * 12u);
  for (size_t i = 0; i < 20; ++i) {
    const size_t next = (i + 1u) % 20u;
    const uint16_t o0 = static_cast<uint16_t>(i);
    const uint16_t o1 = static_cast<uint16_t>(next);
    const uint16_t m0 = static_cast<uint16_t>(20u + i);
    const uint16_t m1 = static_cast<uint16_t>(20u + next);
    const uint16_t n0 = static_cast<uint16_t>(40u + i);
    const uint16_t n1 = static_cast<uint16_t>(40u + next);
    // Outer -> Mid strip
    out.indices.push_back(o0); out.indices.push_back(o1); out.indices.push_back(m0);
    out.indices.push_back(o1); out.indices.push_back(m1); out.indices.push_back(m0);
    // Mid -> Inner strip
    out.indices.push_back(m0); out.indices.push_back(m1); out.indices.push_back(n0);
    out.indices.push_back(m1); out.indices.push_back(n1); out.indices.push_back(n0);
  }
  return out;
}

const std::vector<uint16_t>& FaceMeshBuilder::CanonicalIndices() {
  // Dense canonical face mesh: face oval ring + inner facial regions + lip ring
  static const std::vector<uint16_t> kIndices = {
      // Face oval perimeter fanned to nose/forehead/chin anchors
      10, 338, 151,   338, 297, 151,  297, 332, 284,  297, 284, 251,
      151, 297, 333,  333, 297, 284,  284, 251, 389,  389, 356, 454,
      454, 323, 361,  361, 288, 397,  397, 365, 379,  379, 378, 400,
      400, 377, 152,  152, 148, 176,  176, 149, 150,  150, 136, 172,
      172, 58, 132,   132, 93, 234,   234, 127, 162,  162, 21, 54,
      54, 103, 67,    67, 109, 10,    10, 151, 109,   109, 151, 108,
      // Forehead & cheeks
      151, 333, 9,    151, 9, 108,    9, 333, 285,    9, 108, 55,
      1, 6, 195,      6, 168, 9,      1, 49, 131,     1, 279, 360,
      33, 130, 226,   133, 173, 157,  362, 398, 384,  263, 466, 388,
      // Cheeks to jawline
      234, 93, 116,   93, 132, 147,   132, 58, 177,   58, 172, 215,
      454, 323, 345,  323, 361, 376,  361, 288, 401,  288, 397, 435,
      // Chin & mouth bridge
      152, 175, 199,  199, 200, 18,   17, 18, 200,
      // Lip ring
      61, 185, 78,   185, 191, 78,   185, 40, 191,   40, 80, 191,
      40, 39, 80,    39, 81, 80,     39, 37, 81,    37, 82, 81,
      37, 0, 82,     0, 13, 82,      0, 267, 13,    267, 312, 13,
      267, 269, 312, 269, 311, 312,  269, 270, 311, 270, 310, 311,
      270, 409, 310, 409, 415, 310,  409, 291, 415, 291, 308, 415,
      291, 375, 308, 375, 324, 308,  375, 321, 324, 321, 318, 324,
      321, 405, 318, 405, 402, 318,  405, 314, 402, 314, 317, 402,
      314, 17, 317,  17, 14, 317,    17, 84, 14,    84, 87, 14,
      84, 181, 87,   181, 178, 87,   181, 91, 178,  91, 88, 178,
      91, 146, 88,   146, 95, 88,    146, 61, 95,   61, 78, 95,
  };
  return kIndices;
}

ReshapeMeshData FaceMeshBuilder::BuildReshapeGrid(const tracking::FaceTrackOutput& face,
                                                  float face_slim,
                                                  float eye_enlarge,
                                                  float nose_slim,
                                                  float chin_length,
                                                  float aspect,
                                                  uint32_t grid_cols,
                                                  uint32_t grid_rows,
                                                  float v_face,
                                                  float cheekbone,
                                                  float forehead,
                                                  float mouth_size,
                                                  float smile) {
  ReshapeMeshData out;
  if (face.landmarks.size() < 468u || grid_cols < 2u || grid_rows < 2u) {
    return out;
  }

  const float asp = (aspect > 0.01f) ? aspect : 1.0f;
  const Vec2f forehead_pt = LandmarkToIso(face, 10, asp);
  const Vec2f chin = LandmarkToIso(face, 152, asp);
  const Vec2f nose_tip = LandmarkToIso(face, 1, asp);

  const Vec2f axis_v = forehead_pt - chin;
  const float face_h = std::fmax(axis_v.Length(), 0.05f);
  const Vec2f up_dir = axis_v * (1.0f / face_h);
  const Vec2f right_dir{up_dir.y, -up_dir.x};
  const float R = face_h * 0.52f;
  const Vec2f fc = (forehead_pt + chin) * 0.5f;

  // Exact eye centers & widths from 468-point corners
  const Vec2f le_outer = LandmarkToIso(face, 33, asp);
  const Vec2f le_inner = LandmarkToIso(face, 133, asp);
  const Vec2f le = (le_outer + le_inner) * 0.5f;
  const float le_w = std::fmax((le_inner - le_outer).Length(), R * 0.16f);

  const Vec2f re_inner = LandmarkToIso(face, 362, asp);
  const Vec2f re_outer = LandmarkToIso(face, 263, asp);
  const Vec2f re = (re_inner + re_outer) * 0.5f;
  const float re_w = std::fmax((re_outer - re_inner).Length(), R * 0.16f);

  // Exact nose alae
  const Vec2f nose_l = LandmarkToIso(face, 129, asp);
  const Vec2f nose_r = LandmarkToIso(face, 358, asp);
  const float nose_r_rad = std::fmax((nose_r - nose_l).Length() * 0.85f, R * 0.16f);

  // Exact mouth corners & center
  const Vec2f mouth_l = LandmarkToIso(face, 61, asp);
  const Vec2f mouth_r = LandmarkToIso(face, 291, asp);
  const Vec2f mouth_c = (LandmarkToIso(face, 13, asp) + LandmarkToIso(face, 14, asp)) * 0.5f;
  const float mouth_w = std::fmax((mouth_r - mouth_l).Length(), R * 0.28f);

  const uint32_t stride_x = grid_cols + 1u;
  const uint32_t stride_y = grid_rows + 1u;
  out.vertices.reserve(static_cast<size_t>(stride_x) * stride_y);

  for (uint32_t iy = 0u; iy <= grid_rows; ++iy) {
    const float v = static_cast<float>(iy) / static_cast<float>(grid_rows);
    for (uint32_t ix = 0u; ix <= grid_cols; ++ix) {
      const float u = static_cast<float>(ix) / static_cast<float>(grid_cols);

      MeshVertex mv;
      mv.uv[0] = u;
      mv.uv[1] = v;

      // Pin screen boundary vertices so edges never tear
      if (ix == 0u || ix == grid_cols || iy == 0u || iy == grid_rows) {
        mv.pos_xy[0] = u * 2.0f - 1.0f;
        mv.pos_xy[1] = v * 2.0f - 1.0f;
        out.vertices.push_back(mv);
        continue;
      }

      Vec2f p{u * asp, v};

      if (eye_enlarge > 0.001f) {
        p = EnlargeEye(p, le, right_dir, up_dir, le_w * 0.82f, le_w * 0.62f, eye_enlarge);
        p = EnlargeEye(p, re, right_dir, up_dir, re_w * 0.82f, re_w * 0.62f, eye_enlarge);
      }

      if (face_slim > 0.001f || v_face > 0.001f || cheekbone > 0.001f) {
        static constexpr float kPi = 3.14159265f;
        const Vec2f rel = (p - fc) * (1.0f / R);
        const float x = Dot(rel, right_dir);
        const float y = Dot(rel, up_dir);
        const float hx = std::sin(std::fmin(std::fmax(x / 1.02f, -1.0f), 1.0f) * kPi);

        float total_slim = 0.0f;
        if (face_slim > 0.001f) {
          const float below_eyes = SmoothStep(0.16f, -0.06f, y);
          const float vy = std::exp(-std::pow((y + 0.28f) / 0.40f, 2.0f)) * below_eyes;
          total_slim += face_slim * 0.085f * vy;
        }
        if (v_face > 0.001f) {
          const float below_mouth = SmoothStep(-0.12f, -0.34f, y);
          const float vy = std::exp(-std::pow((y + 0.54f) / 0.28f, 2.0f)) * below_mouth;
          total_slim += v_face * 0.075f * vy;
        }
        if (cheekbone > 0.001f) {
          const float vy = std::exp(-std::pow((y + 0.06f) / 0.20f, 2.0f));
          total_slim += cheekbone * 0.070f * vy;
        }
        p = p - right_dir * (total_slim * hx * R);
      }

      if (nose_slim > 0.001f) {
        const float n_str = nose_slim * 0.14f;
        p = PullToward(p, nose_l, nose_tip, nose_r_rad, n_str);
        p = PullToward(p, nose_r, nose_tip, nose_r_rad, n_str);
      }

      if (std::fabs(chin_length) > 0.001f) {
        const Vec2f target = chin - up_dir * (chin_length * R * 0.085f);
        p = PullToward(p, chin, target, R * 0.34f, 1.0f);
      }

      if (std::fabs(forehead) > 0.001f) {
        const Vec2f target = forehead_pt + up_dir * (forehead * R * 0.075f);
        p = PullToward(p, forehead_pt, target, R * 0.36f, 1.0f);
      }

      if (std::fabs(mouth_size) > 0.001f) {
        const Vec2f dm = p - mouth_c;
        const float m_rad = mouth_w * 0.85f;
        const float dist = dm.Length();
        if (dist < m_rad && m_rad > 1e-4f) {
          const float w = QuinticFalloff(1.0f - dist / m_rad);
          p = p + dm * (mouth_size * 0.14f * w);
        }
      }

      if (smile > 0.001f) {
        const float s_rad = mouth_w * 0.42f;
        const Vec2f lift = up_dir * (smile * R * 0.055f);
        p = PullToward(p, mouth_l, mouth_l + lift, s_rad, 1.0f);
        p = PullToward(p, mouth_r, mouth_r + lift, s_rad, 1.0f);
      }

      const float out_u = std::fmin(std::fmax(p.x / asp, 0.0f), 1.0f);
      const float out_v = std::fmin(std::fmax(p.y, 0.0f), 1.0f);
      mv.pos_xy[0] = out_u * 2.0f - 1.0f;
      mv.pos_xy[1] = out_v * 2.0f - 1.0f;
      out.vertices.push_back(mv);
    }
  }

  out.indices.reserve(static_cast<size_t>(grid_cols) * grid_rows * 6u);
  for (uint32_t iy = 0u; iy < grid_rows; ++iy) {
    for (uint32_t ix = 0u; ix < grid_cols; ++ix) {
      const uint16_t i0 = static_cast<uint16_t>(iy * stride_x + ix);
      const uint16_t i1 = static_cast<uint16_t>(i0 + 1u);
      const uint16_t i2 = static_cast<uint16_t>(i0 + stride_x);
      const uint16_t i3 = static_cast<uint16_t>(i2 + 1u);
      out.indices.push_back(i0);
      out.indices.push_back(i1);
      out.indices.push_back(i2);
      out.indices.push_back(i1);
      out.indices.push_back(i3);
      out.indices.push_back(i2);
    }
  }
  return out;
}

}  // namespace render
}  // namespace far
