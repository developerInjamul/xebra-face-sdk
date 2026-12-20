# Step 1: Foundation — A to Z Implementation Plan

> **Timeline:** Month 1 (Weeks 1–4)  
> **Source Architecture:** [01-TECHNICAL-ARCHITECTURE.md](../01-TECHNICAL-ARCHITECTURE.md)  
> **Master Tracker:** [00-PROGRESS.md](../00-PROGRESS.md)  
> **Goal:** Build a rock-solid C++17 core, ABI-safe C v0 boundary, cross-platform CI (host + Android `arm64-v8a` 16 KB page-aligned), core utilities, benchmark harness, 5 reference devices, test video dataset, and model license register—eliminating architectural rework in Steps 2–12.

---

## 1. Current Baseline vs. Step 1 Target

| Component | What Already Exists | What Step 1 Must Complete | Future Complexity Prevented |
|---|---|---|---|
| **Build (`CMakeLists.txt`)** | C++17, hidden visibility, `far_core`, `CTest` | Modular sub-targets, ASan/UBSan/TSan presets, Android NDK `arm64-v8a` + 16 KB page alignment, `c++_static` | STL conflicts in customer Android apps; Android 15+ 16 KB rejection |
| **C ABI (`core/api/far.h`, `far.cpp`)** | `far_version_t`, `far_config_t`, `far_engine_create/destroy`, `far_engine_get_last_error` | Full v0 surface (`far_frame_t`, `far_texture_t`, `far_beauty_params_t`, `far_effect_t`, `far_engine_process`, GPU lifecycle hooks, setters) | Breaking ABI changes in Steps 2, 5, 6, 7, and 8 |
| **Core Common (`core/common/`)** | Empty `.gitkeep` | Logging, `Status`/`Result<T>`, math (`Vec2f`–`Mat4f`), memory pool & double-buffer slot | Per-frame heap allocations, thread-unsafe logging, duplicated math |
| **GPU Interface (`gpu/`)** | Empty `.gitkeep` | Backend-agnostic `gpu_device.h` + coordinate/UV conventions + shader toolchain decision | Visual drift and rewrites when adding Metal in Step 7 |
| **Tests (`tests/`)** | `test_far_api.cpp` (6 smoke tests) | Full C ABI v0 + `core/common/` tests, sanitizer runs, isolation lint | Silent UB, data races, accidental GL/Android includes in `core/` |
| **Benchmarks & Devices** | None | Host benchmark CLI, `docs/performance-targets.md`, 5 Android devices, test video spec | Guessing FPS/latency budgets instead of measuring from Day 1 |
| **Model Licenses (`models/licenses/`)** | Empty `.gitkeep` | `manifest.json` + license texts + CI check script for all POC models | Shipping unverified/non-commercial models in Commercial V1 |

---

## 2. Critical Future Complexities Checked & Solved in Step 1

Before writing code, these 6 known architectural traps are explicitly designed out in Step 1:

| # | Potential Future Complexity | Where It Hits | How Step 1 Solves It Now |
|---|---|---|---|
| 1 | **EGL Context vs. UI Thread Mismatch** | Step 2 (Android), Step 6 (RTC) | `far_engine_create()` must **never** touch GPU/EGL. GPU resources initialize lazily on first `far_engine_process()` on the host's GL/Metal thread, with explicit `far_engine_release_gpu()` for `onSurfaceDestroyed` / context loss. |
| 2 | **Inference Thread Cannot Read Android `OES` Textures** | Step 3 (Tracking) | Design `far_frame_t` + `core/pipeline/` handoff so the **Ingest pass** converts OES/CVPixelBuffer → standard RGBA/luma, and only CPU/shared buffers are passed to the async inference slot. |
| 3 | **Camera Orientation, Mirroring & Transform Matrix** | Step 2 (CameraX), Step 7 (iOS) | Include `transform_matrix[16]`, `rotation_degrees`, and `is_mirrored` inside `far_frame_t` in v0 so front/back cameras and `SurfaceTexture.getTransformMatrix()` work without ABI changes. |
| 4 | **OpenGL ES vs. Metal Coordinate Drift** | Step 7 (iOS) | Lock a single canonical UV/NDC convention in `gpu/gpu_device.h` and isolate `samplerExternalOES` strictly to Pass 1 (`Ingest`); Passes 2–8 use standard `sampler2D` only. |
| 5 | **C++ STL & Symbol Collisions in Customer Apps** | Step 6 (AAR), Step 7 (XCFramework) | Keep `CMAKE_CXX_VISIBILITY_PRESET hidden`, export only `FAR_API` (`far_*`) symbols, use `c++_static` on Android, and verify exported symbols in CI. |
| 6 | **C API Naming Consistency** | Step 6 (API Freeze) | Existing `far.h` uses `far_status_t` / `FAR_STATUS_*` / `far_engine_t` / `far_config_t`. Keep this exact naming convention across all new v0 types (`far_frame_t`, `far_texture_t`, `far_beauty_params_t`, `far_effect_t`). |

