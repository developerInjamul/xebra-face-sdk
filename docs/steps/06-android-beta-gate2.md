# Step 6: Android SDK Beta (Gate 2)

> **Timeline:** Months 5–6  
> **Gate After:** **Gate 2** (External developer 1-day integration test)  
> **Status:** `IN PROGRESS`  
> **Prerequisites:** [Step 05: Effect Runtime v1](05-effect-runtime.md) exit criteria passed  
> **Master Tracker:** [00-PROGRESS.md](../00-PROGRESS.md)

---

## Goal

Freeze C API v1, wrap it in a clean Kotlin Android SDK (`AAR`) with external texture input, MediaCodec recording, RTC integration sample, and docs—proven by an external developer integrating from scratch in under 1 day.

---

## Step-by-Step Checklist

### 6.1 C API v1 Freeze (`core/api/`)
- [x] Review and freeze `core/api/far.h` v1.0.0 ABI (`FAR_VERSION_MAJOR 1u`)
- [x] Verify symbol visibility (`far_*` only) and 16 KB ELF alignment (`0x4000`) via `llvm-readelf`

### 6.2 Kotlin SDK & Recording (`platform/android/sdk/`)
- [x] Implement idiomatic Kotlin public API over JNI (`FaceArEngine`, `EffectHandle`, `BeautyConfig`, `PixelFormat`)
- [x] Support external texture / custom camera / RTC frame input (`EXTERNAL_OES`, `RGBA8888`, `NV21`, `NV12`)
- [x] Implement `MediaCodec` + `MediaMuxer` zero-copy video recording (`VideoRecorder.kt`)
- [x] Configure `maven-publish` Android `AAR` (`com.xebra:facear-sdk:1.0.0-beta01`) in `platform/android/sdk/build.gradle.kts`

### 6.3 Samples & Documentation (`samples/android/`, `docs/`)
- [x] Build Android sample apps: CameraX demo (`platform/android/demo/`) + RTC integration sample (`samples/android/rtc-integration/RtcFrameProcessorSample.kt`)
- [x] Write Android SDK integration guide (`docs/guides/android-sdk-integration.md`)

---

## Exit Criteria & Gate 2 Review

- [ ] Beta `AAR` published to private Maven repository
- [ ] **Gate 2:** A developer who has not seen the codebase integrates the SDK into a sample app using only the docs in **under 1 day**
