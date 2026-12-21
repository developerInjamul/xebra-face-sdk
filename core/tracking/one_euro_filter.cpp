#include "core/tracking/one_euro_filter.h"

#include <cmath>

namespace far {
namespace tracking {

namespace {

constexpr float kPi = 3.14159265358979323846f;
constexpr float kMinDtSec = 1e-4f;
constexpr float kMaxDtSec = 0.5f;

float LowPass(float x, float prev_x, float alpha) {
  return alpha * x + (1.0f - alpha) * prev_x;
}

}  // namespace

OneEuroFilter::OneEuroFilter(float min_cutoff, float beta, float d_cutoff)
    : min_cutoff_(min_cutoff), beta_(beta), d_cutoff_(d_cutoff) {}

void OneEuroFilter::Reset() {
  initialized_ = false;
  last_timestamp_ns_ = 0;
  x_prev_ = 0.0f;
  dx_prev_ = 0.0f;
}

float OneEuroFilter::Alpha(float cutoff, float dt_sec) {
  const float tau = 1.0f / (2.0f * kPi * cutoff);
  return 1.0f / (1.0f + tau / dt_sec);
}

float OneEuroFilter::Filter(float value, int64_t timestamp_ns) {
  if (!std::isfinite(value)) {
    return initialized_ ? x_prev_ : 0.0f;
  }
  if (!initialized_) {
    initialized_ = true;
    last_timestamp_ns_ = timestamp_ns;
    x_prev_ = value;
    dx_prev_ = 0.0f;
    return value;
  }

  float dt_sec = static_cast<float>(timestamp_ns - last_timestamp_ns_) * 1e-9f;
  if (dt_sec < kMinDtSec) {
    dt_sec = kMinDtSec;
  } else if (dt_sec > kMaxDtSec) {
    dt_sec = kMaxDtSec;
  }
  last_timestamp_ns_ = timestamp_ns;

  const float dx = (value - x_prev_) / dt_sec;
  const float alpha_d = Alpha(d_cutoff_, dt_sec);
  const float dx_hat = LowPass(dx, dx_prev_, alpha_d);
  dx_prev_ = dx_hat;

  const float cutoff = min_cutoff_ + beta_ * std::fabs(dx_hat);
  const float alpha = Alpha(cutoff, dt_sec);
  const float x_hat = LowPass(value, x_prev_, alpha);
  x_prev_ = x_hat;
  return x_hat;
}

OneEuroFilter3D::OneEuroFilter3D(float min_cutoff, float beta, float d_cutoff)
    : fx_(min_cutoff, beta, d_cutoff),
      fy_(min_cutoff, beta, d_cutoff),
      fz_(min_cutoff, beta, d_cutoff) {}

void OneEuroFilter3D::Reset() {
  fx_.Reset();
  fy_.Reset();
  fz_.Reset();
}

Vec3f OneEuroFilter3D::Filter(const Vec3f& value, int64_t timestamp_ns) {
  return {
      fx_.Filter(value.x, timestamp_ns),
      fy_.Filter(value.y, timestamp_ns),
      fz_.Filter(value.z, timestamp_ns),
  };
}

}  // namespace tracking
}  // namespace far