---

## 3. First Two Weeks: Key Decisions to Lock

Document these 7 decisions in `docs/decisions/` during Weeks 1–2:

| # | Decision Area | Options | Step 1 Target Choice | Exit Deliverable |
|---|---|---|---|---|
| 1 | **Inference Runtime** | LiteRT (TFLite) only vs. LiteRT + ONNX Runtime | LiteRT behind `core/ml/` interface first; benchmark ONNX Runtime in Step 3 | `docs/decisions/01-inference-runtime.md` |
| 2 | **Shader Toolchain** | `glslang` + `SPIRV-Cross` vs. Slang | Author GLSL ES 3.00 in `gpu/shaders/`; verify tool license & CI build | `docs/decisions/02-shader-toolchain.md` |
| 3 | **Minimum OS Versions** | Android API 24/26+, iOS 15+ | Lock min API level supporting GLES 3.0 + CameraX + 16 KB alignment | `docs/decisions/03-min-os-versions.md` |
| 4 | **Max Faces & Resolution** | 1 face @ 720p vs. multi-face @ 1080p | `max_faces = 1` default, 720p working resolution cap for V1 | `far_config_default()` |
| 5 | **Head Pose Method** | Model matrix output vs. PnP from landmarks | Support both in tracker output contract; prefer model output if present | Tracker contract spec |
| 6 | **Effect Scripting** | Declarative `.far` triggers vs. embedded script | Declarative `.far` graph + trigger/state layer only (no native code) | Effect format spec |
| 7 | **Reference Competitor** | Commercial Face AR SDK for Step 4 benchmark | Pick 1–2 competitor SDKs for side-by-side FPS, thermal & beauty test | `docs/performance-targets.md` |

---

## 4. Technical Modules to Build in Step 1

### 4.1 Core Common Layer (`core/common/`)

> **Rule:** Zero platform headers (`jni.h`, `android/*`, `UIKit/*`, `Metal/*`, `GLES3/*`).

| File | Responsibility | Key Types / Functions |
|---|---|---|
| `core/common/log.h`, `log.cpp` | Thread-safe logging with pluggable sink | `far::LogLevel`, `far::SetLogSink()`, `FAR_LOG_INFO/WARN/ERROR/DEBUG` |
| `core/common/status.h` | Internal error propagation without exceptions | `far::Status`, `far::Result<T>`, mapping to `far_status_t` |
| `core/common/math.h` | Lightweight 2D/3D math for landmarks, pose & warps | `Vec2f`, `Vec3f`, `Vec4f`, `Mat4f`, `Rectf`, `Clamp`, `Lerp` |
| `core/common/memory.h` | Lock-free / wait-free handoff & buffer reuse | `DoubleBufferSlot<T>` (render ↔ inference), `RingBuffer<T, N>` |

### 4.2 Complete C ABI v0 (`core/api/far.h` & `core/api/far.cpp`)

| Category | Symbols to Add / Finalize | Notes |
|---|---|---|
| **Status Codes (`far_status_t`)** | Add `FAR_STATUS_LICENSE_ERROR`, `FAR_STATUS_GPU_ERROR`, `FAR_STATUS_MODEL_ERROR`, `FAR_STATUS_EFFECT_ERROR` | Keep existing `FAR_STATUS_OK`..`FAR_STATUS_INTERNAL_ERROR` values intact |
| **Config (`far_config_t`)** | Add `model_dir`, `license_token`, `quality_tier` (`far_quality_tier_t`: `AUTO`, `LOW`, `MEDIUM`, `HIGH`) | `struct_size` validated in `far_engine_create()` |
| **Frame & Texture** | `far_pixel_format_t` (`RGBA8888`, `BGRA8888`, `NV21`, `NV12`, `EXTERNAL_OES`), `far_frame_t`, `far_texture_t` | `far_frame_t` carries `struct_size`, `width`, `height`, `stride`, `timestamp_ns`, `rotation_degrees`, `is_mirrored`, `transform_matrix[16]`, CPU `data` or GPU `texture_id` / `native_handle` |
| **Processing & GPU Lifecycle** | `far_engine_process(engine, in_frame, out_texture)`, `far_engine_release_gpu(engine)` | Stubbed passthrough in Step 1; `release_gpu` handles Android EGL context loss safely |
| **Beauty & Effects** | `far_effect_t` (opaque), `far_beauty_params_t`, `far_effect_load()`, `far_effect_unload()`, `far_set_beauty()`, `far_set_effect_param()` | Parameter setters must be thread-safe (`std::mutex` / atomics) and take effect on next frame |

