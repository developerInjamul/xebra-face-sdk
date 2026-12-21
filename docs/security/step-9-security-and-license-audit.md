# Step 09 Security, Symbol Hiding & Third-Party License Audit

> **Gate:** Gate 4 (Commercial V1 Release Readiness)

---

## 1. Binary & Symbol Protection
- [x] `CMAKE_CXX_VISIBILITY_PRESET hidden` & `CMAKE_C_VISIBILITY_PRESET hidden` enforced in `CMakeLists.txt`
- [x] `-Wl,--exclude-libs,ALL` enabled on Android `libfar_core.so` (`llvm-readelf --dyn-syms` verified: only 16 `far_*` symbols exported)
- [x] Android 16 KB ELF page alignment (`0x4000`) verified via `llvm-readelf -l`

## 2. C ABI & `.far` Parser Hardening
- [x] Versioned `struct_size` checks across `far_config_t`, `far_frame_t`, `far_texture_t`, `far_beauty_params_t`
- [x] `try { ... } catch (...)` exception boundary on all `extern "C"` functions
- [x] `.far` v1 parser bounds: 4 MB max manifest, 64 max nodes, 32 max triggers, 4 KB max string length, zero native code
- [x] `.far` asset encryption (`FAR1ENC:` envelope + 64-bit integrity tag) in `core/effects/effect_crypto.cpp`

## 3. Licensing & Privacy
- [x] License verification runs strictly in `far_engine_create()` (never on `far_engine_process()` render path)
- [x] Offline grace-window + expiry + signature check in `core/common/license_verifier.cpp`
- [x] Zero face images/landmarks transmitted to backend (only license token)

## 4. Third-Party License Review
- [x] POC models registered in `models/licenses/manifest.json` (`Apache-2.0` + `APACHE-2.0.txt`)
- [ ] Run final OSS dependency license scan on Android AAR & iOS XCFramework before commercial GA
