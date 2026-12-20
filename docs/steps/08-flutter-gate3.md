# Step 8: Flutter Plugin (Gate 3)

> **Timeline:** Months 9–10  
> **Gate After:** **Gate 3** (Cross-platform parity in one Flutter app)  
> **Status:** `NOT STARTED`  
> **Prerequisites:** [Step 07: iOS](07-ios.md) exit criteria passed  
> **Master Tracker:** [00-PROGRESS.md](../00-PROGRESS.md)

---

## Goal

Build a thin Flutter plugin over the native Android and iOS SDKs using Flutter's texture registry (zero frames over platform channels) and a typed Dart API.

---

## Step-by-Step Checklist

### 8.1 Native Texture Bridge (`platform/flutter/face_ar_plugin/`)
- [ ] Implement Android `TextureRegistry` surface producer bridge over `platform/android/sdk`
- [ ] Implement iOS `FlutterTexture` (`CVPixelBuffer` copyPixelBuffer) bridge over `platform/ios/sdk`
- [ ] Verify frames never serialize through `MethodChannel` / `EventChannel`

### 8.2 Dart API & Channels
- [ ] Implement typed Dart API (`FaceArController`, `BeautyParams`, `EffectHandle`)
- [ ] Wire `EventChannel` for lightweight tracking/license/error callbacks
- [ ] Build unified Flutter sample app (`samples/flutter/`) running on both Android and iOS

### 8.3 Packaging
- [ ] Package `face_ar_plugin` for private `pub.dev` / git distribution
- [ ] Document Flutter setup and permissions for Android & iOS

---

## Exit Criteria & Gate 3 Review

- [ ] Package builds and passes integration tests on Android and iOS
- [ ] **Gate 3:** The exact same `.far` effect runs on both Android and iOS from one Flutter sample app