**Mandatory 7 C API Rules (Verified in `tests/test_far_api.cpp`):**

| Rule | Verification |
|---|---|
| 1. Versioned structs (`struct_size`) | Reject `0` or mismatched `struct_size` with `FAR_STATUS_INVALID_ARGUMENT` |
| 2. No C++ exceptions across boundary | Every `extern "C"` function wrapped in `try { ... } catch (...)` |
| 3. One GPU context owner | Document & assert thread affinity on `process` / `release_gpu` |
| 4. Borrowed input buffers | `far_frame_t` pointers only read during `far_engine_process()` |
| 5. Output texture lifetime | `far_texture_t` valid until next `far_engine_process()` or `destroy()` |
| 6. Thread-safe parameter setters | TSan test calling `far_set_beauty` / `far_set_effect_param` concurrently with `process` |
| 7. Graceful failure passthrough | Model/license failure returns error code and never crashes host app |

### 4.3 GPU Interface Stub (`gpu/gpu_device.h`)

| Interface / Concept | Purpose |
|---|---|
| `gpu::GpuDevice` | Abstract interface for `CreateTexture`, `DestroyTexture`, `AcquirePooledTexture`, `ReleasePooledTexture`, `BeginPass`, `EndPass`, `ReadGpuTimerNs` |
| `gpu::TextureDesc` | Width, height, format (`RGBA8`, `R8`, `Depth16`), usage flags |
| Coordinate Contract | Document canonical UV origin & NDC rules so `gpu/gles/` (Step 2) and `gpu/metal/` (Step 7) match 1:1 |

---

## 5. CI, Testing & Benchmark Harness

### 5.1 CI Pipeline (`.github/workflows/ci.yml`)

| Job | Target / Tools | Pass Criteria |
|---|---|---|
| **Host Build & Test** | Linux & macOS, CMake Debug + Release (`STATIC` & `SHARED`) | `ctest --output-on-failure` 100% pass, zero compiler warnings (`-Wall -Wextra -Wpedantic`) |
| **Sanitizers** | ASan + UBSan + TSan on host test suite | Zero memory leaks, UB, or data races |
| **Android Cross-Build** | Android NDK (r27+), `arm64-v8a`, `c++_static`, `-Wl,-z,max-page-size=16384` | Builds cleanly; `llvm-readelf` confirms 16 KB ELF alignment & only `far_*` symbols exported |
| **Core Isolation Lint** | `tools/check_core_isolation.py` | Zero `#include` of `<jni.h>`, `<android/`, `<GLES`, `<EGL/`, `<Metal/`, `<UIKit/`, `<CoreVideo/` in `core/` |
| **Model License Lint** | `tools/check_model_licenses.py` | Every model file in `models/` has a valid entry + license file in `models/licenses/manifest.json` |
| **Code Quality** | `clang-format --dry-run` | Zero formatting diffs |

### 5.2 Performance Thresholds (`docs/performance-targets.md`)

| Metric | Target (Lowest Reference Device) | Notes |
|---|---|---|
| **Render Budget (Total)** | ≤ 24 ms @ 720p (30 FPS = 33.3 ms) | Leaves ~9 ms for driver & host app |
| **Inference Budget** | ≤ 20 ms | Runs async; never blocks render thread |
| **End-to-End P95 Latency** | ≤ 50 ms | Camera capture to displayed frame |
| **Landmark Error & Jitter** | Define exact % of inter-ocular distance | Measured on fixed test video set in Step 3 |
| **Memory & Binary Size** | Define max RSS & `.so` / AAR ceiling | Verified by benchmark harness & CI |
| **10-Min Soak Test** | Max temp rise & < X% frame drops | Run on all 5 reference devices |
| **Crash-Free Sessions** | ≥ 99.9% | Beta release gate |

