# Decision 04: Max Faces & Working Resolution

> **Status:** `LOCKED (Step 01)`  
> **Date:** 2026-12-20  
> **Owner:** Core / Pipeline

## Decision

- **Default `max_faces`:** `1` in `far_config_default()` for V1.
- **Working resolution cap:** **720p** (1280×720) for internal render/effect passes on V1, with `far_quality_tier_t` (`AUTO`, `LOW`, `MEDIUM`, `HIGH`) scaling down on low-end devices if needed.

## Rationale

- Locking `max_faces = 1` and 720p working resolution ensures the **≤ 24 ms render budget** (30 FPS floor) is achievable on low-end reference Android devices.
- Multi-face support can be enabled in later versions without breaking `far_config_t` because `max_faces` is already a config field.
