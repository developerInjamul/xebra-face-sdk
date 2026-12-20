# Face AR SDK: Technical Architecture and Build Plan

> **Date:** Dec 19, 2026  
> **Summary:** Build one C++ core behind a stable C API, prove it on Android in a three-month proof of concept, and add iOS, Flutter, the developer platform, and Effect Studio only as each gate passes.

---

## System Overview

The whole SDK is one portable core behind one stable C API, with thin platform layers above it and GPU backends below it (4 tiers, 1 stable boundary).

The C API is the one stable boundary under the platform SDKs, so the core, renderer, and models can change without breaking customer apps. Face data stays on the device; only the license token reaches the backend.

---

## Key Decisions

These choices fix the shape of the system; changing any of them later costs months, so settle them in the first two weeks.

| Area | Decision | Reason |
|---|---|---|
| **Core language** | C++17 with a plain C API as the only public boundary | JNI, Swift, and Dart FFI all bind to C reliably; C++ classes and `std::string` break across compilers and STL versions |
| **Camera** | Owned by the platform layer, not the core | The core takes frames or GPU textures in and returns a texture, so customers can feed their own camera or RTC pipeline |
| **Threading** | Render thread runs at camera rate; inference runs asynchronously on the latest frame | Inference never blocks rendering; effects use the newest landmarks with a one-frame lag |
| **Inference runtime** | LiteRT (TFLite) behind an engine-owned interface; ONNX Runtime evaluated for your own models | MediaPipe models ship as TFLite and have mature GPU delegates; benchmark both on your devices before locking |
| **Tracking models** | Run MediaPipe Face Landmarker model files directly in your own pipeline during the POC | Avoids coupling to the Tasks API and gives you control of textures and threads; verify the license of every model file you ship |
| **Graphics** | OpenGL ES 3.0 on Android, Metal on iOS, one shader source cross-compiled to both | Writing GLSL and MSL twice causes visual drift between platforms |
| **Beauty** | Classical GPU filters with a landmark-based skin mask first; neural models later | Predictable cost on low-end phones; neural models replace the mask once you own training data |
| **Effects** | Declarative `.far` package plus a small trigger and state layer | Real effects react to mouth, blink, head turn, and taps, not only to a static graph |
| **Flutter** | Thin plugin over the native SDKs, preview through Flutter’s texture registry | Frames never travel through platform channels |
| **Backend** | Modular monolith (NestJS, PostgreSQL, Redis); license checks stay off the render path | One deployable unit is enough until you have customers |
| **Android targets** | `arm64-v8a` first, 16 KB page-aligned native libraries | Android 15 and later devices can require 16 KB alignment |

---

## Repository Layout

Use one monorepo in which the portable core has no platform headers, and everything platform-specific lives under `platform/`. Compared with the original plan, camera capture and video recording move out of the engine, and a `gpu/` layer separates the renderer from OpenGL ES and Metal.

```text
face-ar-sdk/
├── core/               C++17, no platform headers
│   ├── api/            C API (far.h): the only public surface
│   ├── pipeline/       frame scheduler, queues, threads
│   ├── tracking/       detect, track, smoothing, pose
│   ├── ml/             inference interface, model loader, pre/post
│   ├── render/         render graph and passes
│   ├── beauty/         skin mask, smoothing, reshape, makeup
│   ├── effects/        .far loader, graph runtime, triggers
│   └── common/         logging, errors, math, memory pools
├── gpu/
│   ├── gles/           OpenGL ES 3.0 backend
│   ├── metal/          Metal backend
│   └── shaders/        single-source shaders and cross-compile step
├── platform/
│   ├── android/        CameraX, JNI, MediaCodec recording, AAR
│   ├── ios/            AVFoundation, Swift/ObjC++, AVAssetWriter, XCFramework
│   └── flutter/        Dart plugin, texture bridge
├── models/             model files, licenses, conversion scripts
├── training/           datasets, training, export, quantization (later)
├── tools/              effect compiler, validator, benchmark runner
├── backend/            auth, licensing, billing, usage, effect CDN
├── portal/             developer dashboard (Next.js)
├── samples/            android, ios, flutter demo apps
├── tests/              unit, golden-image, accuracy, performance
└── docs/
```

