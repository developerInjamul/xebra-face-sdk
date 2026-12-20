# Decision 02: Shader Toolchain & Cross-Compilation

> **Status:** `LOCKED (Step 01)`  
> **Date:** 2026-12-20  
> **Owner:** Rendering / GPU

## Decision

Author shaders in **single-source GLSL ES 3.00** under `gpu/shaders/` and cross-compile to **Metal Shading Language (MSL)** using **`glslang` + `SPIRV-Cross`** in CI (starting Step 07, with toolchain license & CI check verified upfront).

## Rationale

- Maintaining separate GLSL and MSL shader implementations causes visual drift between Android and iOS.
- `glslang` (BSD/Apache-style) + `SPIRV-Cross` (Apache 2.0) are battle-tested, permissively licensed, and integrate cleanly into CMake/CI.
- Pass 1 (`Ingest`) isolates `samplerExternalOES` (Android) / `CVMetalTextureCache` (iOS) so Passes 2–8 use standard `sampler2D` only.

## Exit / Verification

- [ ] Canonical UV origin and NDC rules documented in `gpu/gpu_device.h` (Step 01.4).
- [ ] `glslangValidator` + `spirv-cross` MSL cross-compile wired in CI (Step 07).
