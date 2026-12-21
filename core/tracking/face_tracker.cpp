#include "core/tracking/face_tracker.h"

#include <chrono>

namespace far {
namespace tracking {

FaceTracker::FaceTracker(FaceTrackerConfig config) : config_(config) {}

void FaceTracker::Reset() {
  state_ = TrackerState::Detecting;
  missed_frames_ = 0u;
  last_valid_ = {};
  landmark_filters_.clear();
}

void FaceTracker::ResetFilters(size_t landmark_count) {
  landmark_filters_.clear();
  landmark_filters_.reserve(landmark_count);
  for (size_t i = 0; i < landmark_count; ++i) {
    landmark_filters_.emplace_back(config_.filter_min_cutoff, config_.filter_beta, 1.0f);
  }
}

TrackingResult FaceTracker::UpdateWithObservation(const FaceTrackOutput* raw_observation,
                                                  int64_t timestamp_ns) {
  TrackingResult result;
  result.timestamp_ns = timestamp_ns;

  const bool valid_obs =
      (raw_observation != nullptr) && raw_observation->is_tracked &&
      (raw_observation->confidence >= config_.min_detection_confidence) &&
      !raw_observation->landmarks.empty();

  if (valid_obs) {
    const bool reacquired = (state_ != TrackerState::Tracking) ||
                            (landmark_filters_.size() != raw_observation->landmarks.size());
    if (reacquired) {
      ResetFilters(raw_observation->landmarks.size());
      last_valid_.face_id = (last_valid_.face_id != 0u) ? last_valid_.face_id : next_face_id_++;
    }

    FaceTrackOutput smoothed = *raw_observation;
    smoothed.face_id = last_valid_.face_id;
    smoothed.timestamp_ns = timestamp_ns;
    smoothed.is_tracked = true;

    for (size_t i = 0; i < smoothed.landmarks.size(); ++i) {
      smoothed.landmarks[i] = landmark_filters_[i].Filter(smoothed.landmarks[i], timestamp_ns);
    }

    last_valid_ = smoothed;
    missed_frames_ = 0u;
    state_ = TrackerState::Tracking;
    result.faces.push_back(smoothed);
    return result;
  }

  // Graceful face-loss hold/fade policy (no NaNs or sudden pops)
  if (state_ == TrackerState::Tracking && missed_frames_ < config_.max_hold_frames) {
    ++missed_frames_;
    FaceTrackOutput held = last_valid_;
    held.timestamp_ns = timestamp_ns;
    const float decay =
        1.0f - (static_cast<float>(missed_frames_) / static_cast<float>(config_.max_hold_frames + 1u));
    held.confidence = last_valid_.confidence * decay;
    result.faces.push_back(held);
    return result;
  }

  state_ = TrackerState::Lost;
  missed_frames_ = 0u;
  last_valid_ = {};
  landmark_filters_.clear();
  return result;
}

TrackingResult FaceTracker::ProcessFrame(const InferenceInputFrame& frame,
                                         ml::InferenceSession* detector,
                                         ml::InferenceSession* landmarker) {
  const auto t0 = std::chrono::steady_clock::now();

  // When ML sessions are not loaded yet (Step 03 skeleton / host mode),
  // gracefully report no detection without blocking.
  (void)detector;
  (void)landmarker;
  TrackingResult res = UpdateWithObservation(nullptr, frame.timestamp_ns);

  const auto t1 = std::chrono::steady_clock::now();
  res.inference_ms = std::chrono::duration<double, std::milli>(t1 - t0).count();
  return res;
}

}  // namespace tracking
}  // namespace far