### Three Rules That Keep the Layout Honest

1. `core/` never includes Android, Apple, or GL headers; it talks to the GPU only through `gpu/` interfaces.
2. Every model in `models/` carries its source, license text, and redistribution status in a manifest.
3. `backend/`, `portal/`, and `training/` do not exist until the stage that needs them.

---

## Core Engine and C API

Expose the engine as opaque handles, plain structs, and status codes, and keep every C++ type behind that boundary. JNI, Swift, and Dart FFI then bind to one stable surface, and you can change internals without breaking customers.

```c
typedef struct far_engine far_engine; /* opaque */
typedef struct far_effect far_effect; /* opaque */

typedef enum {
  FAR_OK = 0,
  FAR_ERR_INVALID_ARG,
  FAR_ERR_LICENSE,
  FAR_ERR_GPU,
  FAR_ERR_MODEL,
  FAR_ERR_EFFECT,
  FAR_ERR_INTERNAL
} far_status;

typedef struct {
  uint32_t struct_size; /* caller sets sizeof(far_engine_config) */
  const char *model_dir;
  const char *license_token;
  uint32_t max_faces;    /* 1 for v1 */
  uint32_t quality_tier; /* auto, low, medium, high */
} far_engine_config;

far_status far_engine_create(const far_engine_config *cfg, far_engine **out);
far_status far_engine_destroy(far_engine *e);

/* Frame in: CPU buffer, or a GPU texture from the host. Texture out. */
far_status far_engine_process(far_engine *e, const far_frame *in, far_texture *out);

far_status far_effect_load(far_engine *e, const char *path, far_effect **out);
far_status far_effect_unload(far_engine *e, far_effect *fx);
far_status far_set_beauty(far_engine *e, const far_beauty_params *p);
far_status far_set_effect_param(far_engine *e, far_effect *fx, const char *key, float v);

const char *far_last_error(const far_engine *e);
```

### API Rules (Enforced by Implementation)

1. **Versioned structs:** Every input struct starts with `struct_size`, so new fields never break old callers.
2. **No exceptions across the boundary:** Catch everything inside and return a `far_status`.
3. **One GPU context owner:** `far_engine_process` runs on the thread that owns the GL or Metal context; the engine never creates a second visible context.
4. **Borrowed buffers:** Input frames are valid only during the call; the engine copies or retains what it needs.
5. **Output lifetime:** The returned texture is valid until the next `far_engine_process` call on the same engine.
6. **Thread safety:** Parameter setters may be called from any thread and take effect on the next frame; `create`, `destroy`, and `process` stay on one thread.
7. **Failure behavior:** A model or license failure never crashes the host app: it returns an error code and passes the frame through unchanged.

---

## Frame Pipeline and Threading

Render every camera frame on one thread and run inference on another, so a slow inference pass makes landmarks one frame old instead of lowering the frame rate.

- The **render thread** draws with the newest tracker result and never waits for inference.
- The **inference thread** always works on the newest frame and drops older ones.

### Starting Time Budgets

At 30 FPS a frame lasts 33.3 ms. These are starting allocations of GPU time on the lowest reference device; replace them with measurements during steps 2 to 4.

| Stage | Thread | Starting budget (ms) | Notes |
|---|---|---|---|
| Ingest and conversion | Render | 2 | Zero-copy import of the camera frame |
| Skin mask | Render | 2 | Landmark polygon with color gating |
| Smoothing | Render | 5 | Filter at reduced resolution |
| Tone and brighten | Render | 1 | Bounded parameters |
| Reshape | Render | 4 | Mesh warp from landmarks |
| Makeup | Render | 2 | Region blends on the face mesh |
| Effects | Render | 6 | 2D and 3D, with occlusion |
| Output and recording copy | Render | 2 | Texture to host and encoder |
| **Render total** | **Render** | **24** | Leaves about 9 ms for the driver and the host app |
| Detect or track, landmarks, pose | Inference | 20 | Must keep up with the camera; if it falls behind, the tracker skips frames and extrapolates |