### 5.3 Benchmark Harness & Test Videos

| Artifact | Location | Purpose |
|---|---|---|
| **Host Benchmark CLI** | `tools/benchmark/` | Feeds synthetic/video frames to `far_engine_process`, outputs p50/p95/p99 latency & memory JSON/CSV |
| **Test Video Spec** | `tests/datasets/README.md` | Checksums & metadata for fixed clips covering Fitzpatrick I–VI skin tones, lighting, extreme poses, fast motion, and occlusions (glasses/hands/hair) |

---

## 6. Reference Devices & Model License Register

### 6.1 Five Reference Android Devices (`docs/device-lab.md`)

| Tier | Qty | GPU Coverage | Purpose |
|---|---|---|---|
| **Low-end Android** | 2 | Mali / PowerVR (or low-tier Adreno) | Sets 30 FPS @ 720p floor & thermal soak baseline |
| **Mid-range Android** | 2 | Adreno / Mali | Represents majority customer user base |
| **Flagship Android** | 1 | Latest Adreno / Mali | High-tier quality & 60 FPS headroom |

### 6.2 POC Model License Audit (`models/licenses/manifest.json`)

| Model | Source | Required Fields in `manifest.json` |
|---|---|---|
| Face Detector (`blaze_face_short_range` / `face_detection_short_range.tflite`) | MediaPipe | `name`, `version`, `sha256`, `source_url`, `license_type`, `license_text_file`, `redistribution_status`, `notes` |
| Face Landmarker Mesh (`face_landmark*.tflite`) | MediaPipe | Same as above |
| Blendshapes (`face_blendshapes.tflite`) | MediaPipe | Same as above |

---

## 7. Step 1 Execution Order (Week-by-Week)

| Week | Focus | Concrete Deliverables |
|---|---|---|
| **Week 1** | Decisions, Common & C ABI | Lock 7 decisions in `docs/decisions/`; implement `core/common/` + unit tests; finalize `core/api/far.h` & `far.cpp` v0 |
| **Week 2** | GPU Stub, CMake & CI | Add `gpu/gpu_device.h`; modularize `CMakeLists.txt`; set up GitHub Actions (Host + Sanitizers + Android `arm64-v8a` 16 KB + Isolation & License lints) |
| **Week 3** | Benchmarks & Test Harness | Build `tools/benchmark/`; write `docs/performance-targets.md`; expand `tests/` (including TSan concurrency test) |
| **Week 4** | Devices, Videos & Licenses | Provision & document 5 Android devices (`docs/device-lab.md`); curate test video spec (`tests/datasets/README.md`); complete `models/licenses/manifest.json` |

---

## 8. Step 1 Exit Criteria (Gate to Step 2)

| # | Exit Criterion | Verified By |
|---|---|---|
| 1 | 7 key architectural decisions documented | `docs/decisions/*.md` |
| 2 | `core/common/` + C ABI v0 implemented & all 7 ABI rules tested | `ctest` (Debug, Release, ASan, UBSan, TSan) |
| 3 | CI builds `far_core` for Host and Android `arm64-v8a` (16 KB aligned, hidden symbols) | Green GitHub Actions CI |
| 4 | `core/` contains zero platform/GL/Metal headers | `tools/check_core_isolation.py` in CI |
| 5 | Benchmark harness runs on host & thresholds locked | `tools/benchmark/` + `docs/performance-targets.md` |
| 6 | 5 reference Android devices & test video dataset ready | `docs/device-lab.md` + `tests/datasets/README.md` |
| 7 | Every POC model's license audited & recorded | `models/licenses/manifest.json` + `tools/check_model_licenses.py` |

---

## 9. Trackable Step-by-Step Checklist

Work through these sub-steps in order. Mark `[x]` only after running the verification for that sub-step, and mirror major milestones in [00-PROGRESS.md](../00-PROGRESS.md).

