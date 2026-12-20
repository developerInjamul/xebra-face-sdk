# Decision 01: ML Inference Runtime

> **Status:** `LOCKED (Step 01)`  
> **Date:** 2026-12-20  
> **Owner:** Core / ML

## Decision

Use **LiteRT (TFLite)** as the primary inference runtime behind an engine-owned abstraction in `core/ml/` (`Model`, `InferenceSession`, `TensorView`). Keep **ONNX Runtime** as an evaluated secondary backend for Step 03/Step 12 proprietary models.

## Rationale

- MediaPipe POC models (Face Detector, Face Landmarker Mesh, Blendshapes) ship natively as `.tflite` with mature Android GPU/NNAPI/XNNPACK delegates and iOS CoreML/Metal delegates.
- Isolating inference behind `core/ml/` ensures neither `core/tracking/` nor `core/api/` couples to TFLite or ONNX headers, allowing runtime swaps without touching the C ABI.

## Exit / Verification

- [ ] `core/ml/` interface defined in Step 03 without leaking TFLite/ONNX headers.
- [ ] Benchmark LiteRT vs. ONNX Runtime on the 5 reference Android devices in Step 03.