> The 50 ms P95 latency target in the original plan is an end-to-end figure from camera capture to displayed frame; keep it separate from these per-stage budgets.

---

## Face Tracking and ML

The tracker must output more than 2D landmarks: effects need a 3D head pose, expression signals, and a stable face identity. Define that output contract first, then choose models that can fill it.

### Tracker Output Per Face

| Field | Content | Used by |
|---|---|---|
| **Face ID** | Stable integer while the face stays tracked | Multi-face effects, smoothing state |
| **Landmarks** | Dense mesh points in normalized image coordinates, with depth | Skin mask, reshape, makeup, anchors |
| **Head pose** | Rotation and translation as a 4×4 matrix | 3D accessories, glasses, hats |
| **Expression** | Blendshape-style coefficients (mouth open, blink, smile, brow raise) | Effect triggers, avatar animation |
| **Confidence** | 0 to 1 tracking confidence | Fade-out and re-detection decisions |
| **Face rectangle** | Bounding box in the current frame | Region of interest for the next frame |

### Pipeline Inside the Tracker

1. **Detect only when needed:** Run the face detector when no face is tracked or confidence drops below a threshold; otherwise crop a region of interest from the previous landmarks and run only the landmark model.
2. **Estimate pose:** Take the pose from the model’s transformation output if it has one; otherwise solve it from landmarks against a canonical face mesh using an assumed camera field of view.
3. **Smooth:** Apply a One Euro filter to landmarks and pose, with separate parameters for each: pose tolerates more smoothing than lips and eyes.
4. **Handle loss:** On a lost face, extrapolate for a few frames, fade effects out, and re-detect. Never snap an effect to a wrong position.
5. **Publish:** Write the result to a double-buffered slot that the render thread reads without waiting.

### Inference Runtime

Hide inference behind an `InferenceBackend` interface with methods for loading a model, setting inputs, and running. Provide a LiteRT implementation first, with the GPU delegate on Android and the Core ML or Metal delegate on iOS, and a CPU fallback. Benchmark ONNX Runtime on the same devices in the POC; adopt it only for models you train yourself if its mobile performance is competitive. Do not embed the MediaPipe Tasks library in the C++ core.

### Models in the Proof of Concept

- Use the face detector, landmark mesh, and blendshape models from MediaPipe’s Face Landmarker bundle, run directly through your own pipeline.
- Record the license and redistribution terms of each model file in `models/` before it ships to any customer.
- Quantize to FP16 first; test INT8 only where accuracy holds across skin tones and lighting.

### Your Own Models (In Order)

1. Skin segmentation, to replace the landmark-derived skin mask.
2. Hair segmentation, for hair color and background effects.
3. Landmark refinement for lips, eyes, and brows.
4. Face parsing and neural retouching, only after the first three ship.

Start collecting and annotating data around month 6, in parallel with product work, and keep a data-license record for every source. Training needs commercially usable data; a dataset that is research-only cannot train a shipping model.

---

## Rendering and Beauty

Render everything on the GPU as a short chain of passes that read the camera texture and the latest tracker result. Beauty quality is what customers judge first, so build the skin mask and smoothing pass before any other effect.

### Render Passes in Order

