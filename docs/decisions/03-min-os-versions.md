# Decision 03: Minimum OS & ABI Versions

> **Status:** `LOCKED (Step 01)`  
> **Date:** 2026-12-20  
> **Owner:** Platform / Build

## Decision

- **Android:** Minimum **API 24 (Android 7.0)** (or API 26 if required by specific delegate), target **arm64-v8a** first, **16 KB ELF page alignment** (`-Wl,-z,max-page-size=16384`), and **`c++_static`** STL.
- **iOS:** Minimum **iOS 15.0** with Metal and `AVFoundation` / `CVMetalTextureCache`.

## Rationale

- API 24+ guarantees OpenGL ES 3.0 and CameraX compatibility across the target market.
- 16 KB page alignment is mandatory for Android 15+ devices.
- Static C++ runtime (`c++_static`) with hidden symbol visibility (`FAR_API` only) prevents STL symbol collisions in customer apps.
