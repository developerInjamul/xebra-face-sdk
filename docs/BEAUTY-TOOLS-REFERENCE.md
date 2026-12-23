# Beauty Category — Tools Reference & Verification Guide

> **Purpose:** Complete specification of every control and tool in the **Beauty** category (`MainActivity.kt` + `far.h` + `gles_device.cpp`) so each effect can be tested and matched 1-by-1 against FaceUnity before starting **Reshape**.

---

## 1. Header & Preset Controls (`MainActivity.kt`)

| Control | Function | Expected Behavior | Match? |
|---|---|---|---|
| **Compare** | Hold-to-compare original camera feed | Pressing & holding temporarily sets all beauty & makeup parameters to `0`; releasing restores active values immediately. | `[ ]` |
| **On / Off** | Master beauty toggle | Turns the entire Beauty/Reshape/Makeup pipeline on or off without losing current slider values. | `[ ]` |
| **Looks (`Default`, `Look 1`, `Look 2`, `Look 3`)** | Curated multi-tool presets | One tap applies balanced `Fine`, `Acne`, `Whiten`, and `Rosy` values (`Default`: `Fine 55%`; `Look 1–3`: progressive natural glow). | `[ ]` |
| **Save** | Persist current Beauty sliders | Saves all 11 Beauty slider values to `SharedPreferences` (`xebra_beauty_prefs_v2`) so they restore on next launch. | `[ ]` |
| **Recover** | Reset Beauty tools | Resets all 11 Beauty tools to `0%` (`Fine` through `Wrinkles`). | `[ ]` |

---

## 2. The 11 Beauty Tools (`far_beauty_params_t` & `kSkinSmoothFragSrc`)

| # | UI Tool | C ABI Field (`far.h`) | Shader Uniform | What It Does (Visual Effect) | Technical Pipeline (`gles_device.cpp`) | Match? |
|---|---|---|---|---|---|---|
| 1 | **Fine** | `skin_smooth` | `u_smooth_strength` | Smooths overall skin texture (forehead, cheeks, jawline) while keeping fine skin grain, beard, eyebrows, eyes, and hair sharp. Zero black shadows. | 2-pass separable bilateral blur (`u_blur_step` scaled by `u_eye_radius`, `2.2–4.2px`) + high-pass frequency separation (`grain_w: 0.18 → 0.04`) inside `face_oval * feature_protect` + subtle shadow fill. | `[ ]` |
| 2 | **Acne** | `acne` | `u_acne_strength` | Removes localized pimples, dark spots, redness, and enlarged pores without blurring healthy skin or facial hair. | Local anomaly detection (`spot_dark + spot_red`) vs `surface_blur`, gated by `not_hair` (`orig_luma` & contrast guard) so beard/brows stay untouched while spots are inpainted. | `[ ]` |
| 3 | **Whiten** | `whiten` | `u_whiten_strength` | Gently brightens skin tone with a smooth global-to-face porcelain luminance lift — never turns pure white or milky even at `100%`, and never creates a forehead ring or dark/chalky lips. | Single gentle gamma/porcelain curve (`1.0 - 0.14 * whiten_amt`) across `mix(0.50, 1.0, wide_region) * shadow_lock * lip_keep`. | `[ ]` |
| 4 | **Rosy** | `rosy` | `u_rosy_strength` | Adds a subtle, healthy warm peach-rose vitality across the face with a slightly richer natural flush on the cheekbones. | Soft-tinted blend weighted by `u_left_cheek` / `u_right_cheek`, `shadow_lock`, and `lip_keep` (`0.45` max blend so `100%` stays natural). | `[ ]` |
| 5 | **Clarity** | `clarity` | `u_clarity_strength` | Enhances gentle 2D micro-contrast across the face so features look clean and crisp without crushing shadows. | 2D `orig - surface_blur` clamped asymmetrically (`-0.018..+0.032`) to lift detail without darkening shadows. | `[ ]` |
| 6 | **Sharpen** | `sharpen` | `u_sharpen_strength` | Adds HD edge sharpness weighted toward eyes, eyebrows, eyelashes, and lips. | Positive-only 2D detail boost (`max(orig - surface_blur, 0.0)`) weighted by `mix(0.35, 1.0, eye_sparkle)`. | `[ ]` |
| 7 | **Face** | `face_3d` | `u_face_3d_strength` | Creates subtle 3D stereoscopic lighting by softly highlighting the T-zone (forehead, nose bridge) and cheekbones. | Landmark-anchored ellipses (`u_forehead_center`, `u_nose_bridge`, `u_left_cheek`, `u_right_cheek`) with gentle luminance lift (`1.0 - 0.14 * f3d_amt`). | `[ ]` |
| 8 | **Bright Eye** | `bright_eye` | `u_bright_eye_strength` | Gently brightens the sclera (white of the eye) and adds crisp eye sparkle without washing out the dark pupil/iris. | `eye_area * smoothstep(0.32, 0.65, luma)` sclera lift (`+0.10` max, `0.55` blend) + subtle eye micro-clarity. | `[ ]` |
| 9 | **Teeth** | `teeth_whiten` | `u_teeth_strength` | Naturally whitens visible teeth when the mouth is open, without affecting lips or tongue. | Activates inside `mouth_inner_mask` scaled by `u_mouth_open` (`|lm[14].y - lm[13].y|`), targeting desaturated bright pixels (`teeth_chroma * luma`). | `[ ]` |
| 10 | **Dark Circle** | `dark_circle` | `u_dark_circle_strength` | Softens and gently lifts under-eye dark circles without creating pale/hazy patches. | Crescent zones below `u_left_eye` / `u_right_eye` blended toward `surface_blur * (1.0 + 0.14 * dc_safe) + high_pass * 0.06`. | `[ ]` |
| 11 | **Wrinkles** | `wrinkles` | `u_wrinkles_strength` | Softens nasolabial folds (smile lines between nose sides and mouth corners) naturally. | Targeted zones between `u_nose_bridge` and `u_mouth_center` corners blended toward `surface_blur * (1.0 + 0.09 * wr_safe) + high_pass * 0.06`. | `[ ]` |

---

## 3. Next Category After Beauty Sign-Off

Once the **Beauty** tools above are verified on-device, the next category is **Reshape** (`Slim`, `Eyes`, `Nose`, `Chin`, plus FaceUnity-grade additional controls such as `Jaw`, `Forehead`, `Mouth`, `Cheekbone`).