| Pass | What it does | Input | Notes |
|---|---|---|---|
| **1. Ingest** | Converts the camera frame to an RGB working texture | OES texture (Android) or `CVPixelBuffer` (iOS) | Zero-copy where the platform allows; cap working resolution (for example 720p) |
| **2. Skin mask** | Produces a soft mask of skin pixels | Landmarks, then a segmentation model later | Excludes eyes, brows, lips, nostrils, and hair |
| **3. Smoothing** | Smooths skin while keeping pores and edges | Working texture and mask | Guided or bilateral filter at reduced resolution; separate low and high frequencies so texture is not erased |
| **4. Tone and brighten** | Adjusts skin tone, eye and teeth brightness | Mask and region masks | Bounded parameters so results stay natural |
| **5. Reshape** | Slims face, enlarges eyes, adjusts nose and chin | Landmarks | Triangle mesh warp driven by landmark control points; clamp displacement to avoid tearing |
| **6. Makeup** | Lips, blush, eyeshadow, eyeliner | Landmark mesh and textures | Blend modes on regions of the canonical face mesh |
| **7. Effects** | 2D stickers, 3D accessories, particles | Pose, expression, effect graph | Render a depth-only face mesh so glasses and hats are occluded correctly |
| **8. Output** | Writes the final texture | All of the above | Returned to the host, or sent to preview and the recorder |

### Skin Mask Strategy

1. **Version 1:** Build a polygon from the face outline landmarks, subtract the eye, brow, and lip regions, and gate by skin color in a chroma space. This is cheap and good enough for the proof of concept.
2. **Version 2:** Replace it with a segmentation model once you have your own training data, and keep the version 1 mask as the fallback on low-end devices.
3. **Diversity testing:** Test across skin tones and lighting from the first day. Color gating tuned on one skin tone will fail on others.

### Shader Strategy

- Author each shader once, in GLSL ES 3.0 style, in `gpu/shaders/`.
- Cross-compile to Metal Shading Language in the build with `glslang` and `SPIRV-Cross`, or evaluate Slang; check the license of whichever tool you adopt.
- Limit shaders to a tested feature subset so both backends behave the same.
- Compare Android, iOS, and host-reference output on a fixed input set in golden-image tests; any pass that drifts beyond tolerance fails CI.

### GPU Hazards to Plan For

- **Android:** Share or isolate the host’s EGL context, handle context loss and restore, and test on Mali, Adreno, and PowerVR drivers.
- **Both platforms:** Reuse textures and framebuffers from a pool, avoid CPU readback on the render path, and measure each pass with GPU timer queries so the frame budget is enforced, not assumed.

---

## Effect Package and Runtime

Define the `.far` format and its validator before you build Effect Studio, because the Studio is only an editor that exports this format. Treat every package as untrusted input.

```text
sample-effect.far (zip archive)
├── manifest.json       format version, minimum engine version, required features, signature
├── effect-graph.json   nodes, edges, parameters, triggers
├── textures/           ASTC or ETC2 compressed where supported
├── models/             glTF/GLB meshes, converted to an engine binary
├── materials/
├── shaders/            shader graph or whitelisted templates, no raw native code
└── animations/
```

### Effect Graph Node Types

| Node type | Purpose |
|---|---|
| **Face anchor** | Attaches content to a landmark, the head pose, or a region |
| **Mesh and material** | 3D accessories and painted face regions |
| **Sprite** | 2D stickers and overlays |
| **Animation** | Timelines, loops, and blendshape-driven motion |
| **Particle** | Emitters bound to a landmark |
| **Trigger** | Conditions such as mouth open, blink, smile, head turn, tap, or timer |
| **Parameter** | Values the host app can set at runtime |

Triggers connect to actions (play an animation, show or hide a node, change a parameter). This small state layer is what separates an interactive effect from a static overlay; add it in the first effect runtime release rather than later.

### Versioning and Compatibility

- The manifest carries a format version and the minimum engine version; the runtime rejects a higher major version with a clear error.
- The engine keeps loaders for older minor versions so published effects keep working after SDK upgrades.

### Security Rules

1. Sign every package and verify the signature before parsing anything else.
2. Enforce limits on archive size, file count, texture size, node count, and memory.
3. Fuzz the manifest and graph parsers in CI.
4. Allow shaders only from the whitelisted node set or validated templates.
5. Never execute code that ships inside a package.

### Tools

The effect compiler in `tools/` validates a package, converts models, pre-compiles shaders, and compresses textures. The same compiler is what Effect Studio calls on export.

---

## Platform SDKs

