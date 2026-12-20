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

- **Active Step:** [Step 01: Foundation](steps/01-foundation.md#9-trackable-step-by-step-checklist) — **Code & Docs Complete** (only physical device provisioning + video clip capture + CI remote run remain)
- **Next 3 Concrete Actions:**
  1. `[ ]` **Ops:** Provision 5 physical Android devices (`docs/device-lab.md`) and capture 8 test video clips (`tests/datasets/README.md`).
  2. `[ ]` **CI:** Fix GitHub credentials and push `main` to trigger `.github/workflows/ci.yml` (Host + Sanitizers + Android 16 KB).
  3. `[ ]` **Step 02:** Begin [02-android-render.md](steps/02-android-render.md) (`gpu/gles/` + `core/render/` + Android CameraX JNI preview) once Step 01 exit criteria are signed off.

---

## 12-Step & 5-Gate Master Roadmap

| Step | Name | Timeline | Gate After | Status | Plan & Checklist |
|---|---|---|---|---|---|
| **01** | Foundation | Month 1 | — | `IN PROGRESS` | [01-foundation.md](steps/01-foundation.md) |
| **02** | Android Render Skeleton | Months 1–2 | — | `NOT STARTED` | [02-android-render.md](steps/02-android-render.md) |
| **03** | Tracking | Months 2–3 | — | `NOT STARTED` | [03-tracking.md](steps/03-tracking.md) |
| **04** | Beauty v1 & POC Demo | Month 3 | **Gate 1** | `NOT STARTED` | [04-beauty-poc-gate1.md](steps/04-beauty-poc-gate1.md) |
| **05** | Effect Runtime v1 | Months 4–5 | — | `NOT STARTED` | [05-effect-runtime.md](steps/05-effect-runtime.md) |
| **06** | Android SDK Beta | Months 5–6 | **Gate 2** | `NOT STARTED` | [06-android-beta-gate2.md](steps/06-android-beta-gate2.md) |
| **07** | iOS | Months 7–9 | — | `NOT STARTED` | [07-ios.md](steps/07-ios.md) |
| **08** | Flutter | Months 9–10 | **Gate 3** | `NOT STARTED` | [08-flutter-gate3.md](steps/08-flutter-gate3.md) |
| **09** | Commercial V1 | Months 11–12 | **Gate 4** | `NOT STARTED` | [09-commercial-v1-gate4.md](steps/09-commercial-v1-gate4.md) |
| **10** | Developer Platform | Months 13–15 | **Gate 5** | `NOT STARTED` | [10-dev-platform-gate5.md](steps/10-dev-platform-gate5.md) |
| **11** | Effect Studio | Months 16–18 | — | `NOT STARTED` | [11-effect-studio.md](steps/11-effect-studio.md) |
| **12** | Own Models | Months 19–24 | — | `NOT STARTED` | [12-own-models.md](steps/12-own-models.md) |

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
