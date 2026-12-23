# Reshape Category — Tools Reference & Verification Guide

> **Purpose:** Complete specification of all 9 **Reshape** tools (`MainActivity.kt` + `far.h` + `face_mesh.cpp`) using a `48×64` landmark-driven mesh grid with C2 quintic falloff (`0` background distortion, conservative FaceUnity max strength).

---

## The 9 Reshape Tools (`far_beauty_params_t` & `FaceMeshBuilder::BuildReshapeGrid`)

| # | UI Tool | C ABI Field (`far.h`) | Range | What It Does (Visual Effect) | Landmark Anchors & Max Strength | Match? |
|---|---|---|---|---|---|---|
| 1 | **Slim** | `face_slim` | `0..100%` | Gently narrows cheeks and jawline toward the midline without warping ears or background. | Left/right cheek-jaw (`234,93,132,58,172,136` / `454,323,361,288,397,365`), `0.095f` max. | `[ ]` |
| 2 | **V-Face** | `v_face` | `0..100%` | Tapers the lower jawline toward the chin for a smooth V-contour. | Lower jaw (`58,172,136,150` / `288,397,365,379`), `0.085f` max. | `[ ]` |
| 3 | **Cheek** | `cheekbone` | `0..100%` | Softly reduces prominent upper cheekbones (zygomatic arch). | Zygomatic arch (`116,123` / `345,352`) toward `nose_bridge (6)`, `0.080f` max. | `[ ]` |
| 4 | **Eyes** | `eye_enlarge` | `0..100%` | Naturally enlarges both eyes inside the eye socket without distorting eyebrows or temples. | Eye corners (`33/133` & `362/263`), elliptical C2 radial scale `0.18f` max. | `[ ]` |
| 5 | **Nose** | `nose_slim` | `0..100%` | Gently narrows the nose wings (alae) toward the nose tip. | Nose alae (`129, 358`) toward `nose_tip (1)`, `0.14f` max. | `[ ]` |
| 6 | **Chin** | `chin_length` | `-100..+100%` | Slightly shortens (`-`) or lengthens (`+`) the chin along the face axis. | Chin (`152`) along `up_dir`, `0.085f * R` max. | `[ ]` |
| 7 | **Forehead** | `forehead` | `-100..+100%` | Slightly lowers (`-`) or raises (`+`) the upper forehead hairline contour. | Forehead (`10`) along `up_dir`, `0.075f * R` max. | `[ ]` |
| 8 | **Mouth** | `mouth_size` | `-100..+100%` | Naturally scales the mouth smaller (`-`) or fuller (`+`). | Mouth center (`13/14`) within `mouth_w * 0.85`, `0.14f` max. | `[ ]` |
| 9 | **Smile** | `smile` | `0..100%` | Gently lifts the left and right mouth corners upward for a pleasant natural smile. | Mouth corners (`61, 291`) lifted along `up_dir`, `0.055f * R` max. | `[ ]` |