Each platform layer owns the camera, the GPU context, recording, and packaging, and calls the same C API. Keep these layers thin so a bug fix in the core reaches every platform.

| Layer | Android | iOS | Flutter |
|---|---|---|---|
| **Camera** | CameraX: preview as an external OES texture, or `ImageAnalysis` for CPU frames | `AVCaptureSession` with video data output delivering `CVPixelBuffer` | Native SDK owns the camera |
| **GPU path** | OpenGL ES 3.0 through EGL | Metal, with `CVMetalTextureCache` for zero-copy frames | Native renderer writes to a texture |
| **Preview** | Engine renders to a GL surface or `TextureView` | `MTKView` or `CAMetalLayer` | Flutter `Texture` widget fed from the registered native texture |
| **Recording** | `MediaCodec` with an EGL input surface and `MediaMuxer` | `AVAssetWriter` | Calls the native recorder |
| **Language** | Kotlin API over JNI | Swift API over Objective-C++ | Dart API over method and event channels |
| **Package** | AAR on Maven; `arm64-v8a` first; 16 KB aligned libraries; consumer ProGuard rules | XCFramework and Swift Package Manager; privacy manifest; signed | `pub.dev` package wrapping both |

### External Frame Input

Customers with live streaming or video calling apps already own a camera and RTC pipeline. Give every platform an entry point that accepts their frame and returns a processed frame:

- **Android:** A texture ID plus size and transform matrix in, a texture ID out, on the host’s GL thread.
- **iOS:** A `CVPixelBuffer` in, a `CVPixelBuffer` or `MTLTexture` out.
- **Both:** The same call from a sample that integrates with an RTC SDK, so buyers can copy a working example.

### Developer-Facing API Shape

Keep the public API small and the same on every platform: `initialize`, `startCamera`, `processFrame`, `loadEffect`, `setBeauty`, `startRecording`, `stopRecording`, `release`, plus one event stream for errors, license state, and face found or lost.

### Later Platforms

Unity, React Native, and Web (WebAssembly with WebGL or WebGPU) are likely requests. The C API and the single-source shaders keep them possible; do not build them before the first customer asks.

---

## Backend, Licensing, and Protection

The SDK checks its license once at startup and then caches a signed token, so no server request ever sits on the frame path. Build the minimum license service for Commercial V1 and the rest of the developer platform afterwards.

### License Flow

1. The customer creates a project in the dashboard and registers app identifiers (Android package name, iOS bundle ID).
2. The app passes its project key to the SDK at initialization.
3. The SDK sends the project key and app identifier to the license service.
4. The service returns a token signed with your private key, containing the project, app identifiers, enabled features, plan, and expiry.
5. The SDK verifies the signature with a public key embedded in the binary, stores the token, and refreshes it periodically.
6. Offline, the SDK keeps working until the token’s grace period ends; after that it returns `FAR_ERR_LICENSE` and passes frames through unchanged.

Set the grace period (for example 7 to 30 days) per plan. Usage counts are batched and sent in the background; they contain no images, landmarks, or identifiers of people.

### Backend Modules

| Module | Responsibility | Needed from |
|---|---|---|
| **Auth and organizations** | Accounts, teams, roles | Commercial V1 |
| **Projects and keys** | Projects, app identifiers, key rotation | Commercial V1 |
| **Licensing** | Token issue, entitlements, revocation | Commercial V1 |
| **Usage** | Monthly active users per project, error and performance counts | Developer platform |
| **Billing** | Plans, invoices, payment provider integration | Developer platform |
| **Effects CDN** | Upload, version, and deliver signed `.far` packages | Developer platform |

Use NestJS, PostgreSQL, and Redis in one deployable service, S3-compatible storage and a CDN for effects, and Docker for deployment. Split a module into its own service only when it has a measured reason.

### Protecting What Ships on the Device

- Encrypt model files and effect assets, and decrypt them in memory only.
- Strip and hide native symbols; sign release artifacts.
- Bind licenses to app identifiers, not to secrets that can be copied.
- Assume a determined attacker can still extract a model; protection raises the cost and your license terms provide the remedy.

