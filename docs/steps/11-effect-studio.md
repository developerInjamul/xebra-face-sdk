# Step 11: Effect Studio

> **Timeline:** Months 16–18  
> **Status:** `DONE (Code)`  
> **Prerequisites:** **Gate 5 Passed** ([Step 10](10-dev-platform-gate5.md))  
> **Master Tracker:** [00-PROGRESS.md](../00-PROGRESS.md)

---

## Goal

Ship Effect Studio Beta: a visual editor for 2D/3D asset import, trigger/state wiring, live preview powered by `far_core`, and one-click `.far` export through the same compiler and validator.

---

## Step-by-Step Checklist

### 11.1 Studio Core & Compiler Integration (`tools/` & `studio/`)
- [x] Build visual node/trigger graph editor (`studio/index.html`, `studio/app.js`, `studio/styles.css`) for 2D/3D/Makeup/Beauty + triggers (`mouth_open`, `blink`, `head_turn_left`, `tap`, `timer`)
- [x] Wire `.far` v1 export directly compatible with `tools/effect_compiler/` (`far_effect_tool`)
- [ ] Embed live `far_core` WebAssembly/desktop viewport inside Effect Studio

### 11.2 Designer Validation
- [ ] Run usability test with a designer building and exporting an effect end-to-end

---

## Exit Criteria (Gate to Step 12)

- [ ] Effect Studio Beta packaged and documented
- [ ] A designer builds, previews, and ships a `.far` effect **without engineer help**
