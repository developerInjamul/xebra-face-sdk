# Step 3: Face Tracking & Async Inference

> **Timeline:** Months 2–3  
> **Status:** `NOT STARTED`  
> **Prerequisites:** [Step 02: Android Render Skeleton](02-android-render.md) exit criteria passed  
> **Master Tracker:** [00-PROGRESS.md](../00-PROGRESS.md)

---

## Goal

Run LiteRT (TFLite) face detection, landmarking, and blendshapes asynchronously off the render thread, publishing smoothed landmarks, 6-DoF head pose, and expressions every frame without ever blocking rendering.

---

## Step-by-Step Checklist

### 3.1 ML Inference Abstraction (`core/ml/`)
- [ ] Define engine-owned inference interface (`Model`, `InferenceSession`, `TensorView`) in `core/ml/`
- [ ] Implement LiteRT (TFLite) runner backend with GPU/NPU/CPU delegate fallback
- [ ] Benchmark ONNX Runtime vs. LiteRT on reference devices if needed and record result in `docs/decisions/01-inference-runtime.md`

### 3.2 Async Pipeline & Handoff (`core/pipeline/`)
- [ ] Connect `Ingest` downscaled luma/RGB buffer to `DoubleBufferSlot<T>` for lock-free render → inference handoff
- [ ] Run dedicated inference worker thread (drops stale frames, always processes latest available frame)
- [ ] Verify render thread **never** waits on inference

### 3.3 Tracker & Smoothing (`core/tracking/`)
- [ ] Define tracker output contract per face (`face_id`, `bbox`, 468/478 landmarks, `head_pose` 6-DoF, `blendshapes`, `confidence`)
- [ ] Implement detect → track-by-ROI → re-detect on loss pipeline using MediaPipe POC models
- [ ] Implement One Euro filter temporal smoothing for landmarks and head pose
- [ ] Implement graceful face-loss handling (fade/hold policy without NaN or jumps)

### 3.4 Accuracy & Latency Measurement (`tests/`)
- [ ] Run tracker against fixed test video dataset (`tests/datasets/README.md`)
- [ ] Measure landmark jitter, loss rate, and inference latency (target ≤ 20 ms) against `docs/performance-targets.md`

---

## Exit Criteria (Gate to Step 4)

- [ ] Landmarks, head pose, and expressions published each frame on all 5 reference devices
- [ ] Render thread never blocks on inference (verified via frame timing logs)
- [ ] Inference latency ≤ 20 ms and jitter/loss rate within `docs/performance-targets.md` thresholds
