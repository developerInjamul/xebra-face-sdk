# Step 4: Beauty v1 & POC Demo (Gate 1)

> **Timeline:** Month 3  
> **Gate After:** **Gate 1** (Go / No-Go before scaling to full runtime & SDKs)  
> **Status:** `IN PROGRESS`  
> **Prerequisites:** [Step 03: Tracking](03-tracking.md) exit criteria passed  
> **Master Tracker:** [00-PROGRESS.md](../00-PROGRESS.md)

---

## Goal

Ship classical GPU beauty v1 (landmark skin mask, skin smoothing, mesh-warp facial reshape) and benchmark the POC demo across all 5 reference devices side-by-side against 1–2 competitor SDKs.

---

## Step-by-Step Checklist

### 4.1 Beauty Passes (`core/beauty/` & `gpu/shaders/`)
- [x] Implement landmark-based skin mask generation (`core/beauty/skin_mask.h/.cpp` — excluding eyes, eyebrows, lips, nostrils)
- [x] Implement bilateral GPU skin smoothing pass (`gpu/shaders/skin_smooth.frag` + `DrawBeautySmooth` in `GlesDevice`)
- [x] Implement mesh-warp facial reshape pass (`gpu/shaders/face_reshape.frag` + `DrawFaceReshape` driven by `far_beauty_params_t`)
- [x] Wire `far_set_beauty()` thread-safe parameters into `core/render/render_graph.cpp` (`BeautyProcessor`)

### 4.2 POC Demo & Competitive Benchmark (`platform/android/demo/` & `docs/`)
- [x] Add beauty sliders and `setBeauty()` JNI/Kotlin controls to `platform/android/sdk/` & `platform/android/demo/`
- [ ] Run 10-minute thermal soak test on all 5 reference Android devices
- [ ] Run side-by-side FPS, latency, thermal, and visual quality benchmark against selected competitor SDK(s)
- [x] Create benchmark report template in `docs/benchmarks/step-4-poc-report.md` *(awaiting 5-device measurements)*

---

## Exit Criteria & Gate 1 Review

- [ ] Render budget (≤ 24 ms @ 720p) and P95 latency (≤ 50 ms) met on **every** reference device
- [ ] 10-minute thermal soak test passes without throttling/crash
- [ ] **Gate 1:** 3 prospective customers have reviewed the demo and confirmed go-ahead
