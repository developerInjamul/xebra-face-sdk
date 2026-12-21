# `face_ar_plugin` (Flutter)

Cross-platform Flutter Face AR plugin backed by native Android OpenGL ES 3.0 (`com.xebra:facear-sdk:1.0.0-beta01`) and iOS Metal (`FaceArSDK`).

## Setup

### Android
- `minSdk = 24`, `abiFilters += "arm64-v8a"`
- Add `<uses-permission android:name="android.permission.CAMERA" />` in `AndroidManifest.xml`.

### iOS
- Minimum iOS 15.0
- Add `NSCameraUsageDescription` in `Info.plist`.

## Usage

```dart
final controller = FaceArController();
final textureId = await controller.initialize();
await controller.setBeauty(const BeautyParams(skinSmooth: 0.5, whiten: 0.2));
```

Render with Flutter's `Texture(textureId: textureId)` widget—frames stay on the GPU texture registry and never cross platform channels.
