# Step 7: iOS SDK (Metal + Swift / ObjC++)

> **Timeline:** Months 7–9  
> **Status:** `DONE (Code)`  
> **Prerequisites:** **Gate 2 Passed** ([Step 06](06-android-beta-gate2.md))  
> **Master Tracker:** [00-PROGRESS.md](../00-PROGRESS.md)

---

## Goal

Implement the Metal GPU backend, cross-compile single-source shaders to MSL, build the AVFoundation + Swift/Objective-C++ SDK, and ship an `XCFramework` + Swift Package matching Android visual output and frame budgets.

---

## Step-by-Step Checklist

### 7.1 Metal Backend & Shader Cross-Compile (`gpu/metal/` & `gpu/shaders/`)
- [x] Add shader cross-compilation script (`tools/compile_shaders.sh` using `glslangValidator` + `spirv-cross`) and canonical MSL shaders (`gpu/shaders/far_shaders.metal`)
- [x] Implement `gpu/metal/metal_device.h/.mm` `GpuDevice` (`MTLDevice`, `MTLCommandQueue`, `CVMetalTextureCache` zero-copy `CVPixelBuffer` ingest, pooled `MTLTexture`s, GPU timestamps)
- [ ] Verify canonical UV/NDC parity with `gpu/gles/` using golden-image comparison tests

### 7.2 iOS SDK & Demo (`platform/ios/` & `samples/ios/`)
- [x] Build Objective-C++ bridge (`platform/ios/sdk/Sources/ObjC/FarEngineBridge.h/.mm`) over `core/api/far.h`
- [x] Build idiomatic Swift public API (`FaceArEngine.swift`, `BeautyConfig`)
- [x] Integrate `AVFoundation` camera capture sample (`samples/ios/CameraDemoViewController.swift`)
- [x] Add Swift Package (`platform/ios/Package.swift`) and `XCFramework` build script (`tools/build_xcframework.sh`)
- [x] Build iOS sample app skeleton in `samples/ios/`

### 7.3 Cross-Platform Verification
- [ ] Run golden-image diff suite comparing Android (GLES) vs. iOS (Metal) outputs
- [ ] Profile frame budget on an older iPhone and a newer iPhone

---

## Exit Criteria (Gate to Step 8)

- [ ] Golden-image output on iOS is within tolerance of Android across beauty and reference effects
- [ ] Frame budget (≤ 24 ms @ 720p) met on both older and newer target iPhones
- [ ] `XCFramework` and Swift Package build cleanly in CI
