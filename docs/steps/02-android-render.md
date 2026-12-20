# Step 2: Android Render Skeleton

> **Timeline:** Months 1–2  
> **Status:** `NOT STARTED`  
> **Prerequisites:** [Step 01: Foundation](01-foundation.md) all exit criteria passed  
> **Master Tracker:** [00-PROGRESS.md](../00-PROGRESS.md)

---

## Goal

Build the OpenGL ES 3.0 backend and Android CameraX preview pipeline so unmodified camera frames render at **30 FPS @ 720p on the lowest reference device with zero CPU readback**.

---

## Step-by-Step Checklist

### 2.1 OpenGL ES 3.0 Backend (`gpu/gles/`)
- [ ] Implement `gpu/gles/` concrete `GpuDevice` (lazy init on first `far_engine_process()`, safe teardown on `far_engine_release_gpu()`)
- [ ] Implement `TexturePool` for intermediate render targets (no per-frame `glGenTextures` / `glDeleteTextures`)
- [ ] Implement GPU timer queries (`GL_EXT_disjoint_timer_query`) exposed via `ReadGpuTimerNs()`
- [ ] Add `gpu/shaders/` Pass 1 (`Ingest` shader: `samplerExternalOES` → standard `sampler2D` RGBA with `transform_matrix[16]` & orientation)

### 2.2 Render Graph Skeleton (`core/render/`)
- [ ] Implement minimal render graph in `core/render/` supporting Pass 1 (`Ingest`) and Passthrough output
- [ ] Wire `far_engine_process()` to execute `Ingest` + Passthrough and return `far_texture_t`

### 2.3 Android JNI & CameraX Preview (`platform/android/`)
- [ ] Create `platform/android/sdk/` JNI bridge binding `far.h` (`create`, `destroy`, `process`, `release_gpu`)
- [ ] Set up CameraX `Preview` → `SurfaceTexture` external OES texture feed on the GL render thread
- [ ] Create `platform/android/demo/` minimal preview app rendering unmodified camera frames
- [ ] Verify `onSurfaceDestroyed` / EGL context loss triggers `far_engine_release_gpu()` without leaks or crashes

---

## Exit Criteria (Gate to Step 3)

- [ ] Preview app renders unmodified CameraX feed on all 5 reference Android devices
- [ ] Sustained **30 FPS @ 720p** on the lowest reference device with **zero CPU readback**
- [ ] GPU timer queries report per-pass timings accurately
- [ ] `tools/check_core_isolation.py` still passes (no GL/EGL/JNI headers in `core/`)
