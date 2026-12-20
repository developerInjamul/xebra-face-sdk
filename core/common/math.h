#ifndef FAR_COMMON_MATH_H
#define FAR_COMMON_MATH_H

#include <array>
#include <cmath>

namespace far {

struct Vec2f {
  float x = 0.0f;
  float y = 0.0f;

  Vec2f operator+(const Vec2f& rhs) const { return {x + rhs.x, y + rhs.y}; }
  Vec2f operator-(const Vec2f& rhs) const { return {x - rhs.x, y - rhs.y}; }
  Vec2f operator*(float s) const { return {x * s, y * s}; }

  float LengthSquared() const { return x * x + y * y; }
  float Length() const { return std::sqrt(LengthSquared()); }
};

struct Vec3f {
  float x = 0.0f;
  float y = 0.0f;
  float z = 0.0f;

  Vec3f operator+(const Vec3f& rhs) const { return {x + rhs.x, y + rhs.y, z + rhs.z}; }
  Vec3f operator-(const Vec3f& rhs) const { return {x - rhs.x, y - rhs.y, z - rhs.z}; }
  Vec3f operator*(float s) const { return {x * s, y * s, z * s}; }

  float LengthSquared() const { return x * x + y * y + z * z; }
  float Length() const { return std::sqrt(LengthSquared()); }

  static float Dot(const Vec3f& a, const Vec3f& b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
  }
};

struct Vec4f {
  float x = 0.0f;
  float y = 0.0f;
  float z = 0.0f;
  float w = 0.0f;
};

struct Rectf {
  float x = 0.0f;
  float y = 0.0f;
  float width = 0.0f;
  float height = 0.0f;

  bool IsValid() const { return width > 0.0f && height > 0.0f; }

  bool Contains(const Vec2f& pt) const {
    return pt.x >= x && pt.x <= (x + width) && pt.y >= y && pt.y <= (y + height);
  }
};

/// Column-major 4x4 matrix matching OpenGL ES and Metal conventions.
struct Mat4f {
  std::array<float, 16> m{};

  static Mat4f Identity() {
    Mat4f out;
    out.m[0] = 1.0f;
    out.m[5] = 1.0f;
    out.m[10] = 1.0f;
    out.m[15] = 1.0f;
    return out;
  }

  static Mat4f Multiply(const Mat4f& a, const Mat4f& b) {
    Mat4f out;
    for (int col = 0; col < 4; ++col) {
      for (int row = 0; row < 4; ++row) {
        float sum = 0.0f;
        for (int k = 0; k < 4; ++k) {
          sum += a.m[k * 4 + row] * b.m[col * 4 + k];
        }
        out.m[col * 4 + row] = sum;
      }
    }
    return out;
  }

  Vec3f TransformPoint(const Vec3f& p) const {
    const float w = m[3] * p.x + m[7] * p.y + m[11] * p.z + m[15];
    const float inv_w = (std::fabs(w) > 1e-6f) ? (1.0f / w) : 1.0f;
    return {
        (m[0] * p.x + m[4] * p.y + m[8] * p.z + m[12]) * inv_w,
        (m[1] * p.x + m[5] * p.y + m[9] * p.z + m[13]) * inv_w,
        (m[2] * p.x + m[6] * p.y + m[10] * p.z + m[14]) * inv_w,
    };
  }
};

template <typename T>
constexpr T Clamp(T value, T min_val, T max_val) {
  return (value < min_val) ? min_val : ((value > max_val) ? max_val : value);
}

inline float Lerp(float a, float b, float t) {
  return a + (b - a) * t;
}

inline bool NearlyEqual(float a, float b, float eps = 1e-5f) {
  return std::fabs(a - b) <= eps;
}

}  // namespace far

#endif  // FAR_COMMON_MATH_H
