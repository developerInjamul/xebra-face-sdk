# Step 5: Effect Runtime v1

> **Timeline:** Months 4–5  
> **Status:** `NOT STARTED`  
> **Prerequisites:** **Gate 1 Passed** ([Step 04](04-beauty-poc-gate1.md))  
> **Master Tracker:** [00-PROGRESS.md](../00-PROGRESS.md)

---

## Goal

Build the declarative `.far` v1 effect package loader, compiler/validator, trigger/state layer, and rendering passes for 2D sprites, 3D accessories with face occlusion, and makeup—validated with 10 reference effects.

---

## Step-by-Step Checklist

### 5.1 Effect Package Format & Tools (`tools/` & `core/effects/`)
- [ ] Finalize `.far` v1 manifest & graph schema (versioned, declarative, zero native code)
- [ ] Build `tools/effect_compiler/` and validator (including package signing & signature verification)
- [ ] Add fuzz testing for `.far` parser in CI (`tests/fuzz/`)

### 5.2 Effect Graph Runtime & Triggers (`core/effects/`)
- [ ] Implement `.far` v1 loader (`far_effect_load()` / `far_effect_unload()`)
- [ ] Implement trigger & state layer (mouth open, blink, head turn, tap, timer)
- [ ] Implement `far_set_effect_param()` runtime parameter updates

### 5.3 Rendering Passes (`core/render/` & `gpu/shaders/`)
- [ ] Implement 2D face-anchored sprite / sticker pass
- [ ] Implement 3D accessory pass with head-mesh depth occlusion
- [ ] Implement makeup pass (lipstick, blush, eyeliner/eyeshadow via UV/landmark masks)

### 5.4 Reference Effects Validation
- [ ] Author and package 10 reference effects covering beauty, makeup, 2D stickers, 3D accessories, and triggers
- [ ] Profile all 10 effects on the lowest reference device

---

## Exit Criteria (Gate to Step 6)

- [ ] All 10 reference effects run within the ≤ 24 ms @ 720p render budget
- [ ] `.far` parsers are fuzzed in CI with zero crashes/leaks
- [ ] Package signing and verification work end-to-end
