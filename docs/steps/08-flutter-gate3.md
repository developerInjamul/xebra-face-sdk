# Step 8: Flutter Plugin (Gate 3)

> **Timeline:** Months 9–10  
> **Gate After:** **Gate 3** (Cross-platform parity in one Flutter app)  
> **Status:** `DONE (Code)`  
> **Prerequisites:** [Step 07: iOS](07-ios.md) exit criteria passed  
> **Master Tracker:** [00-PROGRESS.md](../00-PROGRESS.md)

---

## Goal

Build a thin Flutter plugin over the native Android and iOS SDKs using Flutter's texture registry (zero frames over platform channels) and a typed Dart API.

---

## Step-by-Step Checklist

### 8.1 Native Texture Bridge (`platform/flutter/face_ar_plugin/`)
- [x] Implement Android `TextureRegistry` surface producer bridge (`FaceArPlugin.kt`) over `com.xebra:facear-sdk`
- [x] Implement iOS `FlutterTexture` (`CVPixelBuffer` `copyPixelBuffer`) bridge (`FaceArPlugin.swift`)
- [x] Verify frames never serialize through `MethodChannel` / `EventChannel`

### 8.2 Dart API & Channels
- [x] Implement typed Dart API (`FaceArController`, `BeautyParams`, `EffectHandle`)
- [x] Wire `EventChannel` (`com.xebra.facear/events`) for lightweight callbacks
- [x] Build unified Flutter sample app (`samples/flutter/lib/main.dart`)

### 8.3 Packaging
- [x] Package `face_ar_plugin` (`pubspec.yaml`, `face_ar_plugin.podspec`, `android/build.gradle`)
- [x] Document Flutter setup and permissions (`platform/flutter/face_ar_plugin/README.md`)

---

## Exit Criteria & Gate 3 Review

- [ ] Package builds and passes integration tests on Android and iOS
- [ ] **Gate 3:** The exact same `.far` effect runs on both Android and iOS from one Flutter sample app
