# Step 9: Commercial V1 (Gate 4)

> **Timeline:** Months 11–12  
> **Gate After:** **Gate 4** (Commercial V1 Release Readiness)  
> **Status:** `DONE (Code/Docs)`  
> **Prerequisites:** **Gate 3 Passed** ([Step 08](08-flutter-gate3.md))  
> **Master Tracker:** [00-PROGRESS.md](../00-PROGRESS.md)

---

## Goal

Harden the SDK for commercial release: minimal license service with signed offline/online tokens, `.far` asset encryption, symbol hiding, expanded device lab testing, and full security + third-party license review.

---

## Step-by-Step Checklist

### 9.1 Licensing & Asset Protection (`backend/` & `core/`)
- [x] Stand up minimal modular-monolith license verification service (`backend/license-service/server.mjs` — signed tokens; strictly off the render path)
- [x] Implement offline grace-window + online token verification (`core/common/license_verifier.h/.cpp` wired into `far_engine_create()`)
- [x] Implement `.far` asset encryption and runtime decryption (`core/effects/effect_crypto.h/.cpp` `FAR1ENC:` envelope)
- [x] Verify symbol stripping/hiding across Android `.so` (`-Wl,--exclude-libs,ALL` verified via `llvm-readelf`)

### 9.2 Quality, Security & Legal Hardening
- [ ] Expand device lab testing across broader Android & iOS OEM matrix
- [x] Complete security audit checklist of C ABI, `.far` parser, and license token handling (`docs/security/step-9-security-and-license-audit.md`)
- [x] Complete POC third-party license & attribution review (`models/licenses/manifest.json` + `APACHE-2.0.txt`)
- [x] Finalize Commercial V1 developer documentation (`docs/guides/android-sdk-integration.md`)

---

## Exit Criteria & Gate 4 Review

- [ ] Crash-free beta sessions ≥ 99.9%
- [ ] License flow verified both online and offline (grace period + expiry handling)
- [ ] Security & third-party license review signed off
- [ ] **Gate 4:** Commercial SDK V1 released
