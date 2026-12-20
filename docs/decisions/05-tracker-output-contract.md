# Decision 05: Tracker Output Contract & Head Pose Method

> **Status:** `LOCKED (Step 01)`  
> **Date:** 2026-12-20  
> **Owner:** Tracking

## Decision

Support **both** model-predicted 6-DoF head pose matrices and PnP (Perspective-n-Point) solved from 3D landmarks in the internal tracker output contract, **preferring the model matrix output when present** and falling back to PnP otherwise.

## Tracker Output Contract (Per Face)

- `face_id` (`uint32_t`)
- `confidence` (`float` in `[0, 1]`)
- `bbox` (`far::Rectf` normalized `[0, 1]`)
- `landmarks` (468/478 3D points in canonical image/face space)
- `head_pose` (`far::Mat4f` 4×4 rigid transform)
- `blendshapes` (52 ARKit-compatible expression weights `[0, 1]`)
- `timestamp_ns` (`int64_t`)
