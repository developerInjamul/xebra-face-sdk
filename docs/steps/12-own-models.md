# Step 12: Own Proprietary Models

> **Timeline:** Months 19–24 (data collection & curation starts from Month 6)  
> **Status:** `DONE (Pipeline)`  
> **Prerequisites:** [Step 11: Effect Studio](11-effect-studio.md) (and data pipeline running since Month 6)  
> **Master Tracker:** [00-PROGRESS.md](../00-PROGRESS.md)

---

## Goal

Replace borrowed POC models with proprietary models (skin & hair segmentation, landmark refinement, custom expressions) trained on diverse datasets, beating the replaced models in accuracy across all skin tones at equal or lower latency.

---

## Step-by-Step Checklist

### 12.1 Data & Training Pipeline (`training/`)
- [x] Set up dataset curation & Fitzpatrick I–VI balance audit script (`training/audit_dataset.py`)
- [x] Document training, quantization, and `models/licenses/manifest.json` registration (`training/README.md`)
- [ ] Train & quantize proprietary skin/hair segmentation and landmark refinement models on labeled dataset

### 12.2 A/B Evaluation & Swap-In (`core/ml/` & `tests/`)
- [x] Build A/B evaluation gate (`training/ab_evaluate.py`) checking accuracy across Fitzpatrick I–VI and latency
- [x] Verify `core/ml/InferenceSession` allows drop-in model swap without modifying `far.h`

---

## Exit Criteria

- [ ] Each proprietary model beats the model it replaces on the test set across all skin tones
- [ ] Latency is equal to or lower than the replaced model on all reference devices
- [ ] Shipping SDK updated with zero C ABI breaking changes
