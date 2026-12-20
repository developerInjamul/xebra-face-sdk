# Step 9: Commercial V1 (Gate 4)

> **Timeline:** Months 11–12  
> **Gate After:** **Gate 4** (Commercial V1 Release Readiness)  
> **Status:** `NOT STARTED`  
> **Prerequisites:** **Gate 3 Passed** ([Step 08](08-flutter-gate3.md))  
> **Master Tracker:** [00-PROGRESS.md](../00-PROGRESS.md)

---

## Goal

Harden the SDK for commercial release: minimal license service with signed offline/online tokens, `.far` asset encryption, symbol hiding, expanded device lab testing, and full security + third-party license review.

---

## Step-by-Step Checklist

### 9.1 Licensing & Asset Protection (`backend/` & `core/`)
- [ ] Stand up minimal modular-monolith license verification service (signed tokens; strictly off the render path)
- [ ] Implement offline grace-window + online token verification in `core/`
- [ ] Implement `.far` asset encryption and runtime decryption
- [ ] Verify symbol stripping/hiding across Android `.so`, iOS `XCFramework`, and Flutter plugin

### 9.2 Quality, Security & Legal Hardening
- [ ] Expand device lab testing across broader Android & iOS OEM matrix
- [ ] Complete security audit of C ABI, `.far` parser, and license token handling
- [ ] Complete third-party license & attribution review (`models/licenses/manifest.json` + OSS dependencies)
- [ ] Finalize Commercial V1 developer documentation & migration guides

---

## Exit Criteria & Gate 4 Review

- [ ] Crash-free beta sessions ≥ 99.9%
- [ ] License flow verified both online and offline (grace period + expiry handling)
- [ ] Security & third-party license review signed off
- [ ] **Gate 4:** Commercial SDK V1 released
