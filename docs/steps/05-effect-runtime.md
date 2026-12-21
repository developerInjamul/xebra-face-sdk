# Step 5: Effect Runtime v1

> **Timeline:** Months 4–5  
> **Status:** `IN PROGRESS`  
> **Prerequisites:** **Gate 1 Passed** ([Step 04](04-beauty-poc-gate1.md))  
> **Master Tracker:** [00-PROGRESS.md](../00-PROGRESS.md)

---

## Goal

Build the declarative `.far` v1 effect package loader, compiler/validator, trigger/state layer, and rendering passes for 2D sprites, 3D accessories with face occlusion, and makeup—validated with 10 reference effects.

---

## Step-by-Step Checklist

### 5.1 Effect Package Format & Tools (`tools/` & `core/effects/`)
- [x] Finalize `.far` v1 manifest & graph schema (`core/effects/effect_package.h/.cpp` — versioned, declarative, zero native code)
- [x] Build `tools/effect_compiler/main.cpp` (`far_effect_tool`) validator CLI
- [x] Add malformed/fuzz-input parser tests (`tests/test_effects.cpp`)

### 5.2 Effect Graph Runtime & Triggers (`core/effects/`)
- [x] Implement `.far` v1 loader (`far_effect_load()` / `far_effect_unload()` wired to `EffectPackage::LoadFromFile`)
- [x] Implement trigger & state layer (`EffectRuntime`: `mouth_open`, `blink`, `head_turn_left/right`, `tap`, `timer`)
- [x] Implement `far_set_effect_param()` runtime parameter updates

### 5.3 Rendering Passes (`core/render/` & `gpu/shaders/`)
- [x] Implement 2D face-anchored sprite / sticker GPU pass (`DrawSprite2D` + `effect_sprite2d.frag`)
- [x] Implement 3D accessory GPU pass with head-mesh depth occlusion (`DrawAccessory3D` + `effect_accessory3d.frag`)
- [x] Implement makeup GPU pass (`DrawMakeup` + `effect_makeup.frag` for lipstick, eyeliner/eyeshadow via landmark masks)

### 5.4 Reference Effects Validation
- [x] Author and validate 10 reference effects (`effects/samples/01..10.far`) via `far_effect_tool`
- [ ] Profile all 10 effects with real GPU assets on the lowest reference device

---

## Exit Criteria (Gate to Step 6)

- [ ] All 10 reference effects run within the ≤ 24 ms @ 720p render budget
- [ ] `.far` parsers are fuzzed in CI with zero crashes/leaks
- [ ] Package signing and verification work end-to-end
