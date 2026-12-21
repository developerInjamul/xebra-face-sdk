#include "core/ml/inference.h"
#include "core/pipeline/async_inference_worker.h"
#include "core/tracking/face_tracker.h"
#include "core/tracking/one_euro_filter.h"

#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <thread>

#define FAR_CHECK(cond)                                                          \
  do {                                                                           \
    if (!(cond)) {                                                               \
      std::fprintf(stderr, "Check failed at %s:%d: %s\n", __FILE__, __LINE__,    \
                   #cond);                                                       \
      std::abort();                                                              \
    }                                                                            \
  } while (false)

namespace {

void test_ml_interface_stub() {
  auto session = far::ml::CreateDefaultInferenceSession();
  FAR_CHECK(session != nullptr);
  FAR_CHECK(std::string(session->BackendName()) == "LiteRT");

  far::ml::SessionOptions opts;
  far::Status st = session->LoadFromFile("", opts);
  FAR_CHECK(st.code() == far::StatusCode::InvalidArgument);

  // Without FAR_HAS_LITERT linked, returns Unsupported cleanly without crashing.
  st = session->LoadFromFile("models/poc/face_landmark.tflite", opts);
  FAR_CHECK(st.code() == far::StatusCode::Unsupported);
}

void test_one_euro_filter_jitter_and_nan_safety() {
  far::tracking::OneEuroFilter filter(1.0f, 0.05f, 1.0f);
  const int64_t step_ns = 33333333LL;  // 30 FPS

  // Feed noisy oscillation around 0.5f; filtered output must stay closer to 0.5f.
  float max_dev = 0.0f;
  for (int i = 0; i < 60; ++i) {
    const float raw = 0.5f + ((i % 2 == 0) ? 0.04f : -0.04f);
    const float filtered = filter.Filter(raw, static_cast<int64_t>(i + 1) * step_ns);
    FAR_CHECK(std::isfinite(filtered));
    if (i > 15) {
      max_dev = std::fmax(max_dev, std::fabs(filtered - 0.5f));
    }
  }
  FAR_CHECK(max_dev < 0.025f);

  // NaN input must never poison filter state.
  const float safe_val = filter.Filter(std::numeric_limits<float>::quiet_NaN(), 100 * step_ns);
  FAR_CHECK(std::isfinite(safe_val));
}

void test_face_tracker_smoothing_and_loss_handling() {
  far::tracking::FaceTrackerConfig cfg;
  cfg.max_hold_frames = 2u;
  far::tracking::FaceTracker tracker(cfg);
  FAR_CHECK(tracker.State() == far::tracking::TrackerState::Detecting);

  far::tracking::FaceTrackOutput obs;
  obs.is_tracked = true;
  obs.confidence = 0.95f;
  obs.bbox = {0.25f, 0.25f, 0.5f, 0.5f};
  obs.landmarks = {{0.5f, 0.5f, 0.0f}, {0.4f, 0.4f, 0.0f}};

  auto r1 = tracker.UpdateWithObservation(&obs, 100000000LL);
  FAR_CHECK(r1.faces.size() == 1u);
  FAR_CHECK(tracker.State() == far::tracking::TrackerState::Tracking);
  const uint32_t id = r1.faces[0].face_id;
  FAR_CHECK(id > 0u);

  // 1st missed frame: held with decayed confidence
  auto r_miss1 = tracker.UpdateWithObservation(nullptr, 133333333LL);
  FAR_CHECK(r_miss1.faces.size() == 1u);
  FAR_CHECK(r_miss1.faces[0].face_id == id);
  FAR_CHECK(r_miss1.faces[0].confidence < 0.95f);

  // 2nd missed frame: held with lower confidence
  auto r_miss2 = tracker.UpdateWithObservation(nullptr, 166666666LL);
  FAR_CHECK(r_miss2.faces.size() == 1u);
  FAR_CHECK(r_miss2.faces[0].confidence < r_miss1.faces[0].confidence);

  // 3rd missed frame: exceeds max_hold_frames -> Lost
  auto r_miss3 = tracker.UpdateWithObservation(nullptr, 200000000LL);
  FAR_CHECK(r_miss3.faces.empty());
  FAR_CHECK(tracker.State() == far::tracking::TrackerState::Lost);
}

void test_async_inference_worker_non_blocking() {
  far::pipeline::AsyncInferenceWorker worker;
  worker.Start([](const far::tracking::InferenceInputFrame& frame) {
    // Simulate slow 15 ms ML inference.
    std::this_thread::sleep_for(std::chrono::milliseconds(15));
    far::tracking::TrackingResult res;
    res.timestamp_ns = frame.timestamp_ns;
    far::tracking::FaceTrackOutput face;
    face.face_id = 1u;
    face.is_tracked = true;
    face.confidence = 0.9f;
    face.timestamp_ns = frame.timestamp_ns;
    res.faces.push_back(face);
    return res;
  });

  // Submit 30 frames rapidly on render thread; must complete well under 100 ms (never waits on 15 ms * 30 = 450 ms).
  const auto t0 = std::chrono::steady_clock::now();
  for (int i = 1; i <= 30; ++i) {
    far::tracking::InferenceInputFrame f;
    f.width = 256u;
    f.height = 256u;
    f.timestamp_ns = static_cast<int64_t>(i) * 1000000LL;
    worker.SubmitFrame(std::move(f));
    std::this_thread::sleep_for(std::chrono::milliseconds(1));
  }
  const auto submit_ms =
      std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
  FAR_CHECK(submit_ms < 150.0);

  // Wait briefly for at least one inference result to publish.
  far::tracking::TrackingResult latest;
  bool got_result = false;
  for (int attempt = 0; attempt < 50; ++attempt) {
    if (worker.TryGetLatestResult(latest)) {
      got_result = true;
      break;
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(5));
  }
  FAR_CHECK(got_result);
  FAR_CHECK(latest.faces.size() == 1u);
  FAR_CHECK(worker.ProcessedCount() < 30u);  // Stale frames were dropped

  worker.Stop();
  FAR_CHECK(!worker.IsRunning());
}

}  // namespace

int main() {
  test_ml_interface_stub();
  test_one_euro_filter_jitter_and_nan_safety();
  test_face_tracker_smoothing_and_loss_handling();
  test_async_inference_worker_non_blocking();
  return 0;
}