### Privacy Position

Process all face data on the device: camera frames, landmarks, and expression data never leave it, and the SDK uploads only license and aggregate usage data. State this in the documentation and the iOS privacy manifest, because enterprise buyers and biometric-privacy laws make it a purchase criterion.

---

## Testing, Benchmarks, and CI

Build the test harness during the first stage, because performance and tracking quality are the product and every later decision depends on measuring them. Set numeric thresholds from the proof of concept results, then make them CI gates.

| Layer | What it checks | How |
|---|---|---|
| **Unit** | Math, filters, parsers, memory pools, state machines | GoogleTest on the host, with AddressSanitizer, ThreadSanitizer, and UBSan builds |
| **Golden images** | Each render pass on fixed input frames | Compare Android, iOS, and host output with a similarity metric and tolerance |
| **Tracking accuracy** | Landmark error, jitter, loss rate, re-detection time | Fixed video set with labeled landmarks covering skin tones, lighting, head poses, and occlusion |
| **Performance** | Per-stage time, frame time at p50 and p95, FPS, memory, temperature | Benchmark app on the device lab; a few devices per commit, the full lab nightly |
| **Soak** | Thermal throttling, leaks, battery | 10-minute continuous runs on each device tier |
| **Compatibility** | GPU driver and OS quirks | Device lab with low, mid, and flagship Android (Mali, Adreno, PowerVR) and older and newer iPhones |
| **Fuzzing** | Effect package and license token parsers | `libFuzzer` or similar in CI |
| **Integration** | Sample apps, host-context sharing, external frame input | UI tests on the sample apps for each platform |

### Metrics to Define in the First Month

- Frame time budget per stage, measured on the lowest reference device.
- Landmark error and jitter limits, in pixels or as a share of face size.
- Maximum memory and SDK binary size.
- Maximum temperature rise and frame drops over a 10-minute run.
- Crash-free session target for beta releases.

Start with five reference devices (two low-end, two mid-range, one flagship Android) and add an older and a newer iPhone before the iOS stage.

---

## Build Roadmap (7 Stages, 5 Gates)

The product reaches Commercial V1 at month 12 and the full platform at month 24, with a go or no-go gate after each of the first five stages. If a gate fails, fix the cause before starting the next stage.

### Step-by-Step Build Plan

Build in twelve steps over about 24 months, with Commercial V1 at month 12. Do not start a step until the exit criteria of the one before it are met, and stop at each gate to decide whether to continue. Month numbers assume the core team is hired by month 2; if hiring slips, every date slips with it.

