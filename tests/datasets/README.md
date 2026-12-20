# Test Video Dataset Specification

> **Purpose:** Fixed, reproducible video clips used in Step 03 (Tracking accuracy/jitter), Step 04 (Beauty v1 & Gate 1), Step 07 (iOS golden-image parity), and Step 12 (Proprietary model evaluation).  
> **Note:** Raw video files are stored in the team's private dataset bucket (not committed to Git) and verified locally by SHA-256 checksum.

---

## Required Coverage Clips (720p, 30 FPS, MP4/H.264)

| Clip ID | Category | Coverage Requirement | Duration | Expected SHA-256 |
|---|---|---|---|---|
| `clip_01_static_fitz12` | Static / Baseline | Fitzpatrick I–II, frontal, even lighting (jitter baseline) | 15s | *Pending capture* |
| `clip_02_static_fitz34` | Static / Baseline | Fitzpatrick III–IV, frontal, indoor lighting | 15s | *Pending capture* |
| `clip_03_static_fitz56` | Static / Baseline | Fitzpatrick V–VI, frontal, indoor lighting | 15s | *Pending capture* |
| `clip_04_lowlight_backlit` | Lighting | Low-light + strong backlight transitions | 20s | *Pending capture* |
| `clip_05_extreme_pose` | Head Pose | Yaw ±45°, pitch ±30°, roll ±25° | 20s | *Pending capture* |
| `clip_06_fast_motion` | Motion | Rapid head turns & camera shake | 15s | *Pending capture* |
| `clip_07_occlusions` | Occlusions | Eyeglasses, hand-over-face, hair across forehead/cheek | 20s | *Pending capture* |
| `clip_08_expressions` | Expressions | Mouth open, smile, wink/blink, eyebrow raise (trigger test) | 20s | *Pending capture* |

---

## Verification Rules

1. Every benchmark run in Step 03+ must record the exact clip IDs and SHA-256 hashes used.
2. Tracking jitter (`≤ 1.5% IOD` RMS) is measured on `clip_01`–`clip_03`.
3. Re-acquisition (`≤ 2 frames`) is measured on `clip_06` and `clip_07`.
