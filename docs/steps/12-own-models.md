# Step 12: Own Proprietary Models

> **Timeline:** Months 19–24 (data collection & curation starts from Month 6)  
> **Status:** `NOT STARTED`  
> **Prerequisites:** [Step 11: Effect Studio](11-effect-studio.md) (and data pipeline running since Month 6)  
> **Master Tracker:** [00-PROGRESS.md](../00-PROGRESS.md)

---

## Goal

Replace borrowed POC models with proprietary models (skin & hair segmentation, landmark refinement, custom expressions) trained on diverse datasets, beating the replaced models in accuracy across all skin tones at equal or lower latency.

---

## Step-by-Step Checklist

### 12.1 Data & Training Pipeline (`training/`)
- [ ] Set up dataset curation, annotation QA, and Fitzpatrick I–VI balance audits
- [ ] Train & quantize proprietary skin/hair segmentation model
- [ ] Train & quantize proprietary landmark refinement / tracker model
- [ ] Export to target runtime format (LiteRT / ONNX Runtime) and register in `models/licenses/manifest.json`

### 12.2 A/B Evaluation & Swap-In (`core/ml/` & `tests/`)
- [ ] Benchmark each proprietary model vs. borrowed model on the fixed test video set across all skin tones, lighting, and occlusions
- [ ] Verify equal or lower latency on the lowest reference Android and iOS devices
- [ ] Swap models into shipping SDK behind `core/ml/` without changing `far.h`

---

## Exit Criteria

- [ ] Each proprietary model beats the model it replaces on the test set across all skin tones
- [ ] Latency is equal to or lower than the replaced model on all reference devices
- [ ] Shipping SDK updated with zero C ABI breaking changes