| Step | Months | Work | Deliverable | Exit criteria |
|---|---|---|---|---|
| **1. Foundation** | 1 | Monorepo and CI; C API v0; five reference devices; test videos and benchmark harness; license audit of every model | Header file, green CI, device list, license register | CI builds the core for host and Android; every POC model’s license recorded |
| **2. Android render skeleton** | 1–2 | EGL context, CameraX frames as an external texture, passthrough render, GPU timer queries, texture pool | Preview app that renders the unmodified camera | 30 FPS at 720p on the lowest reference device with no CPU readback |
| **3. Tracking** | 2–3 | Inference interface with LiteRT, asynchronous inference thread, tracker output contract, One Euro smoothing, loss handling | Landmarks, pose, and expression published each frame | Render thread never waits on inference; jitter and loss rate measured against the thresholds set in step 1 |
| **4. Beauty v1 and POC demo** | 3 | Landmark skin mask, smoothing pass, mesh-warp reshape, demo app, benchmark report | Demo on five devices and a side-by-side against a competitor SDK on the same phones | Frame budget met on every device; three prospective customers have reviewed the demo. **Gate 1** |
| **5. Effect runtime v1** | 4–5 | `.far` v1 loader, compiler and validator, 2D sprites, 3D accessories with occlusion, makeup, triggers | Ten reference effects | All effects run within budget; parsers fuzzed in CI; package signing works |
| **6. Android SDK beta** | 5–6 | Freeze C API v1, Kotlin API, AAR, external texture input, recording, documentation, sample apps, RTC integration sample | Beta SDK on a private Maven repository | A developer who has not seen the code integrates it from the docs in under one day. **Gate 2** |
| **7. iOS** | 7–9 | Metal backend, shader cross-compile, AVFoundation capture, Swift and Objective-C++ API, recording, XCFramework and Swift Package | iOS beta SDK and sample app | Golden-image output within tolerance of Android; frame budget met on an older and a newer iPhone |
| **8. Flutter** | 9–10 | Plugin over both SDKs, texture bridge, event channels, typed API, sample app | Package for `pub.dev` (private first) | The same effect runs on Android and iOS from one Flutter sample. **Gate 3** |
| **9. Commercial V1** | 11–12 | Minimal license service, signed tokens, asset encryption, symbol hiding, device lab expansion, security and third-party license review | Released SDK V1 with documentation | Crash-free beta sessions at target; license flow works online and offline. **Gate 4** |
| **10. Developer platform** | 13–15 | Dashboard, projects and keys, usage analytics, billing, effects CDN | Self-service portal | A new customer reaches a first processed frame without contacting you. **Gate 5** |
| **11. Effect Studio** | 16–18 | Editor, 2D and 3D import, preview, export through the same compiler | Studio beta | A designer builds and ships an effect without engineer help |
| **12. Own models** | 19–24 (data work from month 6) | Skin and hair segmentation, landmark refinement, replacement of the borrowed models | Models in the shipping SDK | Each model beats the one it replaces on the test set across skin tones, at equal or lower latency |

---

## Risks and Open Decisions

The largest technical risks are tracking stability and low-end device performance, and both are tested in step 4 before most of the money is spent.

| Risk | Effect | Mitigation |
|---|---|---|
| **Tracking jitter, loss under fast motion, low light, or occlusion** | Effects float or snap; customers reject the SDK | Smoothing and loss policy in step 3; fixed test videos with diverse faces; thresholds as CI gates |
| **Low-end Android frame rate and heat** | Below 30 FPS, throttling, crashes | Adaptive resolution and quality tiers; per-stage budgets; soak tests on low-end devices |
| **Android GPU driver differences** | Rendering bugs on specific phones | Device lab across Mali, Adreno, and PowerVR; golden images; a conservative shader subset |
| **Shader drift between GLES and Metal** | Same effect looks different on each platform | Single-source shaders with cross-compilation; golden-image CI |
| **Borrowed model licenses** | Cannot redistribute commercially | Record every model’s license in step 1; replace risky models early |
| **Insufficient training data rights** | Own models cannot ship | Collect with consent and written commercial rights; keep a data register |
| **Key-person dependency** | Two senior engineers hold the core | Design documents, code review by a second engineer, pairing on the renderer and tracker |
| **Schedule** | Hiring or iOS parity takes longer than planned | Gates at each stage; scope cut by dropping effects, not quality |

### Decisions to Make in the First Two Weeks

1. **Inference runtime:** LiteRT only, or LiteRT plus ONNX Runtime; decide after benchmarking on the reference devices.
2. **Shader toolchain:** `glslang` with `SPIRV-Cross`, or Slang.
3. **Minimum OS versions:** Minimum Android API level and iOS version, which set your device coverage and test matrix.
4. **Maximum faces and resolution:** One face at 720p for V1 is the safest starting point.
5. **Pose method:** Use the model’s transformation output or solve from landmarks.
6. **Effect scripting:** Declarative triggers only, or add a small scripting language later.
7. **Reference competitor:** Which SDK you benchmark against on the same devices in step 4.

### Assumptions to Verify

This plan draws on general knowledge of mobile graphics and computer vision tooling, not on a fresh review of current documentation. Before locking a choice, verify the current license terms of each model and tool, the current LiteRT and Core ML delegate support on your target devices, and the current Android and App Store packaging requirements.
