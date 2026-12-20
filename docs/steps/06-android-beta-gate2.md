# Step 6: Android SDK Beta (Gate 2)

> **Timeline:** Months 5–6  
> **Gate After:** **Gate 2** (External developer 1-day integration test)  
> **Status:** `NOT STARTED`  
> **Prerequisites:** [Step 05: Effect Runtime v1](05-effect-runtime.md) exit criteria passed  
> **Master Tracker:** [00-PROGRESS.md](../00-PROGRESS.md)

---

## Goal

Freeze C API v1, wrap it in a clean Kotlin Android SDK (`AAR`) with external texture input, MediaCodec recording, RTC integration sample, and docs—proven by an external developer integrating from scratch in under 1 day.

---

## Step-by-Step Checklist

### 6.1 C API v1 Freeze (`core/api/`)
- [ ] Review and freeze `core/api/far.h` v1.0 ABI (no breaking changes allowed after freeze)
- [ ] Verify symbol visibility (`far_*` only) and 16 KB ELF alignment in CI

### 6.2 Kotlin SDK & Recording (`platform/android/sdk/`)
- [ ] Implement idiomatic Kotlin public API over JNI (`FaceArEngine`, `Effect`, `BeautyConfig`)
- [ ] Support external texture / custom camera / RTC frame input (`EXTERNAL_OES`, `RGBA8888`, `NV21`)
- [ ] Implement `MediaCodec` video recording integration (zero-copy GL surface input)
- [ ] Package reproducible Android `AAR` and publish to private Maven repository

### 6.3 Samples & Documentation (`samples/android/`, `docs/`)
- [ ] Build Android sample apps: CameraX sample + RTC integration sample
- [ ] Write Android SDK integration guide, API reference, and troubleshooting docs

---

## Exit Criteria & Gate 2 Review

- [ ] Beta `AAR` published to private Maven repository
- [ ] **Gate 2:** A developer who has not seen the codebase integrates the SDK into a sample app using only the docs in **under 1 day**