### 1.1 Lock Key Decisions (Week 1)
- [x] Create `docs/decisions/01-inference-runtime.md` (LiteRT primary; ONNX Runtime benchmark plan)
- [x] Create `docs/decisions/02-shader-toolchain.md` (`glslang` + `SPIRV-Cross` vs. Slang; license + CI check)
- [x] Create `docs/decisions/03-min-os-versions.md` (Android API level + iOS 15+ baseline)
- [x] Document `max_faces = 1` and 720p working resolution cap in `far_config_default()` (`docs/decisions/04-faces-and-resolution.md`)
- [x] Document tracker output contract (model head pose matrix + PnP fallback) (`docs/decisions/05-tracker-output-contract.md`)
- [x] Document declarative `.far` graph + trigger/state layer decision (no embedded native code) (`docs/decisions/06-effect-scripting.md`)
- [x] Select 1–2 reference competitor SDKs (`docs/decisions/07-reference-competitor.md`)

### 1.2 Core Common Layer (Week 1)
- [x] Implement `core/common/log.h` and `core/common/log.cpp` (thread-safe, pluggable `SetLogSink`)
- [x] Implement `core/common/status.h` (`far::Status`, `far::Result<T>`, `far_status_t` mapping)
- [x] Implement `core/common/math.h` (`Vec2f`, `Vec3f`, `Vec4f`, `Mat4f`, `Rectf`, `Clamp`, `Lerp`)
- [x] Implement `core/common/memory.h` (`DoubleBufferSlot<T>`, `RingBuffer<T, N>`)
- [x] Add unit tests in `tests/test_common.cpp` and verify with `ctest --output-on-failure`

### 1.3 Complete C ABI v0 (Week 1)
- [x] Extend `far_status_t` (`LICENSE_ERROR`, `GPU_ERROR`, `MODEL_ERROR`, `EFFECT_ERROR`)
- [x] Extend `far_config_t` (`model_dir`, `license_token`, `quality_tier`)
- [x] Add `far_pixel_format_t`, `far_frame_t` (with `transform_matrix[16]`, `rotation_degrees`, `is_mirrored`), and `far_texture_t`
- [x] Add `far_engine_process()` (passthrough stub) and `far_engine_release_gpu()`
- [x] Add `far_effect_t`, `far_beauty_params_t`, `far_effect_load/unload`, `far_set_beauty`, `far_set_effect_param`
- [x] Expand `tests/test_far_api.cpp` to verify all 7 C API rules (including TSan concurrency)

### 1.4 GPU Interface Stub (Week 2)
- [x] Create `gpu/gpu_device.h` (`GpuDevice`, `TextureDesc`, pooled textures, pass lifecycle, `ReadGpuTimerNs`)
- [x] Document canonical UV origin & NDC rules in `gpu/gpu_device.h`

### 1.5 Modular CMake & CI Pipeline (Week 2)
- [x] Modularize `CMakeLists.txt` sub-targets (`far_common`, `far_core`) + ASan/UBSan/TSan presets (`CMakePresets.json`)
- [x] Add Android NDK `arm64-v8a` toolchain config with `c++_static` and `-Wl,-z,max-page-size=16384`
- [x] Add `tools/check_core_isolation.py` (forbids platform/GL/Metal headers in `core/`)
- [x] Add `tools/check_model_licenses.py` (validates `models/licenses/manifest.json`)
- [x] Add `.github/workflows/ci.yml` (Host Debug/Release, Sanitizers, Android 16 KB + `llvm-readelf`, Isolation & License lints, `clang-format`)

### 1.6 Benchmark Harness & Performance Targets (Week 3)
- [x] Create `docs/performance-targets.md` (render ≤ 24 ms @ 720p, inference ≤ 20 ms, P95 ≤ 50 ms, soak & size ceilings)
- [x] Implement `tools/benchmark/` CLI (`far_benchmark`, synthetic frame feeder outputting p50/p95/p99 latency & RSS JSON/CSV)

### 1.7 Reference Devices & Test Video Dataset (Week 4)
- [x] Document 5 Android reference device slots (2 low-end, 2 mid-range, 1 flagship) in `docs/device-lab.md` *(physical hardware provisioning tracked inside `docs/device-lab.md`)*
- [x] Define fixed test video clip spec (Fitzpatrick I–VI, lighting, extreme poses, fast motion, occlusions) in `tests/datasets/README.md` *(raw MP4 capture & SHA-256 checksums pending)*

### 1.8 POC Model License Audit (Week 4)
- [x] Populate `models/licenses/manifest.json` + `APACHE-2.0.txt` for Face Detector, Face Landmarker Mesh, and Blendshapes *(populate `sha256` when `.tflite` binaries are added)*
- [x] Verify `python3 tools/check_model_licenses.py` passes cleanly
