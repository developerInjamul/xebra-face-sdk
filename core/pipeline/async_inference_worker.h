#ifndef FAR_CORE_PIPELINE_ASYNC_INFERENCE_WORKER_H
#define FAR_CORE_PIPELINE_ASYNC_INFERENCE_WORKER_H

#include "core/common/memory.h"
#include "core/tracking/face_tracker.h"
#include "core/tracking/tracker_types.h"

#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <functional>
#include <mutex>
#include <thread>

namespace far {
namespace pipeline {

/// Dedicated asynchronous inference worker using wait-free DoubleBufferSlots.
///
/// The render thread calls SubmitFrame() and TryGetLatestResult() without ever
/// blocking on ML inference; stale unconsumed frames are automatically dropped.
class AsyncInferenceWorker {
 public:
  using InferenceFn = std::function<tracking::TrackingResult(const tracking::InferenceInputFrame&)>;

  AsyncInferenceWorker() = default;
  ~AsyncInferenceWorker();

  AsyncInferenceWorker(const AsyncInferenceWorker&) = delete;
  AsyncInferenceWorker& operator=(const AsyncInferenceWorker&) = delete;

  /// Starts the background inference thread.
  void Start(InferenceFn custom_fn = nullptr);

  /// Signals the worker to exit and joins the thread.
  void Stop();

  /// Submits a CPU-readable frame from the render thread (never blocks on inference).
  void SubmitFrame(tracking::InferenceInputFrame frame);

  /// Retrieves the newest completed tracking result if available.
  bool TryGetLatestResult(tracking::TrackingResult& out_result);

  uint64_t ProcessedCount() const { return processed_count_.load(std::memory_order_relaxed); }
  bool IsRunning() const { return running_.load(std::memory_order_acquire); }

 private:
  void WorkerLoop();

  DoubleBufferSlot<tracking::InferenceInputFrame> input_slot_;
  DoubleBufferSlot<tracking::TrackingResult> output_slot_;

  InferenceFn inference_fn_;
  tracking::FaceTracker default_tracker_;

  std::atomic<bool> running_{false};
  std::atomic<bool> has_pending_work_{false};
  std::atomic<uint64_t> processed_count_{0u};

  std::mutex wake_mutex_;
  std::condition_variable wake_cv_;
  std::thread worker_thread_;
};

}  // namespace pipeline
}  // namespace far

#endif  // FAR_CORE_PIPELINE_ASYNC_INFERENCE_WORKER_H
