#ifndef FAR_CORE_TRACKING_FACE_TRACKER_H
#define FAR_CORE_TRACKING_FACE_TRACKER_H

#include "core/ml/inference.h"
#include "core/tracking/one_euro_filter.h"
#include "core/tracking/tracker_types.h"

#include <cstdint>
#include <memory>
#include <vector>

namespace far {
namespace tracking {

enum class TrackerState {
  Detecting = 0,
  Tracking = 1,
  Lost = 2,
};

struct FaceTrackerConfig {
  float min_detection_confidence = 0.5f;
  uint32_t max_hold_frames = 12u;
  float filter_min_cutoff = 2.0f;
  float filter_beta = 20.0f;
};

/// Coordinates detect -> track-by-ROI -> re-detect on loss, temporal One Euro
/// smoothing, and graceful face-loss hold/fade.
class FaceTracker {
 public:
  explicit FaceTracker(FaceTrackerConfig config = {});

  /// Processes a raw observation (from ML inference or synthetic test) and updates
  /// smoothed state + loss handling.
  TrackingResult UpdateWithObservation(const FaceTrackOutput* raw_observation,
                                       int64_t timestamp_ns);

  /// Runs inference sessions (if loaded) on `frame` and returns smoothed tracking output.
  TrackingResult ProcessFrame(const InferenceInputFrame& frame,
                              ml::InferenceSession* detector,
                              ml::InferenceSession* landmarker);

  void Reset();
  TrackerState State() const { return state_; }

 private:
  void ResetFilters(size_t landmark_count);

  FaceTrackerConfig config_{};
  TrackerState state_ = TrackerState::Detecting;
  uint32_t missed_frames_ = 0u;
  uint32_t next_face_id_ = 1u;

  FaceTrackOutput last_valid_{};
  std::vector<OneEuroFilter3D> landmark_filters_;
};

}  // namespace tracking
}  // namespace far

#endif  // FAR_CORE_TRACKING_FACE_TRACKER_H
