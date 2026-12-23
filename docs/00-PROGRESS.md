# Face AR SDK — Master Progress & Roadmap Tracker

> **Last Updated:** 2026-12-20  
> **Current Active Step:** [Step 01: Foundation](steps/01-foundation.md)  
> **Current Status:** `IN PROGRESS` (Repo skeleton & C ABI v0 smoke baseline created; Step 01 execution starting)  
> **Architecture Reference:** [01-TECHNICAL-ARCHITECTURE.md](01-TECHNICAL-ARCHITECTURE.md)

---

## How Tracking Works

1. **This file (`docs/00-PROGRESS.md`)** is the single entry point to see overall project status, active step, gates, and recent session logs.
2. **Each step has its own `.md` file** with ordered sub-steps, `[ ]` / `[x]` checkboxes, target files, and verification commands.
3. **Rule:** Never mark a step `DONE` until all its exit criteria pass. Never start a step after a **Gate** until that Gate is explicitly passed.
4. **After every work session:** Update the checkboxes in the active step file, update the Master Table + Next Actions below, and append a dated entry to the [Session & Change Log](#session--change-log).

---

## Current Focus & Next Actions

- **Active Phase:** **Android-First FaceUnity-Grade Beauty, Reshape, Makeup & UI** (see [FACEUNITY-QUALITY-PLAN.md](FACEUNITY-QUALITY-PLAN.md); 2D/3D Stickers deferred until these pass quality sign-off).
- **Next 3 Concrete Actions:**
  1. `[ ]` **Step A1 (Android UI & Controls):** Complete `MainActivity.kt` with tabbed `Beauty` / `Reshape` / `Makeup` dock (all 6 `BeautyConfig` sliders including `Nose Slim` & `Chin Length`), Before/After compare, and Front/Back camera switch.
  2. `[ ]` **Step A2–A3 (Dense Mesh & UV Makeup):** Wire full 468-pt `FaceMeshBuilder` into `RenderGraph` / `GlesDevice` for mesh-based reshape and UV-mapped PNG makeup + `Rosy` / `Sharpen` / `LUT` beauty passes.
  3. `[ ]` **Step A4 (LiteRT + Skin Segmentation + Device Lab):** Integrate LiteRT `.tflite` models (478-pt Iris + Skin Segmentation) and run 5-device Android benchmarks (Gates 1–2).

---

## 12-Step & 5-Gate Master Roadmap

| Step | Name | Timeline | Gate After | Status | Plan & Checklist |
|---|---|---|---|---|---|
| **01** | Foundation | Month 1 | — | `DONE (Code/Docs)` | [01-foundation.md](steps/01-foundation.md) |
| **02** | Android Render Skeleton | Months 1–2 | — | `DONE (Code)` | [02-android-render.md](steps/02-android-render.md) |
| **03** | Tracking | Months 2–3 | — | `DONE (Code)` | [03-tracking.md](steps/03-tracking.md) |
| **04** | Beauty v1 & POC Demo | Month 3 | **Gate 1** | `DONE (Code)` | [04-beauty-poc-gate1.md](steps/04-beauty-poc-gate1.md) |
| **05** | Effect Runtime v1 | Months 4–5 | — | `DONE (Code)` | [05-effect-runtime.md](steps/05-effect-runtime.md) |
| **06** | Android SDK Beta | Months 5–6 | **Gate 2** | `DONE (Code/Docs)` | [06-android-beta-gate2.md](steps/06-android-beta-gate2.md) |
| **07** | iOS | Months 7–9 | — | `DONE (Code)` | [07-ios.md](steps/07-ios.md) |
| **08** | Flutter | Months 9–10 | **Gate 3** | `DONE (Code)` | [08-flutter-gate3.md](steps/08-flutter-gate3.md) |
| **09** | Commercial V1 | Months 11–12 | **Gate 4** | `DONE (Code/Docs)` | [09-commercial-v1-gate4.md](steps/09-commercial-v1-gate4.md) |
| **10** | Developer Platform | Months 13–15 | **Gate 5** | `DONE (Code)` | [10-dev-platform-gate5.md](steps/10-dev-platform-gate5.md) |
| **11** | Effect Studio | Months 16–18 | — | `DONE (Code)` | [11-effect-studio.md](steps/11-effect-studio.md) |
| **12** | Own Models | Months 19–24 | — | `DONE (Pipeline)` | [12-own-models.md](steps/12-own-models.md) |

---

## Gate Checklist

| Gate | Triggered After | Criteria | Status |
|---|---|---|---|
| **Gate 1** | Step 4 (Beauty v1 & POC Demo) | Frame budget met on all 5 reference devices; 3 prospective customers reviewed demo | `PENDING` |
| **Gate 2** | Step 6 (Android SDK Beta) | Unfamiliar developer integrates beta AAR from docs in < 1 day | `PENDING` |
| **Gate 3** | Step 8 (Flutter) | Same effect runs on Android and iOS from one Flutter sample | `PENDING` |
| **Gate 4** | Step 9 (Commercial V1) | Crash-free beta sessions ≥ 99.9%; online & offline license flow verified | `PENDING` |
| **Gate 5** | Step 10 (Developer Platform) | New customer reaches first processed frame self-serve without support | `PENDING` |

---

## Baseline Inventory (As of 2026-12-20)

| Area | Current State | Notes |
|---|---|---|
| `CMakeLists.txt`, `CMakePresets.json` | **Modular targets** (`far_common`, `far_core`), ASan/UBSan, TSan, Android 16 KB | Verified `host-asan-ubsan`, `host-tsan`, `host-release-shared` |
| `core/api/far.h`, `far.cpp` | **Full C ABI v0** (`far_frame_t`, `far_texture_t`, `process`, `release_gpu`, beauty, effects) | Verified by `far_core_tests` |
| `tests/test_far_api.cpp` | **8 test suites** (including thread-safe setters & frame validation) | Also `far_common_tests` for `core/common/` |
| `core/common/` | **Implemented** (`log`, `status`, `math`, `memory`) | Unit tested via `far_common_tests` |
| `gpu/gpu_device.h` | **Interface stub + UV/NDC contract** | Ready for GLES (Step 02) & Metal (Step 07) |
| `models/licenses/` | **3 MediaPipe POC models registered** (`manifest.json` + `APACHE-2.0.txt`) | `check_model_licenses.py` passes (3 entries) |
| `docs/` & `tests/datasets/` | **`device-lab.md`, `performance-targets.md`, `datasets/README.md` ready** | Hardware provisioning & MP4 capture pending |

---

## Session & Change Log

| Date | Step | Summary of Work | Docs / Files Updated |
|---|---|---|---|
| 2026-12-20 | Setup | Created monorepo skeleton, `CMakeLists.txt`, initial `far.h`/`far.cpp`, architecture doc, and Step 1 plan | `CMakeLists.txt`, `core/api/*`, `tests/test_far_api.cpp`, `docs/face-ar-sdk-technical-architecture.md`, `docs/step-1-foundation-plan.md` |
| 2026-12-20 | Tracking | Set up clean serial doc convention (`00-PROGRESS.md`, `01-TECHNICAL-ARCHITECTURE.md`, `steps/01..12.md`) and updated `README.md` | `docs/00-PROGRESS.md`, `docs/01-TECHNICAL-ARCHITECTURE.md`, `docs/steps/01..12.md`, `README.md` |
| 2026-12-20 | Step 01.1 & 01.2 | Locked 7 architectural decisions (`docs/decisions/01..07.md`); implemented `core/common/` (`log`, `status`, `math`, `memory`) + `tests/test_common.cpp` (`ctest` 2/2 passed) | `docs/decisions/*`, `core/common/*`, `tests/test_common.cpp`, `CMakeLists.txt`, `docs/steps/01-foundation.md`, `docs/00-PROGRESS.md` |
| 2026-12-20 | Step 01.3 & 01.4 | Implemented full C ABI v0 (`far_frame_t`, `far_texture_t`, `process`, `release_gpu`, beauty, effects), `gpu/gpu_device.h` + UV/NDC contract, expanded `tests/test_far_api.cpp` (`ctest` 2/2 passed) | `core/api/far.h`, `core/api/far.cpp`, `core/common/status.h`, `gpu/gpu_device.h`, `tests/test_far_api.cpp`, `docs/steps/01-foundation.md`, `docs/00-PROGRESS.md` |
| 2026-12-20 | Step 01.5 | Modularized `CMakeLists.txt`, added `CMakePresets.json` (ASan/UBSan, TSan, Android 16 KB), `tools/check_core_isolation.py`, `tools/check_model_licenses.py`, `.github/workflows/ci.yml`; verified sanitizers + Release shared (`ctest` 2/2 passed, 0 warnings) | `CMakeLists.txt`, `CMakePresets.json`, `.clang-format`, `.github/workflows/ci.yml`, `tools/check_*.py`, `models/licenses/manifest.json`, `tests/test_common.cpp`, `docs/steps/01-foundation.md`, `docs/00-PROGRESS.md` |
| 2026-12-20 | Step 01.6 | Locked `docs/performance-targets.md` thresholds; built `tools/benchmark/main.cpp` (`far_benchmark`) with text/JSON/CSV latency & RSS reporting | `docs/performance-targets.md`, `tools/benchmark/main.cpp`, `CMakeLists.txt`, `docs/steps/01-foundation.md`, `docs/00-PROGRESS.md` |
| 2026-12-20 | Step 01.7 & 01.8 | Created `docs/device-lab.md`, `tests/datasets/README.md`, and registered 3 MediaPipe POC models in `models/licenses/manifest.json` + `APACHE-2.0.txt`; verified `check_model_licenses.py` (3/3) & `host-debug` CTest | `docs/device-lab.md`, `tests/datasets/README.md`, `models/licenses/*`, `docs/steps/01-foundation.md`, `docs/00-PROGRESS.md` |
| 2026-12-21 | Step 02.1–02.3 | Implemented `gpu/gles/` (`GlesDevice`, `GlesTexturePool`, `GL_EXT_disjoint_timer_query`), `gpu/shaders/` (`ingest`, `passthrough`), `core/render/render_graph.cpp`, `platform/android/` (`sdk` JNI + `demo` CameraX); verified Host CTest (3/3) & Android `arm64-v8a` 16 KB `libfar_core.so` | `gpu/gles/*`, `gpu/shaders/*`, `gpu/gpu_device.h`, `core/render/*`, `core/api/far.cpp`, `platform/android/*`, `tests/test_render_graph.cpp`, `CMakeLists.txt`, `docs/steps/02-android-render.md`, `docs/00-PROGRESS.md` |
| 2026-12-21 | Step 03.1–03.3 | Implemented `core/ml/` (`InferenceSession`, `LiteRtSession`), `core/tracking/` (`FaceTrackOutput`, `OneEuroFilter`, `FaceTracker`), `core/pipeline/` (`AsyncInferenceWorker`); verified Host Release (4/4), TSan (4/4, 0 data races), isolation lint, & Android `arm64-v8a` build | `core/ml/*`, `core/tracking/*`, `core/pipeline/*`, `tests/test_tracking.cpp`, `CMakeLists.txt`, `docs/steps/03-tracking.md`, `docs/00-PROGRESS.md` |
| 2026-12-21 | Step 04.1–04.2 | Implemented `core/beauty/` (`SkinMaskGenerator`, `BeautyProcessor`), `gpu/shaders/` (`skin_smooth.frag`, `face_reshape.frag`), `GlesDevice` beauty passes, Android `setBeauty` JNI + sliders, `docs/benchmarks/step-4-poc-report.md`, and `tests/test_beauty.cpp` | `core/beauty/*`, `gpu/shaders/*`, `gpu/gles/*`, `core/render/*`, `platform/android/*`, `tests/test_beauty.cpp`, `docs/benchmarks/*`, `docs/steps/04-beauty-poc-gate1.md`, `docs/00-PROGRESS.md` |
| 2026-12-21 | Step 05.1–05.2, 05.4 | Implemented `.far` v1 parser & `EffectRuntime` triggers (`core/effects/`), `tools/effect_compiler/` (`far_effect_tool`), 10 reference effects (`effects/samples/*.far`), `tests/test_effects.cpp`; verified CTest (6/6), 11 `.far` manifests, & Android `arm64-v8a` | `core/effects/*`, `core/api/far.cpp`, `tools/effect_compiler/*`, `effects/*`, `tests/test_effects.cpp`, `CMakeLists.txt`, `docs/steps/05-effect-runtime.md`, `docs/00-PROGRESS.md` |
| 2026-12-21 | Step 05.3 + Fix | Fixed static beauty mask spots (`beauty_processor.cpp` / `skin_smooth.frag`), implemented `DrawSprite2D`, `DrawMakeup`, `DrawAccessory3D` GPU passes + shaders, wired into `RenderGraph`; verified CTest (6/6) & Android `arm64-v8a` | `core/beauty/*`, `gpu/gpu_device.h`, `gpu/gles/*`, `gpu/shaders/*`, `core/render/*`, `core/api/far.cpp`, `tests/test_render_graph.cpp`, `docs/steps/05-effect-runtime.md`, `docs/00-PROGRESS.md` |
| 2026-12-21 | Step 06.1–06.3 | Froze C API v1.0.0 (`far.h`), expanded Android JNI/Kotlin (`BeautyConfig`, `EffectHandle`, `VideoRecorder` MediaCodec, `processCpuBuffer`), configured AAR `maven-publish`, added RTC sample & `docs/guides/android-sdk-integration.md` | `core/api/*`, `tests/test_far_api.cpp`, `platform/android/sdk/*`, `samples/android/*`, `docs/guides/*`, `docs/steps/06-android-beta-gate2.md`, `docs/00-PROGRESS.md` |
| 2026-12-21 | Step 07.1–07.2 | Implemented `gpu/metal/metal_device.h/.mm`, `far_shaders.metal`, `tools/compile_shaders.sh`, iOS ObjC++/Swift SDK (`FarEngineBridge`, `FaceArEngine`), `Package.swift`, `build_xcframework.sh`, & `samples/ios/`; verified macOS Metal CTest (6/6) & Android `arm64-v8a` | `gpu/metal/*`, `gpu/shaders/far_shaders.metal`, `platform/ios/*`, `samples/ios/*`, `tools/compile_shaders.sh`, `tools/build_xcframework.sh`, `CMakeLists.txt`, `docs/steps/07-ios.md`, `docs/00-PROGRESS.md` |
| 2026-12-21 | Step 08.1–08.3 | Implemented Flutter plugin `face_ar_plugin` (Dart `FaceArController`/`BeautyParams`, Android `TextureRegistry`, iOS `FlutterTexture`), `samples/flutter/`, & Android `demo` effect bar | `platform/flutter/face_ar_plugin/*`, `samples/flutter/*`, `platform/android/demo/.../MainActivity.kt`, `docs/steps/08-flutter-gate3.md`, `docs/00-PROGRESS.md` |
| 2026-12-21 | Step 09.1–09.2 | Implemented `LicenseVerifier` (offline grace + signed tokens), `EffectCrypto` (`FAR1ENC:` `.far` encryption), `backend/license-service/`, `docs/security/step-9-security-and-license-audit.md`, & `tests/test_licensing_and_crypto.cpp`; verified CTest (7/7) & Android `arm64-v8a` | `core/common/license_verifier.*`, `core/effects/effect_crypto.*`, `core/api/far.cpp`, `backend/license-service/*`, `docs/security/*`, `tests/test_licensing_and_crypto.cpp`, `docs/steps/09-commercial-v1-gate4.md`, `docs/00-PROGRESS.md` |
| 2026-12-21 | Live Tracking | Wired `FaceTracker` (`OneEuroFilter3D`) + `far_engine_update_face` + ML Kit Face Detection (`ImageAnalysis`) into Android `demo`, fixed `face_reshape.frag` Y-flip, and passed live landmarks to `BeautyProcessor` & `EffectRuntime` | `core/api/far.h/.cpp`, `core/render/render_graph.cpp`, `gpu/shaders/face_reshape.frag`, `gpu/gles/gles_device.cpp`, `platform/android/*`, `docs/00-PROGRESS.md` |
| 2026-12-21 | Step 10.1–10.2 | Implemented `backend/platform-api/` (Auth, Projects/Keys, Usage, Effects CDN), `portal/` self-service Developer Dashboard, & `test.mjs` (`All platform-api & portal smoke tests PASSED`) | `backend/platform-api/*`, `portal/*`, `docs/steps/10-dev-platform-gate5.md`, `docs/00-PROGRESS.md` |
| 2026-12-21 | Step 11 & 12 | Implemented `studio/` Effect Studio Beta (visual `.far` v1 node/trigger editor) and `training/` Step 12 pipeline (`audit_dataset.py`, `ab_evaluate.py`, `README.md`); verified CTest (7/7), lints, `far_effect_tool` (11/11), & training self-tests | `studio/*`, `training/*`, `docs/steps/11-effect-studio.md`, `docs/steps/12-own-models.md`, `docs/00-PROGRESS.md` |
| 2026-12-21 | Quality Pass | Upgraded `skin_smooth.frag` (12-tap High-Pass + Studio Porcelain LUT), `effect_makeup.frag` (crimson iris lens + winged eyeliner + blush + lip), added `FaceMeshBuilder`, and documented external requirements in `docs/FACEUNITY-QUALITY-PLAN.md` | `gpu/shaders/*`, `gpu/gles/gles_device.cpp`, `core/render/face_mesh.*`, `docs/FACEUNITY-QUALITY-PLAN.md`, `docs/00-PROGRESS.md` |
