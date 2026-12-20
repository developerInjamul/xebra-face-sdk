# Step 4: Beauty v1 & POC Demo (Gate 1)

> **Timeline:** Month 3  
> **Gate After:** **Gate 1** (Go / No-Go before scaling to full runtime & SDKs)  
> **Status:** `NOT STARTED`  
> **Prerequisites:** [Step 03: Tracking](03-tracking.md) exit criteria passed  
> **Master Tracker:** [00-PROGRESS.md](../00-PROGRESS.md)

---

## Goal

Ship classical GPU beauty v1 (landmark skin mask, skin smoothing, mesh-warp facial reshape) and benchmark the POC demo across all 5 reference devices side-by-side against 1–2 competitor SDKs.

---

## Step-by-Step Checklist

### 4.1 Beauty Passes (`core/beauty/` & `gpu/shaders/`)
- [ ] Implement landmark-based skin mask generation (excluding eyes, eyebrows, lips, nostrils)
- [ ] Implement separable / bilateral GPU skin smoothing pass using skin mask
- [ ] Implement mesh-warp facial reshape pass (jawline, nose, eyes, cheeks) driven by `far_beauty_params_t`
- [ ] Wire `far_set_beauty()` thread-safe parameters into `core/render/` graph

### 4.2 POC Demo & Competitive Benchmark (`platform/android/demo/` & `docs/`)
- [ ] Add beauty sliders and toggle controls to `platform/android/demo/`
- [ ] Run 10-minute thermal soak test on all 5 reference Android devices
- [ ] Run side-by-side FPS, latency, thermal, and visual quality benchmark against selected competitor SDK(s)
- [ ] Publish benchmark report in `docs/benchmarks/step-4-poc-report.md`

---

## Exit Criteria & Gate 1 Review

- [ ] Render budget (≤ 24 ms @ 720p) and P95 latency (≤ 50 ms) met on **every** reference device
- [ ] 10-minute thermal soak test passes without throttling/crash
- [ ] **Gate 1:** 3 prospective customers have reviewed the demo and confirmed go-ahead
