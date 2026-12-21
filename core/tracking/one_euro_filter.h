#ifndef FAR_CORE_TRACKING_ONE_EURO_FILTER_H
#define FAR_CORE_TRACKING_ONE_EURO_FILTER_H

#include "core/common/math.h"

#include <cstdint>

namespace far {
namespace tracking {

/// Adaptive 1-Euro low-pass filter for jitter-free, low-latency landmark smoothing.
class OneEuroFilter {
 public:
  OneEuroFilter(float min_cutoff = 1.0f, float beta = 0.05f, float d_cutoff = 1.0f);

  void Reset();
  float Filter(float value, int64_t timestamp_ns);

  bool IsInitialized() const { return initialized_; }

 private:
  static float Alpha(float cutoff, float dt_sec);

  float min_cutoff_ = 1.0f;
  float beta_ = 0.05f;
  float d_cutoff_ = 1.0f;

  bool initialized_ = false;
  int64_t last_timestamp_ns_ = 0;
  float x_prev_ = 0.0f;
  float dx_prev_ = 0.0f;
};

/// Convenience 3D vector wrapper over three independent OneEuroFilters.
class OneEuroFilter3D {
 public:
  OneEuroFilter3D(float min_cutoff = 1.0f, float beta = 0.05f, float d_cutoff = 1.0f);

  void Reset();
  Vec3f Filter(const Vec3f& value, int64_t timestamp_ns);

 private:
  OneEuroFilter fx_;
  OneEuroFilter fy_;
  OneEuroFilter fz_;
};

}  // namespace tracking
}  // namespace far

#endif  // FAR_CORE_TRACKING_ONE_EURO_FILTER_H
