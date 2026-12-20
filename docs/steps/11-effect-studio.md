# Step 11: Effect Studio

> **Timeline:** Months 16–18  
> **Status:** `NOT STARTED`  
> **Prerequisites:** **Gate 5 Passed** ([Step 10](10-dev-platform-gate5.md))  
> **Master Tracker:** [00-PROGRESS.md](../00-PROGRESS.md)

---

## Goal

Ship Effect Studio Beta: a visual editor for 2D/3D asset import, trigger/state wiring, live preview powered by `far_core`, and one-click `.far` export through the same compiler and validator.

---

## Step-by-Step Checklist

### 11.1 Studio Core & Compiler Integration (`tools/` & `studio/`)
- [ ] Embed `far_core` live preview viewport inside Effect Studio
- [ ] Implement 2D sprite/texture and 3D mesh/material asset importers
- [ ] Build visual node/trigger graph editor (mouth, blink, head turn, tap, state machine)
- [ ] Wire export pipeline directly through `tools/effect_compiler/` and validator

### 11.2 Designer Validation
- [ ] Run usability test with a designer building and exporting an effect end-to-end

---

## Exit Criteria (Gate to Step 12)

- [ ] Effect Studio Beta packaged and documented
- [ ] A designer builds, previews, and ships a `.far` effect **without engineer help**
