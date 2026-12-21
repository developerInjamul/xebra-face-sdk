# Step 2: Android Render Skeleton

> **Timeline:** Months 1–2  
> **Status:** `IN PROGRESS`  
> **Prerequisites:** [Step 01: Foundation](01-foundation.md) all exit criteria passed  
> **Master Tracker:** [00-PROGRESS.md](../00-PROGRESS.md)

---

## Goal

Build the OpenGL ES 3.0 backend and Android CameraX preview pipeline so unmodified camera frames render at **30 FPS @ 720p on the lowest reference device with zero CPU readback**.

---

## Step-by-Step Checklist

### 2.1 OpenGL ES 3.0 Backend (`gpu/gles/`)
- [x] Implement `gpu/gles/` concrete `GpuDevice` (`gles_device.h/.cpp`: lazy init on first `far_engine_process()`, safe teardown on `far_engine_release_gpu()`)
- [x] Implement `GlesTexturePool` (`texture_pool.h/.cpp`) for intermediate render targets (no per-frame `glGenTextures` / `glDeleteTextures`)
- [x] Implement GPU timer queries (`GL_EXT_disjoint_timer_query`) exposed via `ReadGpuTimerNs()`
- [x] Add `gpu/shaders/` Pass 1 (`ingest.vert/.frag`: `samplerExternalOES` → standard `sampler2D` RGBA with `transform_matrix[16]` & orientation) and `passthrough.vert/.frag`

### 2.2 Render Graph Skeleton (`core/render/`)
- [x] Implement minimal render graph in `core/render/render_graph.h/.cpp` supporting Pass 1 (`Ingest`) and `Passthrough` output
- [x] Wire `far_engine_process()` to execute `Ingest` + `Passthrough` and return `far_texture_t` (verified via `tests/test_render_graph.cpp` & Android NDK `arm64-v8a` build)

### 2.3 Android JNI & CameraX Preview (`platform/android/`)
- [x] Create `platform/android/sdk/` JNI bridge (`far_jni.cpp`) and Kotlin wrapper (`FaceArEngine.kt`) binding `far.h` (`create`, `destroy`, `process`, `release_gpu`)
- [x] Set up CameraX `Preview` → `SurfaceTexture` external OES texture feed on the GL render thread (`MainActivity.kt`)
- [x] Create `platform/android/demo/` minimal preview app rendering unmodified camera frames
- [x] Wire `surfaceDestroyed` / EGL context loss to trigger `far_engine_release_gpu()` without leaks or crashes

---

## Exit Criteria (Gate to Step 3)

- [ ] Preview app renders unmodified CameraX feed on all 5 reference Android devices
- [ ] Sustained **30 FPS @ 720p** on the lowest reference device with **zero CPU readback**
- [ ] GPU timer queries report per-pass timings accurately
- [ ] `tools/check_core_isolation.py` still passes (no GL/EGL/JNI headers in `core/`)
