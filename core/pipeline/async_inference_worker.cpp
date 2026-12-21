#include "core/pipeline/async_inference_worker.h"

#include <utility>

namespace far {
namespace pipeline {

AsyncInferenceWorker::~AsyncInferenceWorker() {
  Stop();
}

void AsyncInferenceWorker::Start(InferenceFn custom_fn) {
  if (running_.load(std::memory_order_acquire)) {
    return;
  }
  inference_fn_ = std::move(custom_fn);
  processed_count_.store(0u, std::memory_order_relaxed);
  has_pending_work_.store(false, std::memory_order_relaxed);
  running_.store(true, std::memory_order_release);
  worker_thread_ = std::thread(&AsyncInferenceWorker::WorkerLoop, this);
}

void AsyncInferenceWorker::Stop() {
  if (!running_.exchange(false, std::memory_order_acq_rel)) {
    return;
  }
  {
    std::lock_guard<std::mutex> lock(wake_mutex_);
  }
  wake_cv_.notify_all();
  if (worker_thread_.joinable()) {
    worker_thread_.join();
  }
  default_tracker_.Reset();
}

void AsyncInferenceWorker::SubmitFrame(tracking::InferenceInputFrame frame) {
  input_slot_.Publish(std::move(frame));
  has_pending_work_.store(true, std::memory_order_release);
  wake_cv_.notify_one();
}

bool AsyncInferenceWorker::TryGetLatestResult(tracking::TrackingResult& out_result) {
  return output_slot_.TryConsume(out_result);
}

void AsyncInferenceWorker::WorkerLoop() {
  while (running_.load(std::memory_order_acquire)) {
    tracking::InferenceInputFrame frame;
    if (!input_slot_.TryConsume(frame)) {
      std::unique_lock<std::mutex> lock(wake_mutex_);
      wake_cv_.wait(lock, [this]() {
        return !running_.load(std::memory_order_acquire) ||
               has_pending_work_.load(std::memory_order_acquire);
      });
      has_pending_work_.store(false, std::memory_order_release);
      if (!running_.load(std::memory_order_acquire)) {
        break;
      }
      if (!input_slot_.TryConsume(frame)) {
        continue;
      }
    }

    tracking::TrackingResult result =
        inference_fn_ ? inference_fn_(frame)
                      : default_tracker_.ProcessFrame(frame, nullptr, nullptr);
    output_slot_.Publish(std::move(result));
    processed_count_.fetch_add(1u, std::memory_order_relaxed);
  }
}

}  // namespace pipeline
}  // namespace far
