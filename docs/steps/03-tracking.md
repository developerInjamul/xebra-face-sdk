# Step 3: Face Tracking & Async Inference

> **Timeline:** Months 2–3  
> **Status:** `IN PROGRESS`  
> **Prerequisites:** [Step 02: Android Render Skeleton](02-android-render.md) exit criteria passed  
> **Master Tracker:** [00-PROGRESS.md](../00-PROGRESS.md)

---

## Goal

Run LiteRT (TFLite) face detection, landmarking, and blendshapes asynchronously off the render thread, publishing smoothed landmarks, 6-DoF head pose, and expressions every frame without ever blocking rendering.

---

## Step-by-Step Checklist

### 3.1 ML Inference Abstraction (`core/ml/`)
- [x] Define engine-owned inference interface (`InferenceSession`, `TensorView`, `TensorDesc`, `SessionOptions`) in `core/ml/inference.h`
- [x] Implement LiteRT (TFLite) adapter (`core/ml/litert_session.h/.cpp`) with `FAR_HAS_LITERT` hook for GPU/NPU/CPU delegate fallback
- [ ] Benchmark ONNX Runtime vs. LiteRT on reference devices and record result in `docs/decisions/01-inference-runtime.md`

### 3.2 Async Pipeline & Handoff (`core/pipeline/`)
- [x] Connect CPU-accessible `InferenceInputFrame` to `DoubleBufferSlot<T>` for lock-free render → inference handoff (`core/pipeline/async_inference_worker.h/.cpp`)
- [x] Run dedicated inference worker thread (drops stale frames, always processes latest available frame)
- [x] Verify render thread **never** waits on inference (`tests/test_tracking.cpp` + TSan)

### 3.3 Tracker & Smoothing (`core/tracking/`)
- [x] Define tracker output contract per face (`FaceTrackOutput`, `TrackingResult`, 52 blendshapes, 468 landmarks, `head_pose` `Mat4f`) in `core/tracking/tracker_types.h`
- [x] Implement detect → track-by-ROI → re-detect on loss pipeline (`core/tracking/face_tracker.h/.cpp`)
- [x] Implement One Euro filter temporal smoothing (`core/tracking/one_euro_filter.h/.cpp`) for landmarks and head pose
- [x] Implement graceful face-loss hold/fade policy without NaN or jumps (`tests/test_tracking.cpp`)

### 3.4 Accuracy & Latency Measurement (`tests/`)
- [ ] Run tracker against fixed test video dataset (`tests/datasets/README.md`)
- [ ] Measure landmark jitter, loss rate, and inference latency (target ≤ 20 ms) against `docs/performance-targets.md`

---

## Exit Criteria (Gate to Step 4)

- [ ] Landmarks, head pose, and expressions published each frame on all 5 reference devices
- [ ] Render thread never blocks on inference (verified via frame timing logs)
- [ ] Inference latency ≤ 20 ms and jitter/loss rate within `docs/performance-targets.md` thresholds
