# FaceUnity-Level Visual Quality Upgrade Plan

> **Goal:** Upgrade our SDK from POC shaders (6 ML Kit points + 8-tap blur) to commercial **FaceUnity-grade** output (porcelain crisp skin, zero haze, sharp eyes/lashes, colored iris lenses, natural makeup, and real 3D accessories).

---

## Part A: Implemented in Code (Done)

- [x] **1. Pro High-Pass Skin Smoothing (`gpu/shaders/skin_smooth.frag`, `gpu/gles/gles_device.cpp`)**
  - Upgraded from hazy 8-tap blur to **12-tap Edge-Preserving Surface Blur + High-Pass Detail Restoration** so skin smooths cleanly while eyes, eyebrows, beard, hair, and pores stay sharp.
- [x] **2. Studio Porcelain LUT Tone Curve (`gpu/shaders/skin_smooth.frag`)**
  - Added S-curve contrast + warm-rose highlight lift inside the smooth face-oval mask.
- [x] **3. Crimson Iris Contact Lens & Winged Eyeliner (`gpu/shaders/effect_makeup.frag`, `gpu/gles/gles_device.cpp`)**
  - Added crimson iris contact lens (limbal border + pupil cutout + catchlight), winged upper eyeliner, rose cheek blush, and cupid's-bow lip tint.
- [x] **4. Canonical Face Mesh Builder (`core/render/face_mesh.h/.cpp`)**
  - Added `FaceMeshBuilder` for indexed UV-mapped PNG makeup & depth-occlusion rendering.
- [ ] **5. Full LiteRT (`FAR_HAS_LITERT`) Inference Wiring (`core/ml/litert_session.cpp`)**
  - Ready to wire BlazeFace + 468-landmark + Iris tensor pre/post-processing as soon as LiteRT C headers/libs and `.tflite` binaries are placed locally.

---

## Part B: What Requires External Files / Hardware / Team Action

| Item | Why Needed | How to Complete |
|---|---|---|
| **1. MediaPipe `.tflite` Models + LiteRT SDK** | Sandbox has no internet to download binaries | Place `face_detection_short_range.tflite`, `face_landmark.tflite`, `iris_landmark.tflite` in `models/poc/` & LiteRT C libs in `third_party/litert/`, then build with `-DFAR_HAS_LITERT=ON` |
| **2. Artist PNG Makeup & 3D `.glb` Assets** | Procedural math cannot replace painted eyelashes, crowns, or 3D glasses | Export 512×512 transparent UV PNGs (eyelashes, blush, stickers) & `.glb` meshes from Blender/designer into `effects/assets/` |
| **3. 5-Device Hardware Lab & Gates 1–5** | Real thermal/FPS/customer validation | Run 10-min thermal soak on 5 Android devices + 2 iPhones and record results in `docs/benchmarks/step-4-poc-report.md` |
| **4. Step 12 Model Training Run** | Proprietary model replacement | Train quantized segmentation/landmark models on labeled Fitzpatrick I–VI dataset using `training/audit_dataset.py` & `training/ab_evaluate.py` |
