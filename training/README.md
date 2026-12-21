# Proprietary Models Training & Replacement Pipeline (Step 12)

> **Goal:** Replace borrowed MediaPipe POC models with proprietary quantized models (skin/hair segmentation, landmark refinement) at equal or lower latency and better accuracy across Fitzpatrick I–VI, with **zero C ABI changes**.

## Workflow

1. **Dataset Balance & QA Audit:**
   ```bash
   python3 training/audit_dataset.py --manifest <dataset.json> --min-per-bucket 1000
   ```
2. **Train, Quantize & Export:** Export INT8/FP16 `.tflite` / `.onnx` models and register SHA-256 + proprietary license in `models/licenses/manifest.json` (`python3 tools/check_model_licenses.py`).
3. **A/B Evaluation Gate:**
   ```bash
   python3 training/ab_evaluate.py --self-test
   ```
4. **Drop-In Swap:** Load new model via `core/ml/InferenceSession` without modifying `core/api/far.h`.
