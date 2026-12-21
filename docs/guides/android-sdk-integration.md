# Android SDK Integration Guide (`1.0.0-beta01`)

> **Target:** Integrate Xebra Face AR SDK into an Android app in under 1 day (Gate 2).  
> **Requirements:** Android API 24+ (`minSdk = 24`), `arm64-v8a`, OpenGL ES 3.0.

---

## 1. Add the Dependency

In your app's `build.gradle.kts`:

```kotlin
dependencies {
    implementation("com.xebra:facear-sdk:1.0.0-beta01")
}
```

Ensure `CAMERA` permission and OpenGL ES 3.0 feature are declared in `AndroidManifest.xml`:

```xml
<uses-permission android:name="android.permission.CAMERA" />
<uses-feature android:glEsVersion="0x00030000" android:required="true" />
```

---

## 2. Initialize & Process Frames (GL Render Thread)

```kotlin
val engine = FaceArEngine()
engine.setBeauty(BeautyConfig(skinSmooth = 0.5f, whiten = 0.2f))

// Inside GLSurfaceView.Renderer.onDrawFrame (or your EGL thread):
val processedTexId = engine.processExternalTexture(
    oesTextureId = oesTexId,
    width = 720,
    height = 1280,
    timestampNs = surfaceTexture.timestamp,
    rotationDegrees = 0,
    isMirrored = false,
    transformMatrix = transformMatrix
)
```

---

## 3. Load & Control `.far` Effects

```kotlin
val effect = engine.loadEffect("/path/to/01_cat_ears.far")
effect?.let {
    engine.setEffectParam(it, "intensity", 0.8f)
    // Later when switching effects:
    engine.unloadEffect(it)
}
```

---

## 4. Record Video with `VideoRecorder`

```kotlin
val recorder = VideoRecorder(outputFile, width = 720, height = 1280)
// Render processedTexId to an EGLSurface backed by recorder.inputSurface,
// then call recorder.drainEncoder() per frame and recorder.stopAndRelease() when done.
```

---

## 5. Lifecycle & EGL Context Loss (Critical)

- Always call `engine.releaseGpu()` inside `surfaceDestroyed` on the GL thread.
- Always call `engine.close()` in `Activity.onDestroy()`.
- Never call `processExternalTexture()` from multiple threads simultaneously.
