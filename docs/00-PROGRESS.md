# Face AR SDK — Master Progress & Roadmap Tracker

> **Last Updated:** 2026-12-20  
> **Current Active Step:** [Step 01: Foundation](steps/01-foundation.md)  
> **Current Status:** `IN PROGRESS` (Repo skeleton & C ABI v0 smoke baseline created; Step 01 execution starting)  
> **Architecture Reference:** [01-TECHNICAL-ARCHITECTURE.md](01-TECHNICAL-ARCHITECTURE.md)

---

## How Tracking Works

1. **This file (`docs/00-PROGRESS.md`)** is the single entry point to see overall project status, active step, gates, and recent session logs.
2. **Each step has its own `.md` file** with ordered sub-steps, `[ ]` / `[x]` checkboxes, target files, and verification commands.
3. **Rule:** Never mark a step `DONE` until all its exit criteria pass. Never start a step after a **Gate** until that Gate is explicitly passed.
4. **After every work session:** Update the checkboxes in the active step file, update the Master Table + Next Actions below, and append a dated entry to the [Session & Change Log](#session--change-log).

---

## Current Focus & Next Actions

- **Active Step:** [Step 01: Foundation](steps/01-foundation.md#9-trackable-step-by-step-checklist)
- **Next 3 Concrete Actions:**
  1. `[ ]` **1.1** Lock and document the 7 Week 1–2 architectural decisions in `docs/decisions/01..07-*.md`.
  2. `[ ]` **1.2** Implement `core/common/` (`log.h/.cpp`, `status.h`, `math.h`, `memory.h`) and unit tests.
  3. `[ ]` **1.3** Expand `core/api/far.h` and `core/api/far.cpp` to full C ABI v0 + 7 ABI rule tests.

---

## 12-Step & 5-Gate Master Roadmap

| Step | Name | Timeline | Gate After | Status | Plan & Checklist |
|---|---|---|---|---|---|
| **01** | Foundation | Month 1 | — | `IN PROGRESS` | [01-foundation.md](steps/01-foundation.md) |
| **02** | Android Render Skeleton | Months 1–2 | — | `NOT STARTED` | [02-android-render.md](steps/02-android-render.md) |
| **03** | Tracking | Months 2–3 | — | `NOT STARTED` | [03-tracking.md](steps/03-tracking.md) |
| **04** | Beauty v1 & POC Demo | Month 3 | **Gate 1** | `NOT STARTED` | [04-beauty-poc-gate1.md](steps/04-beauty-poc-gate1.md) |
| **05** | Effect Runtime v1 | Months 4–5 | — | `NOT STARTED` | [05-effect-runtime.md](steps/05-effect-runtime.md) |
| **06** | Android SDK Beta | Months 5–6 | **Gate 2** | `NOT STARTED` | [06-android-beta-gate2.md](steps/06-android-beta-gate2.md) |
| **07** | iOS | Months 7–9 | — | `NOT STARTED` | [07-ios.md](steps/07-ios.md) |
| **08** | Flutter | Months 9–10 | **Gate 3** | `NOT STARTED` | [08-flutter-gate3.md](steps/08-flutter-gate3.md) |
| **09** | Commercial V1 | Months 11–12 | **Gate 4** | `NOT STARTED` | [09-commercial-v1-gate4.md](steps/09-commercial-v1-gate4.md) |
| **10** | Developer Platform | Months 13–15 | **Gate 5** | `NOT STARTED` | [10-dev-platform-gate5.md](steps/10-dev-platform-gate5.md) |
| **11** | Effect Studio | Months 16–18 | — | `NOT STARTED` | [11-effect-studio.md](steps/11-effect-studio.md) |
| **12** | Own Models | Months 19–24 | — | `NOT STARTED` | [12-own-models.md](steps/12-own-models.md) |

---

## Gate Checklist

| Gate | Triggered After | Criteria | Status |
|---|---|---|---|
| **Gate 1** | Step 4 (Beauty v1 & POC Demo) | Frame budget met on all 5 reference devices; 3 prospective customers reviewed demo | `PENDING` |
| **Gate 2** | Step 6 (Android SDK Beta) | Unfamiliar developer integrates beta AAR from docs in < 1 day | `PENDING` |
| **Gate 3** | Step 8 (Flutter) | Same effect runs on Android and iOS from one Flutter sample | `PENDING` |
| **Gate 4** | Step 9 (Commercial V1) | Crash-free beta sessions ≥ 99.9%; online & offline license flow verified | `PENDING` |
| **Gate 5** | Step 10 (Developer Platform) | New customer reaches first processed frame self-serve without support | `PENDING` |

---

## Baseline Inventory (As of 2026-12-20)

| Area | Current State | Notes |
|---|---|---|
| `CMakeLists.txt` | C++17, hidden visibility, `far_core`, `far_core_tests` | Needs modular sub-targets, sanitizers, Android NDK 16 KB alignment |
| `core/api/far.h`, `far.cpp` | `far_version_t`, `far_config_t`, `create/destroy`, `get_last_error` | Needs full C ABI v0 (`far_frame_t`, `far_texture_t`, `process`, beauty/effects) |
| `tests/test_far_api.cpp` | 6 smoke tests | Needs full C ABI v0, `core/common/`, and TSan tests |
| `core/common/`, `gpu/`, `models/`, `tools/` | `.gitkeep` placeholders | Ready for Step 1 implementation |

---

## Session & Change Log

| Date | Step | Summary of Work | Docs / Files Updated |
|---|---|---|---|
| 2026-12-20 | Setup | Created monorepo skeleton, `CMakeLists.txt`, initial `far.h`/`far.cpp`, architecture doc, and Step 1 plan | `CMakeLists.txt`, `core/api/*`, `tests/test_far_api.cpp`, `docs/face-ar-sdk-technical-architecture.md`, `docs/step-1-foundation-plan.md` |
| 2026-12-20 | Tracking | Set up clean serial doc convention (`00-PROGRESS.md`, `01-TECHNICAL-ARCHITECTURE.md`, `steps/01..12.md`) and updated `README.md` | `docs/00-PROGRESS.md`, `docs/01-TECHNICAL-ARCHITECTURE.md`, `docs/steps/01..12.md`, `README.md` |
