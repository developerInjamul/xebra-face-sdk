# FaceUnity-Level Visual Quality & Android-First Plan

> **Goal:** Upgrade our Android SDK & Demo from POC shaders (geometric ellipse skin mask + 5-point UV warp + procedural math makeup) to commercial **FaceUnity-grade** output (pixel-accurate skin smoothing, dense mesh reshape, UV-mapped realistic makeup, and complete Android UI).
> **Scope Priority:** Complete **Android UI + Skin Smooth + Reshape + Beauty + Makeup** first. **2D/3D Stickers** are deferred until beauty/reshape/makeup reach FaceUnity parity.
> **Beauty Tool Spec & Checklist:** See [BEAUTY-TOOLS-REFERENCE.md](BEAUTY-TOOLS-REFERENCE.md).

---

## Part A: Current Status (Code-Verified)

- [x] **1. High-Pass Skin Smoothing + Porcelain Tone Curve (`gpu/shaders/skin_smooth.frag`)**
  - 13-tap edge-preserving vertical/horizontal blur + frequency-separation detail restoration + shadow-locked whiten + de-haze black anchor.
  - *Gap:* Currently uses a geometric ellipse mask (`core/beauty/skin_mask.cpp`) instead of a semantic skin/hair segmentation mask.
- [x] **2. Basic 5-Point Face Reshape (`gpu/shaders/face_reshape.frag`)**
  - Supports `face_slim`, `eye_enlarge`, `nose_slim`, `chin_length` using 5 landmarks (`face_center`, `left_eye`, `right_eye`, `nose_tip`, `chin`).
  - *Gap:* Background near cheeks can warp slightly; lacks dense 468-point mesh deformation (`FaceMeshBuilder` is not yet wired into `RenderGraph` / `GlesDevice`).
- [x] **3. Procedural Makeup Shader (`gpu/shaders/effect_makeup.frag`)**
  - Draws procedural cupid's-bow lipstick, rose cheek blush, crimson iris lens, and winged eyeliner.
  - *Gap:* Purely mathematical ellipses/circles; does not use UV-mapped `FaceMesh` or transparent PNG textures.
- [ ] **4. Android Demo UI & Camera Controls (`platform/android/demo/.../MainActivity.kt`)**
  - *Gap:* Only 4 beauty sliders (`Smooth`, `Slim`, `Eyes`, `Whiten`) are exposed (`Nose Slim` & `Chin Length` missing); no Before/After compare button, no Front/Back camera toggle, no Makeup sub-controls (lip color / blush / eyeliner / lens).
- [ ] **5. Full LiteRT (`FAR_HAS_LITERT`) Inference Wiring (`core/ml/litert_session.cpp`)**
  - `LiteRtSession` is currently a stub; Android demo relies on ML Kit Face Mesh (`16.0.0-beta1`) which lacks 478-point iris tracking and 3D yaw/pitch pose (`headYawDeg` hardcoded to `0f`).

---

## Part B: Step-by-Step Android-First Execution Plan

1. **Step A1 — Android Demo UI & Camera Controls (`MainActivity.kt`):**
   - Expose all 6 `BeautyConfig` parameters (`Skin Smooth`, `Whiten`, `Face Slim`, `Eye Enlarge`, `Nose Slim`, `Chin Length`) in a FaceUnity-style tabbed dock (`Beauty` | `Reshape` | `Makeup`).
   - Add **Before/After** hold-to-compare button and **Front/Back Camera** switch (with proper mirroring).
   - Add **Makeup** intensity/color controls (`Lipstick`, `Blush`, `Eye/Lens`).
2. **Step A2 — Dense 468-Point Canonical Face Mesh (`core/render/face_mesh.cpp`, `gpu/gles/gles_device.cpp`):**
   - Populate full MediaPipe 468-vertex canonical triangle indices and wire `FaceMeshBuilder` into `RenderGraph` & `GlesDevice` so Reshape & Makeup operate on a face-locked mesh (zero background distortion).
3. **Step A3 — UV-Mapped Texture Makeup & Beauty Sub-Features:**
   - Support UV-mapped PNG makeup textures (eyelashes, eyeshadow, blush, lip, iris) in `effect_makeup.frag` + `GlesDevice`.
   - Add `Rosy/Warmth`, `Sharpen/Clarity`, `Bright Eyes`, and `3D Color LUT` support to `BeautyConfig` & `skin_smooth.frag`.
4. **Step A4 — LiteRT 478-Point Iris + Skin Segmentation (Native ML):**
   - Wire `LiteRtSession` (`FAR_HAS_LITERT=ON`) with BlazeFace, 468-landmark, 478-iris, and skin/hair segmentation `.tflite` models for zero-lag tracking and pixel-accurate skin masking.
5. **Step A5 — Stickers & 3D Accessories (Deferred):**
   - Resume 2D sprite & 3D `.glb` stickers after Steps A1–A4 pass visual & FPS sign-off.

---

## Part C: What Requires External Files / User Action

| Item | Why Needed | How to Provide / Complete |
|---|---|---|
| **1. MediaPipe / Custom `.tflite` Models + LiteRT SDK** | Sandbox has no internet to download binaries; ML Kit lacks iris & skin segmentation | Place `face_detection_short_range.tflite`, `face_landmark.tflite`, `iris_landmark.tflite`, and a skin-segmentation `.tflite` in `models/poc/` + LiteRT C libs in `third_party/litert/`, then build with `-DFAR_HAS_LITERT=ON` |
| **2. Artist UV-Mapped PNG Makeup Assets** | Procedural math cannot match painted eyelashes, eyeshadow gradients, or natural lip gloss | Export 512×512 transparent UV PNGs (aligned to MediaPipe canonical face UV) into `effects/assets/` (or start with generated starter atlas PNGs) |
| **3. Physical Android Test Device(s)** | Visual quality (skin tone, pore retention, warp smoothness) & thermal/FPS can only be judged on real camera hardware | Connect an Android `arm64-v8a` device via USB (`adb`) to install `:demo` and verify Gates 1–2 |
| **4. Step 12 Model Training Run (Later)** | Proprietary commercial models replacing Apache-2.0 POC models | Train quantized segmentation/landmark models on Fitzpatrick I–VI dataset using `training/audit_dataset.py` & `training/ab_evaluate.py` |
