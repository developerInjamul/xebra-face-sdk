# Commercial Face AR SDK

Cross-platform C++17 Face AR engine foundation with a stable C ABI boundary, designed to power Android (Kotlin + JNI + OpenGL ES 3.0), iOS (Swift + Objective-C++ + Metal), and Flutter (Dart FFI) applications.

## Repository Structure

| Directory | Purpose |
| --- | --- |
| `core/api` | Public C ABI (`far.h`) and exception-safe C++17 facade (`far.cpp`) |
| `core/common` | Shared utilities, math types, logging, error handling, memory helpers |
| `core/pipeline` | Frame scheduling, multi-stage execution graph, synchronization |
| `core/tracking` | Face detection, landmark tracking, temporal smoothing |
| `core/ml` | AI inference abstraction (LiteRT evaluation target) and model runners |
| `core/render` | Platform-independent render graph and scene/pass definitions |
| `core/beauty` | Face beauty, skin smoothing, and facial reshape algorithms |
| `core/effects` | AR filters, masks, stickers, and 3D/2D effect compositing |
| `gpu/gles` | OpenGL ES 3.0 backend implementation (Android) |
| `gpu/metal` | Metal backend implementation (iOS / macOS) |
| `gpu/shaders` | Shared and backend-specific shader sources |
| `platform/android/sdk` | Android AAR library (Kotlin + JNI bridge) |
| `platform/android/demo` | Android sample application |
| `platform/ios/sdk` | iOS framework (Swift + Objective-C++ bridge) |
| `platform/ios/demo` | iOS sample application |
| `platform/flutter/face_ar_plugin` | Flutter plugin (Dart + FFI / platform channels) |
| `models/licenses` | Third-party model attribution and license records |
| `tests` | C++17 unit and integration tests |
| `tools` | Build, formatting, packaging, and benchmark scripts |
| `docs` | Architecture and design documentation |

## Prerequisites (macOS)

- CMake 3.16+
- Clang / Xcode Command Line Tools (C++17 support)

## Build C++ Core (macOS)

Use an out-of-source `build/` directory:

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
```

To build `far_core` as a shared library (`.dylib` on macOS):

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DBUILD_SHARED_LIBS=ON
cmake --build build --parallel
```

## Run Tests

```bash
ctest --test-dir build --output-on-failure
```

Or run the test binary directly:

```bash
./build/far_core_tests
```

## Documentation & Progress Tracking

| Document | Purpose |
| --- | --- |
| [docs/00-PROGRESS.md](docs/00-PROGRESS.md) | **Master tracker** — current active step, 12-step & 5-gate status, next actions, and session log |
| [docs/01-TECHNICAL-ARCHITECTURE.md](docs/01-TECHNICAL-ARCHITECTURE.md) | Full technical architecture, C API design, threading, rendering, and 24-month roadmap |
| [docs/steps/01-foundation.md](docs/steps/01-foundation.md) | **Step 01 (Active)** — Foundation A-to-Z plan and trackable checklist |
| [docs/steps/](docs/steps/) | All 12 step-by-step plans in serial order (`01-foundation.md` → `12-own-models.md`) |
