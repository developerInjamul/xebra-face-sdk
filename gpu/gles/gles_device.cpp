#include "gpu/gles/gles_device.h"

#include <EGL/egl.h>
#include <GLES3/gl3.h>
#include <GLES2/gl2ext.h>

#include <cstring>

#include "core/common/log.h"

#ifndef GL_TIME_ELAPSED_EXT
#define GL_TIME_ELAPSED_EXT 0x88BF
#endif
#ifndef GL_QUERY_RESULT_EXT
#define GL_QUERY_RESULT_EXT 0x8866
#endif
#ifndef GL_QUERY_RESULT_AVAILABLE_EXT
#define GL_QUERY_RESULT_AVAILABLE_EXT 0x8867
#endif
#ifndef GL_TEXTURE_EXTERNAL_OES
#define GL_TEXTURE_EXTERNAL_OES 0x8D65
#endif

namespace far {
namespace gpu {

namespace {

using PFN_glGenQueriesEXT = void(GL_APIENTRY*)(GLsizei, GLuint*);
using PFN_glDeleteQueriesEXT = void(GL_APIENTRY*)(GLsizei, const GLuint*);
using PFN_glBeginQueryEXT = void(GL_APIENTRY*)(GLenum, GLuint);
using PFN_glEndQueryEXT = void(GL_APIENTRY*)(GLenum);
using PFN_glGetQueryObjectuivEXT = void(GL_APIENTRY*)(GLuint, GLenum, GLuint*);
using PFN_glGetQueryObjectui64vEXT = void(GL_APIENTRY*)(GLuint, GLenum, GLuint64*);

PFN_glGenQueriesEXT g_glGenQueriesEXT = nullptr;
PFN_glDeleteQueriesEXT g_glDeleteQueriesEXT = nullptr;
PFN_glBeginQueryEXT g_glBeginQueryEXT = nullptr;
PFN_glEndQueryEXT g_glEndQueryEXT = nullptr;
PFN_glGetQueryObjectuivEXT g_glGetQueryObjectuivEXT = nullptr;
PFN_glGetQueryObjectui64vEXT g_glGetQueryObjectui64vEXT = nullptr;

const char* kIngestVertSrc = R"(#version 300 es
layout(location = 0) in vec2 a_pos;
layout(location = 1) in vec2 a_uv;
uniform mat4 u_tex_matrix;
uniform int u_rotation_degrees;
uniform int u_is_mirrored;
out vec2 v_uv;
void main() {
  gl_Position = vec4(a_pos, 0.0, 1.0);
  vec2 uv = a_uv;
  if (u_is_mirrored != 0) {
    uv.x = 1.0 - uv.x;
  }
  vec2 centered = uv - vec2(0.5);
  vec2 rotated = centered;
  if (u_rotation_degrees == 90) {
    rotated = vec2(centered.y, -centered.x);
  } else if (u_rotation_degrees == 180) {
    rotated = vec2(-centered.x, -centered.y);
  } else if (u_rotation_degrees == 270) {
    rotated = vec2(-centered.y, centered.x);
  }
  uv = rotated + vec2(0.5);
  v_uv = (u_tex_matrix * vec4(uv, 0.0, 1.0)).xy;
}
)";

const char* kIngestOesFragSrc = R"(#version 300 es
#extension GL_OES_EGL_image_external_essl3 : require
precision mediump float;
uniform samplerExternalOES u_external_tex;
in vec2 v_uv;
out vec4 frag_color;
void main() {
  frag_color = texture(u_external_tex, v_uv);
}
)";

const char* kIngest2dFragSrc = R"(#version 300 es
precision mediump float;
uniform sampler2D u_tex;
in vec2 v_uv;
out vec4 frag_color;
void main() {
  frag_color = texture(u_tex, v_uv);
}
)";

const char* kPassthroughVertSrc = R"(#version 300 es
layout(location = 0) in vec2 a_pos;
layout(location = 1) in vec2 a_uv;
out vec2 v_uv;
void main() {
  gl_Position = vec4(a_pos, 0.0, 1.0);
  v_uv = a_uv;
}
)";

const char* kPassthroughFragSrc = R"(#version 300 es
precision mediump float;
uniform sampler2D u_tex;
in vec2 v_uv;
out vec4 frag_color;
void main() {
  frag_color = texture(u_tex, v_uv);
}
)";

const char* kBlurHFragSrc = R"(#version 300 es
precision mediump float;
uniform sampler2D u_tex;
uniform vec2 u_texel_size;
uniform float u_blur_step;
in vec2 v_uv;
out vec4 frag_color;
void main() {
  vec4 center = texture(u_tex, v_uv);
  vec3 sum = center.rgb;
  float wsum = 1.0;
  float step_px = max(u_blur_step, 2.2);
  for (int i = -6; i <= 6; ++i) {
    if (i == 0) continue;
    vec3 s = texture(u_tex, v_uv + vec2(float(i) * step_px * u_texel_size.x, 0.0)).rgb;
    float diff = dot(s - center.rgb, s - center.rgb);
    float w = exp(-diff * 28.0 - float(i * i) * 0.025);
    sum += s * w;
    wsum += w;
  }
  frag_color = vec4(sum / wsum, center.a);
}
)";

const char* kSkinSmoothFragSrc = R"(#version 300 es
precision mediump float;
uniform sampler2D u_tex;
uniform sampler2D u_blur_h_tex;
uniform vec2 u_texel_size;
uniform float u_blur_step;
uniform float u_smooth_strength;
uniform float u_whiten_strength;
uniform float u_rosy_strength;
uniform float u_acne_strength;
uniform float u_clarity_strength;
uniform float u_sharpen_strength;
uniform float u_face_3d_strength;
uniform float u_bright_eye_strength;
uniform float u_teeth_strength;
uniform float u_dark_circle_strength;
uniform float u_wrinkles_strength;
uniform vec2 u_face_center;
uniform vec2 u_face_radii;
uniform vec2 u_left_eye;
uniform vec2 u_right_eye;
uniform float u_eye_radius;
uniform vec2 u_mouth_center;
uniform vec2 u_mouth_radii;
uniform vec2 u_forehead_center;
uniform vec2 u_nose_bridge;
uniform vec2 u_left_cheek;
uniform vec2 u_right_cheek;
uniform float u_mouth_open;
in vec2 v_uv;
out vec4 frag_color;
float ellipse_dist(vec2 p, vec2 c, vec2 r) {
  vec2 d = (p - c) / max(r, vec2(0.0001));
  return length(d);
}
void main() {
  vec4 orig = texture(u_tex, v_uv);
  vec3 blur_center = texture(u_blur_h_tex, v_uv).rgb;
  vec3 sum = blur_center;
  float wsum = 1.0;
  float step_px = max(u_blur_step, 2.2);
  float range_k = mix(28.0, 14.0, u_acne_strength);
  for (int i = -6; i <= 6; ++i) {
    if (i == 0) continue;
    vec3 s = texture(u_blur_h_tex, v_uv + vec2(0.0, float(i) * step_px * u_texel_size.y)).rgb;
    float diff = dot(s - blur_center, s - blur_center);
    float w = exp(-diff * range_k - float(i * i) * 0.025);
    sum += s * w;
    wsum += w;
  }
  vec3 surface_blur = sum / wsum;
  float face_oval = 1.0;
  float feature_protect = 1.0;
  float eye_area = 0.0;
  float eye_sparkle = 0.0;
  float wide_region = 1.0;
  float dark_circle_mask = 0.0;
  float wrinkle_mask = 0.0;
  float face_3d_mask = 0.0;
  float mouth_inner_mask = 0.0;
  if (u_eye_radius > 0.0001) {
    vec2 img_uv = vec2(v_uv.x, 1.0 - v_uv.y);
    face_oval = 1.0 - smoothstep(0.95, 1.32, ellipse_dist(img_uv, u_face_center, u_face_radii));
    float le = smoothstep(0.70, 1.25, length(img_uv - u_left_eye) / u_eye_radius);
    float re = smoothstep(0.70, 1.25, length(img_uv - u_right_eye) / u_eye_radius);
    float lb = smoothstep(0.55, 1.10, ellipse_dist(img_uv, u_left_eye - vec2(0.0, u_eye_radius * 0.85), vec2(u_eye_radius * 1.40, u_eye_radius * 0.42)));
    float rb = smoothstep(0.55, 1.10, ellipse_dist(img_uv, u_right_eye - vec2(0.0, u_eye_radius * 0.85), vec2(u_eye_radius * 1.40, u_eye_radius * 0.42)));
    float mo = smoothstep(0.70, 1.22, ellipse_dist(img_uv, u_mouth_center, u_mouth_radii));
    feature_protect = le * re * lb * rb * mo;
    eye_area = clamp(1.0 - le * re, 0.0, 1.0);
    eye_sparkle = clamp(1.0 - le * re * lb * rb, 0.0, 1.0);
    vec2 neck_center = u_face_center + vec2(0.0, u_face_radii.y * 0.18);
    vec2 neck_radii = u_face_radii * vec2(1.25, 1.45);
    wide_region = 1.0 - smoothstep(0.45, 1.85, ellipse_dist(img_uv, neck_center, neck_radii));

    // Under-eye dark circle zones
    float dc_l = 1.0 - smoothstep(0.25, 1.0, ellipse_dist(img_uv, u_left_eye + vec2(0.0, u_eye_radius * 0.78), vec2(u_eye_radius * 1.05, u_eye_radius * 0.55)));
    float dc_r = 1.0 - smoothstep(0.25, 1.0, ellipse_dist(img_uv, u_right_eye + vec2(0.0, u_eye_radius * 0.78), vec2(u_eye_radius * 1.05, u_eye_radius * 0.55)));
    dark_circle_mask = max(dc_l, dc_r);

    // Nasolabial smile-line zones
    vec2 nl_l = mix(u_nose_bridge + vec2(-u_eye_radius * 0.55, u_eye_radius * 0.55), u_mouth_center + vec2(-u_mouth_radii.x * 0.95, 0.0), 0.5);
    vec2 nl_r = mix(u_nose_bridge + vec2( u_eye_radius * 0.55, u_eye_radius * 0.55), u_mouth_center + vec2( u_mouth_radii.x * 0.95, 0.0), 0.5);
    float wr_l = 1.0 - smoothstep(0.25, 1.0, ellipse_dist(img_uv, nl_l, vec2(u_eye_radius * 0.65, u_eye_radius * 0.95)));
    float wr_r = 1.0 - smoothstep(0.25, 1.0, ellipse_dist(img_uv, nl_r, vec2(u_eye_radius * 0.65, u_eye_radius * 0.95)));
    wrinkle_mask = max(wr_l, wr_r);

    // 3D Face T-zone + cheekbone highlight
    float fh_hi = 1.0 - smoothstep(0.20, 1.0, ellipse_dist(img_uv, u_forehead_center, vec2(u_face_radii.x * 0.42, u_face_radii.y * 0.22)));
    float nb_hi = 1.0 - smoothstep(0.20, 1.0, ellipse_dist(img_uv, u_nose_bridge, vec2(u_eye_radius * 0.35, u_eye_radius * 1.05)));
    float cl_hi = 1.0 - smoothstep(0.20, 1.0, ellipse_dist(img_uv, u_left_cheek, vec2(u_eye_radius * 1.10, u_eye_radius * 0.70)));
    float cr_hi = 1.0 - smoothstep(0.20, 1.0, ellipse_dist(img_uv, u_right_cheek, vec2(u_eye_radius * 1.10, u_eye_radius * 0.70)));
    face_3d_mask = max(max(fh_hi, nb_hi), max(cl_hi, cr_hi)) * feature_protect;

    mouth_inner_mask = (1.0 - smoothstep(0.20, 0.75, ellipse_dist(img_uv, u_mouth_center, u_mouth_radii * 0.78))) * u_mouth_open;
  }

  float fine_amt = clamp(u_smooth_strength, 0.0, 1.0);
  float grain_w = mix(0.18, 0.04, fine_amt);
  vec3 high_pass = clamp(orig.rgb - surface_blur, vec3(-0.015), vec3(0.015));
  vec3 velvet_skin = surface_blur + high_pass * grain_w;
  float smooth_amt = fine_amt * face_oval * feature_protect;
  vec3 out_rgb = mix(orig.rgb, velvet_skin, smooth_amt);

  // Targeted Acne / Blemish / Pore Inpainting (removes dark/red spots & pores without blurring hair/beard)
  if (u_acne_strength > 0.001) {
    float orig_luma = dot(orig.rgb, vec3(0.299, 0.587, 0.114));
    float spot_dark = length(max(surface_blur - orig.rgb, vec3(0.0)));
    float spot_red = max((orig.r - orig.g) - (surface_blur.r - surface_blur.g), 0.0);
    float anomaly = spot_dark + spot_red * 0.9;
    // Acne/pores have moderate local anomaly (0.015..0.18); beard/hair edges have >0.25 and low luma
    float not_hair = smoothstep(0.13, 0.30, orig_luma) * (1.0 - smoothstep(0.18, 0.34, spot_dark));
    float spot_mask = smoothstep(0.015, 0.075, anomaly) * not_hair * face_oval * feature_protect;
    float pore_refine = 0.25 * not_hair * face_oval * feature_protect;
    float acne_blend = clamp((spot_mask * 0.92 + pore_refine) * u_acne_strength, 0.0, 1.0);
    vec3 clean_patch = surface_blur + high_pass * 0.04;
    out_rgb = mix(out_rgb, clean_patch, acne_blend);
  }

  // Gentle Dark Circle & Wrinkle targeted smoothing + natural tone-preserving lift
  if (u_dark_circle_strength > 0.001) {
    float dc_luma = dot(surface_blur, vec3(0.299, 0.587, 0.114));
    float dc_safe = smoothstep(0.05, 0.24, dc_luma);
    vec3 dc_target = surface_blur * (1.0 + 0.14 * dc_safe) + high_pass * 0.06;
    out_rgb = mix(out_rgb, clamp(dc_target, 0.0, 1.0), dark_circle_mask * u_dark_circle_strength * 0.52);
  }
  if (u_wrinkles_strength > 0.001) {
    float wr_luma = dot(surface_blur, vec3(0.299, 0.587, 0.114));
    float wr_safe = smoothstep(0.05, 0.24, wr_luma);
    vec3 wr_target = surface_blur * (1.0 + 0.09 * wr_safe) + high_pass * 0.06;
    out_rgb = mix(out_rgb, clamp(wr_target, 0.0, 1.0), wrinkle_mask * u_wrinkles_strength * 0.50);
  }

  // Subtle positive-only micro-clarity on eyes/brows + Clarity (2D gentle micro-contrast) + 2D HD Sharpen
  vec3 detail_2d = orig.rgb - surface_blur;
  vec3 detail_pos = max(detail_2d, vec3(0.0));
  out_rgb += clamp(detail_pos, vec3(0.0), vec3(0.06)) * (0.20 * eye_sparkle * max(fine_amt, u_whiten_strength));
  if (u_clarity_strength > 0.001) {
    vec3 clarity_delta = clamp(detail_2d, vec3(-0.018), vec3(0.032));
    out_rgb += clarity_delta * (0.45 * u_clarity_strength * mix(0.35, 1.0, face_oval));
  }
  if (u_sharpen_strength > 0.001) {
    vec3 sharp_delta = clamp(detail_pos, vec3(0.0), vec3(0.065));
    out_rgb += sharp_delta * (0.65 * u_sharpen_strength * mix(0.35, 1.0, eye_sparkle));
  }

  // Soft studio fill-light in face shadows
  float luma = dot(out_rgb, vec3(0.299, 0.587, 0.114));
  float shadow_fill = (1.0 - smoothstep(0.10, 0.50, luma)) * smoothstep(0.04, 0.14, luma);
  out_rgb += out_rgb * (0.08 * fine_amt * face_oval * feature_protect * shadow_fill);

  // Gentle FaceUnity-style Whiten: subtle, gradual luminance lift even at 100%, smooth global-to-face transition
  float shadow_lock = smoothstep(0.05, 0.26, luma);
  float lip_keep = 1.0;
  if (u_eye_radius > 0.0001) {
    vec2 img_uv = vec2(v_uv.x, 1.0 - v_uv.y);
    lip_keep = mix(0.65, 1.0, smoothstep(0.70, 1.35, ellipse_dist(img_uv, u_mouth_center, u_mouth_radii)));
  }
  // Smooth global portrait base (0.50) + lit face/skin boost (1.0) -> zero visible mask edge
  float whiten_mask = mix(0.50, 1.0, wide_region) * shadow_lock * lip_keep;
  float whiten_amt = u_whiten_strength * whiten_mask;
  // Subtle single-curve porcelain lift (100% stays natural & crisp, never pure white or milky)
  vec3 soft_bright = pow(max(out_rgb, vec3(0.001)), vec3(1.0 - 0.14 * whiten_amt));
  vec3 final_rgb = mix(out_rgb, soft_bright, 0.85 * whiten_amt);

  // Gentle Rosy: subtle healthy warm-peach glow even at 100%
  if (u_rosy_strength > 0.001) {
    float cheek_l = 1.0 - smoothstep(0.20, 1.0, ellipse_dist(vec2(v_uv.x, 1.0 - v_uv.y), u_left_cheek, vec2(u_eye_radius * 1.40, u_eye_radius * 1.00)));
    float cheek_r = 1.0 - smoothstep(0.20, 1.0, ellipse_dist(vec2(v_uv.x, 1.0 - v_uv.y), u_right_cheek, vec2(u_eye_radius * 1.40, u_eye_radius * 1.00)));
    float cheek_glow = max(cheek_l, cheek_r) * feature_protect;
    float rosy_w = u_rosy_strength * shadow_lock * lip_keep * mix(0.35, 1.0, wide_region) * (0.35 + 0.65 * cheek_glow);
    vec3 rosy_target = final_rgb * vec3(1.03, 0.96, 0.97) + vec3(0.055, 0.010, 0.025);
    final_rgb = mix(final_rgb, clamp(rosy_target, 0.0, 1.0), clamp(rosy_w * 0.45, 0.0, 1.0));
  }

  // 3D Face Stereoscopic Lighting: soft T-zone + cheekbone luminance lift (zero flat washout)
  if (u_face_3d_strength > 0.001) {
    float f3d_amt = u_face_3d_strength * face_3d_mask * shadow_lock;
    vec3 tzone_lift = pow(max(final_rgb, vec3(0.001)), vec3(1.0 - 0.14 * f3d_amt));
    final_rgb = mix(final_rgb, tzone_lift, 0.85 * f3d_amt);
  }

  // Bright Eye: subtle sclera brighten + crisp eye sparkle (never harsh or glowing)
  if (u_bright_eye_strength > 0.001) {
    float sclera_mask = eye_area * smoothstep(0.32, 0.65, luma);
    vec3 eye_bright = min(final_rgb + vec3(0.10, 0.11, 0.12), vec3(1.0));
    final_rgb = mix(final_rgb, eye_bright, sclera_mask * u_bright_eye_strength * 0.55);
    final_rgb += clamp(detail_pos, vec3(0.0), vec3(0.05)) * (0.25 * eye_area * u_bright_eye_strength);
  }

  // Teeth Whitening: gentle natural clean teeth inside open mouth
  if (u_teeth_strength > 0.001) {
    float teeth_chroma = 1.0 - smoothstep(0.03, 0.15, abs(orig.r - orig.b));
    float teeth_mask = mouth_inner_mask * smoothstep(0.28, 0.62, luma) * teeth_chroma;
    float teeth_luma = dot(final_rgb, vec3(0.299, 0.587, 0.114));
    vec3 whiter_teeth = mix(final_rgb, vec3(min(teeth_luma + 0.10, 0.96)), 0.48);
    final_rgb = mix(final_rgb, whiter_teeth, teeth_mask * u_teeth_strength);
  }

  float beauty_on = clamp(max(fine_amt, max(u_whiten_strength, u_rosy_strength)), 0.0, 1.0);
  float final_luma = dot(final_rgb, vec3(0.299, 0.587, 0.114));
  final_rgb = mix(vec3(final_luma), final_rgb, 1.0 + 0.08 * beauty_on * shadow_lock);
  frag_color = vec4(clamp(final_rgb, 0.0, 1.0), orig.a);
}
)";

const char* kFaceReshapeFragSrc = R"(#version 300 es
precision mediump float;
uniform sampler2D u_tex;
uniform vec2 u_face_center;
uniform vec2 u_left_eye;
uniform vec2 u_right_eye;
uniform vec2 u_nose_tip;
uniform vec2 u_chin;
uniform vec2 u_forehead_pt;
uniform vec2 u_mouth_center;
uniform vec2 u_mouth_l;
uniform vec2 u_mouth_r;
uniform float u_face_radius;
uniform float u_aspect;
uniform float u_face_slim;
uniform float u_v_face;
uniform float u_cheekbone;
uniform float u_eye_enlarge;
uniform float u_nose_slim;
uniform float u_chin_length;
uniform float u_forehead_adj;
uniform float u_mouth_size;
uniform float u_smile;
in vec2 v_uv;
out vec4 frag_color;
float quintic_falloff(float k) {
  float t = clamp(k, 0.0, 1.0);
  return t * t * t * (t * (t * 6.0 - 15.0) + 10.0);
}
vec2 enlarge_eye_elliptical(vec2 uv, vec2 center, vec2 right_dir, vec2 up_dir,
                            float rx, float ry, float amount) {
  vec2 d = uv - center;
  float dx = dot(d, right_dir) / max(rx, 0.0001);
  float dy = dot(d, up_dir) / max(ry, 0.0001);
  float dist = sqrt(dx * dx + dy * dy);
  if (dist < 1.0) {
    float w = quintic_falloff(1.0 - dist);
    return uv - d * (amount * 0.28 * w);
  }
  return uv;
}
vec2 pull_toward(vec2 uv, vec2 anchor, vec2 target, float radius, float strength) {
  float dist = length(uv - anchor);
  if (dist < radius && radius > 0.0001) {
    float w = quintic_falloff(1.0 - dist / radius);
    return uv - (target - anchor) * (strength * w);
  }
  return uv;
}
vec2 to_iso(vec2 p, float asp) {
  return vec2(p.x * asp, (1.0 - p.y));
}
void main() {
  float asp = (u_aspect > 0.01) ? u_aspect : 1.0;
  vec2 uv = vec2(v_uv.x * asp, v_uv.y);
  vec2 fc = to_iso(u_face_center, asp);
  vec2 le = to_iso(u_left_eye, asp);
  vec2 re = to_iso(u_right_eye, asp);
  vec2 nt = to_iso(u_nose_tip, asp);
  vec2 ch = to_iso(u_chin, asp);
  vec2 fh = to_iso(u_forehead_pt, asp);
  vec2 mc = to_iso(u_mouth_center, asp);
  vec2 ml = to_iso(u_mouth_l, asp);
  vec2 mr = to_iso(u_mouth_r, asp);
  vec2 axis_v = fh - ch;
  float axis_len = length(axis_v);
  vec2 up_dir = (axis_len > 0.001) ? (axis_v / axis_len) : vec2(0.0, 1.0);
  vec2 right_dir = vec2(up_dir.y, -up_dir.x);
  float R = max(u_face_radius, 0.001);
  if (u_eye_enlarge > 0.001) {
    float eye_w = max(length(re - le) * 0.38, R * 0.19);
    uv = enlarge_eye_elliptical(uv, le, right_dir, up_dir, eye_w, eye_w * 0.78, u_eye_enlarge);
    uv = enlarge_eye_elliptical(uv, re, right_dir, up_dir, eye_w, eye_w * 0.78, u_eye_enlarge);
  }
  if (u_face_slim > 0.001 || u_v_face > 0.001 || u_cheekbone > 0.001 || abs(u_forehead_adj) > 0.001) {
    vec2 rel = (uv - fc) / R;
    float x = dot(rel, right_dir);
    float y = dot(rel, up_dir);
    float hx = sin(clamp(x / 1.02, -1.0, 1.0) * 3.14159265);
    float total_slim = 0.0;
    if (u_face_slim > 0.001) {
      float below_eyes = smoothstep(0.16, -0.06, y);
      float vy = exp(-pow((y + 0.28) / 0.40, 2.0)) * below_eyes;
      total_slim += u_face_slim * 0.090 * vy;
    }
    if (u_v_face > 0.001) {
      float below_mouth = smoothstep(-0.12, -0.34, y);
      float vy = exp(-pow((y + 0.54) / 0.28, 2.0)) * below_mouth;
      total_slim += u_v_face * 0.080 * vy;
    }
    if (u_cheekbone > 0.001) {
      float vy = exp(-pow((y + 0.04) / 0.24, 2.0));
      total_slim += u_cheekbone * 0.105 * vy;
    }
    uv += right_dir * (total_slim * hx * R);
    if (abs(u_forehead_adj) > 0.001) {
      float fx = 1.0 - smoothstep(0.25, 0.95, abs(x));
      float fy = exp(-pow((y - 0.76) / 0.30, 2.0)) * smoothstep(0.28, 0.55, y);
      uv -= up_dir * (u_forehead_adj * 0.14 * R * fx * fy);
    }
  }
  if (u_nose_slim > 0.001) {
    vec2 left_ala = nt - right_dir * (R * 0.14);
    vec2 right_ala = nt + right_dir * (R * 0.14);
    uv = pull_toward(uv, left_ala, nt, R * 0.24, u_nose_slim * 0.32);
    uv = pull_toward(uv, right_ala, nt, R * 0.24, u_nose_slim * 0.32);
  }
  if (abs(u_chin_length) > 0.001) {
    uv = pull_toward(uv, ch, ch - up_dir * (u_chin_length * R * 0.14), R * 0.42, 1.0);
  }
  float mouth_w = max(length(mr - ml), R * 0.28);
  if (abs(u_mouth_size) > 0.001) {
    vec2 dm = uv - mc;
    float m_rad = mouth_w * 0.95;
    float dist = length(dm);
    if (dist < m_rad && m_rad > 0.0001) {
      float w = quintic_falloff(1.0 - dist / m_rad);
      uv -= dm * (u_mouth_size * 0.24 * w);
    }
  }
  if (u_smile > 0.001) {
    float s_rad = mouth_w * 0.48;
    vec2 lift = up_dir * (u_smile * R * 0.095);
    uv = pull_toward(uv, ml, ml + lift, s_rad, 1.0);
    uv = pull_toward(uv, mr, mr + lift, s_rad, 1.0);
  }
  vec2 out_uv = vec2(uv.x / asp, uv.y);
  frag_color = texture(u_tex, clamp(out_uv, vec2(0.0), vec2(1.0)));
}
)";

const char* kSprite2dFragSrc = R"(#version 300 es
precision mediump float;
uniform sampler2D u_tex;
uniform vec2 u_anchor_uv;
uniform vec2 u_size_uv;
uniform float u_opacity;
uniform float u_roll_rad;
uniform vec4 u_tint_rgba;
in vec2 v_uv;
out vec4 frag_color;
float sd_star5(vec2 p, float r, float rf) {
  const vec2 k1 = vec2(0.809016994375, -0.587785252292);
  const vec2 k2 = vec2(-k1.x, k1.y);
  p.x = abs(p.x);
  p -= 2.0 * max(dot(k1, p), 0.0) * k1;
  p -= 2.0 * max(dot(k2, p), 0.0) * k2;
  p.x = abs(p.x);
  p.y -= r;
  vec2 ba = rf * vec2(-k1.y, k1.x) - vec2(0.0, 1.0);
  float h = clamp(dot(p, ba) / dot(ba, ba), 0.0, r);
  return length(p - ba * h) * sign(p.y * ba.x - p.x * ba.y);
}
void main() {
  vec4 bg = texture(u_tex, v_uv);
  vec2 img_uv = vec2(v_uv.x, 1.0 - v_uv.y);
  vec2 d = (img_uv - u_anchor_uv) / max(u_size_uv, vec2(0.001));
  d.y *= 1.7778;
  d.y = -d.y;
  float c = cos(u_roll_rad);
  float s = sin(u_roll_rad);
  d = vec2(c * d.x - s * d.y, s * d.x + c * d.y);
  float d_main = sd_star5(d, 0.72, 0.45);
  float d_left = sd_star5(d - vec2(-0.95, -0.15), 0.34, 0.45);
  float d_right = sd_star5(d - vec2(0.95, -0.15), 0.34, 0.45);
  float dist = min(d_main, min(d_left, d_right));
  float fill = 1.0 - smoothstep(-0.04, 0.04, dist);
  float rim = (1.0 - smoothstep(0.0, 0.08, abs(dist))) * 0.9;
  float glow = exp(-max(dist, 0.0) * 4.5) * 0.45;
  vec3 star_col = mix(u_tint_rgba.rgb, vec3(1.0, 0.98, 0.85), rim);
  float alpha = clamp((fill + glow) * u_opacity, 0.0, 1.0);
  frag_color = vec4(mix(bg.rgb, star_col, alpha), bg.a);
}
)";

const char* kMakeupFragSrc = R"(#version 300 es
precision mediump float;
uniform sampler2D u_tex;
uniform vec2 u_mouth_center;
uniform vec2 u_mouth_radii;
uniform vec2 u_left_eye;
uniform vec2 u_right_eye;
uniform float u_eye_radius;
uniform vec4 u_color_rgba;
uniform float u_opacity;
uniform float u_aspect;
uniform int u_mode;
uniform int u_skip_lip;
in vec2 v_uv;
out vec4 frag_color;
float ellipse_dist(vec2 p, vec2 c, vec2 r) {
  return length((p - c) / max(r, vec2(0.0001)));
}
vec3 apply_iris_and_liner(vec2 img_uv, vec2 eye_c, float eye_r, vec3 rgb, float op, float side, float inv_asp) {
  vec2 d = (img_uv - eye_c) / max(eye_r, 0.001);
  d.y *= inv_asp;
  float eye_open = length(vec2(d.x * 0.72, d.y * 1.45));
  float in_eye = 1.0 - smoothstep(0.58, 0.82, eye_open);
  float r = length(d);
  float iris_ring = (1.0 - smoothstep(0.28, 0.39, r)) * smoothstep(0.11, 0.16, r) * in_eye;
  float limbal = (1.0 - smoothstep(0.0, 0.045, abs(r - 0.34))) * in_eye;
  float catchlight = (1.0 - smoothstep(0.035, 0.08, length(d - vec2(0.11, -0.10)))) * in_eye;
  vec3 iris_col = mix(vec3(0.42, 0.24, 0.16), u_color_rgba.rgb * 0.85, 0.45);
  rgb = mix(rgb, mix(rgb, iris_col, 0.58), iris_ring * op);
  rgb = mix(rgb, vec3(0.06, 0.03, 0.04), limbal * 0.45 * op);
  rgb = mix(rgb, vec3(1.0, 0.98, 0.98), catchlight * 0.55 * op);
  // Crisp, thin upper eyelid lash-line
  vec2 liner_p = d - vec2(side * 0.12, -0.25);
  float liner_dist = length(vec2(liner_p.x * 0.46, liner_p.y * 4.5));
  float liner = (1.0 - smoothstep(0.42, 0.82, liner_dist)) * step(-0.48, d.y) * step(d.y, -0.08);
  rgb = mix(rgb, vec3(0.05, 0.04, 0.06), liner * 0.42 * op);
  return rgb;
}
void main() {
  vec4 bg = texture(u_tex, v_uv);
  vec2 img_uv = vec2(v_uv.x, 1.0 - v_uv.y);
  float inv_asp = (u_aspect > 0.01) ? (1.0 / u_aspect) : 1.7778;
  vec2 mp = (img_uv - u_mouth_center) / max(u_mouth_radii, vec2(0.001));
  float upper_l = length((mp - vec2(-0.28, -0.18)) / vec2(0.55, 0.42));
  float upper_r = length((mp - vec2( 0.28, -0.18)) / vec2(0.55, 0.42));
  float lower = length((mp - vec2(0.0, 0.22)) / vec2(0.82, 0.55));
  float lip_dist = min(min(upper_l, upper_r), lower);
  float lip_mask = 1.0 - smoothstep(0.65, 1.08, lip_dist);
  float gloss = (1.0 - smoothstep(0.0, 0.45, length((mp - vec2(0.0, 0.28)) / vec2(0.45, 0.18)))) * 0.22;
  float iod = max(length(u_right_eye - u_left_eye), 0.08);
  vec2 blush_l_pos = u_left_eye + vec2(-iod * 0.14, iod * 0.52);
  vec2 blush_r_pos = u_right_eye + vec2(iod * 0.14, iod * 0.52);
  float blush_l = exp(-pow(ellipse_dist(img_uv, blush_l_pos, vec2(iod * 0.34, iod * 0.24)), 2.0) * 2.2);
  float blush_r = exp(-pow(ellipse_dist(img_uv, blush_r_pos, vec2(iod * 0.34, iod * 0.24)), 2.0) * 2.2);
  float blush_mask = max(blush_l, blush_r) * 0.28;
  vec3 blush_tint = mix(vec3(0.94, 0.48, 0.54), u_color_rgba.rgb, 0.35);
  vec3 out_rgb = bg.rgb;
  out_rgb = apply_iris_and_liner(img_uv, u_left_eye, u_eye_radius, out_rgb, u_opacity, -1.0, inv_asp);
  out_rgb = apply_iris_and_liner(img_uv, u_right_eye, u_eye_radius, out_rgb, u_opacity, 1.0, inv_asp);
  out_rgb = mix(out_rgb, out_rgb * (1.0 - blush_mask * u_opacity * 0.15) + blush_tint * (blush_mask * u_opacity * 0.55), blush_mask * u_opacity);
  if (u_skip_lip == 0) {
    vec3 lip_color = mix(out_rgb, out_rgb * u_color_rgba.rgb * 1.15 + u_color_rgba.rgb * 0.30, 0.72) + vec3(gloss);
    out_rgb = mix(out_rgb, lip_color, lip_mask * u_opacity * 0.70);
  }
  frag_color = vec4(clamp(out_rgb, 0.0, 1.0), bg.a);
}
)";

const char* kMeshVertSrc = R"(#version 300 es
layout(location = 0) in vec2 a_pos;
layout(location = 1) in vec2 a_uv;
layout(location = 2) in float a_alpha;
out vec2 v_uv;
out float v_alpha;
void main() {
  gl_Position = vec4(a_pos, 0.0, 1.0);
  v_uv = a_uv;
  v_alpha = a_alpha;
}
)";

const char* kLipMeshFragSrc = R"(#version 300 es
precision mediump float;
uniform sampler2D u_tex;
uniform vec4 u_color_rgba;
uniform float u_opacity;
in vec2 v_uv;
in float v_alpha;
out vec4 frag_color;
void main() {
  vec3 bg = texture(u_tex, v_uv).rgb;
  float luma = dot(bg, vec3(0.299, 0.587, 0.114));
  // Luminance-preserving soft-light + multiply lip tint so natural lip creases remain visible
  vec3 tinted = bg * mix(vec3(1.0), u_color_rgba.rgb * 1.25, 0.75) + u_color_rgba.rgb * (0.28 * luma);
  float feather = smoothstep(0.0, 0.85, v_alpha);
  float alpha = clamp(u_opacity * 0.74 * feather, 0.0, 1.0);
  frag_color = vec4(clamp(tinted, 0.0, 1.0), alpha);
}
)";

const char* kAccessory3dFragSrc = R"(#version 300 es
precision mediump float;
uniform sampler2D u_tex;
uniform vec2 u_anchor_uv;
uniform float u_scale;
uniform float u_opacity;
uniform float u_roll_rad;
uniform int u_depth_occlusion;
in vec2 v_uv;
out vec4 frag_color;
float sd_round_box(vec2 p, vec2 b, float r) {
  vec2 q = abs(p) - b + vec2(r);
  return length(max(q, 0.0)) + min(max(q.x, q.y), 0.0) - r;
}
void main() {
  vec4 bg = texture(u_tex, v_uv);
  vec2 img_uv = vec2(v_uv.x, 1.0 - v_uv.y);
  vec2 p = (img_uv - u_anchor_uv) / max(0.22 * u_scale, 0.001);
  p.y *= 1.7778;
  float c = cos(u_roll_rad);
  float s = sin(u_roll_rad);
  p = vec2(c * p.x - s * p.y, s * p.x + c * p.y);
  float lens_l = sd_round_box(p - vec2(-0.52, 0.0), vec2(0.38, 0.25), 0.12);
  float lens_r = sd_round_box(p - vec2( 0.52, 0.0), vec2(0.38, 0.25), 0.12);
  float lenses = min(lens_l, lens_r);
  float bridge = sd_round_box(p - vec2(0.0, -0.06), vec2(0.18, 0.032), 0.015);
  float top_bar = sd_round_box(p - vec2(0.0, -0.22), vec2(0.62, 0.025), 0.012);
  float arm_l = sd_round_box(p - vec2(-0.98, -0.06), vec2(0.10, 0.028), 0.01);
  float arm_r = sd_round_box(p - vec2( 0.98, -0.06), vec2(0.10, 0.028), 0.01);
  float frame_parts = min(min(bridge, top_bar), min(arm_l, arm_r));
  float lens_fill = 1.0 - smoothstep(-0.02, 0.02, lenses);
  float frame_rim = 1.0 - smoothstep(0.0, 0.045, abs(lenses));
  float bars = 1.0 - smoothstep(-0.02, 0.02, frame_parts);
  float grad = clamp(0.5 - p.y * 1.6, 0.0, 1.0);
  float shine = smoothstep(0.11, 0.0, abs((p.x + p.y * 0.7) - 0.45)) * lens_fill * 0.30 +
                smoothstep(0.11, 0.0, abs((p.x + p.y * 0.7) + 0.55)) * lens_fill * 0.30;
  vec3 lens_top = vec3(0.04, 0.06, 0.12);
  vec3 lens_bot = vec3(0.14, 0.22, 0.32);
  vec3 tint_color = mix(lens_bot, lens_top, grad) + vec3(0.30, 0.75, 1.0) * shine;
  vec3 rim_color = vec3(0.20, 0.88, 1.0);
  vec3 out_rgb = bg.rgb;
  out_rgb = mix(out_rgb, tint_color, lens_fill * (0.45 + 0.35 * grad) * u_opacity);
  out_rgb = mix(out_rgb, rim_color, max(frame_rim, bars) * 0.94 * u_opacity);
  frag_color = vec4(out_rgb, bg.a);
}
)";

GLuint CompileShader(GLenum type, const char* src) {
  GLuint shader = glCreateShader(type);
  if (shader == 0u) {
    return 0u;
  }
  glShaderSource(shader, 1, &src, nullptr);
  glCompileShader(shader);
  GLint ok = GL_FALSE;
  glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
  if (ok != GL_TRUE) {
    char log_buf[512];
    glGetShaderInfoLog(shader, sizeof(log_buf), nullptr, log_buf);
    FAR_LOG_ERROR("GLES", "Shader compile failed: %s", log_buf);
    glDeleteShader(shader);
    return 0u;
  }
  return shader;
}

GLuint LinkProgram(const char* vert_src, const char* frag_src) {
  GLuint vs = CompileShader(GL_VERTEX_SHADER, vert_src);
  GLuint fs = CompileShader(GL_FRAGMENT_SHADER, frag_src);
  if (vs == 0u || fs == 0u) {
    if (vs != 0u) glDeleteShader(vs);
    if (fs != 0u) glDeleteShader(fs);
    return 0u;
  }

  GLuint prog = glCreateProgram();
  glAttachShader(prog, vs);
  glAttachShader(prog, fs);
  glLinkProgram(prog);
  glDeleteShader(vs);
  glDeleteShader(fs);

  GLint ok = GL_FALSE;
  glGetProgramiv(prog, GL_LINK_STATUS, &ok);
  if (ok != GL_TRUE) {
    char log_buf[512];
    glGetProgramInfoLog(prog, sizeof(log_buf), nullptr, log_buf);
    FAR_LOG_ERROR("GLES", "Program link failed: %s", log_buf);
    glDeleteProgram(prog);
    return 0u;
  }
  return prog;
}

bool LoadTimerQueryProcs() {
  const char* exts = reinterpret_cast<const char*>(glGetString(GL_EXTENSIONS));
  if (exts == nullptr || std::strstr(exts, "GL_EXT_disjoint_timer_query") == nullptr) {
    return false;
  }
  g_glGenQueriesEXT = reinterpret_cast<PFN_glGenQueriesEXT>(eglGetProcAddress("glGenQueriesEXT"));
  g_glDeleteQueriesEXT =
      reinterpret_cast<PFN_glDeleteQueriesEXT>(eglGetProcAddress("glDeleteQueriesEXT"));
  g_glBeginQueryEXT = reinterpret_cast<PFN_glBeginQueryEXT>(eglGetProcAddress("glBeginQueryEXT"));
  g_glEndQueryEXT = reinterpret_cast<PFN_glEndQueryEXT>(eglGetProcAddress("glEndQueryEXT"));
  g_glGetQueryObjectuivEXT =
      reinterpret_cast<PFN_glGetQueryObjectuivEXT>(eglGetProcAddress("glGetQueryObjectuivEXT"));
  g_glGetQueryObjectui64vEXT =
      reinterpret_cast<PFN_glGetQueryObjectui64vEXT>(eglGetProcAddress("glGetQueryObjectui64vEXT"));

  return g_glGenQueriesEXT && g_glDeleteQueriesEXT && g_glBeginQueryEXT && g_glEndQueryEXT &&
         g_glGetQueryObjectuivEXT && g_glGetQueryObjectui64vEXT;
}

}  // namespace

GlesDevice::~GlesDevice() { ReleaseGpuResources(); }

Status GlesDevice::Initialize() {
  if (initialized_) {
    return Status::Ok();
  }

  glGenFramebuffers(1, &fbo_);
  glGenVertexArrays(1, &quad_vao_);
  glGenBuffers(1, &quad_vbo_);

  static constexpr float kQuadVertices[] = {
      // pos (x, y),   uv (u, v)
      -1.0f, -1.0f, 0.0f, 0.0f, 1.0f, -1.0f, 1.0f, 0.0f,
      -1.0f, 1.0f,  0.0f, 1.0f, 1.0f, 1.0f,  1.0f, 1.0f,
  };

  glBindVertexArray(quad_vao_);
  glBindBuffer(GL_ARRAY_BUFFER, quad_vbo_);
  glBufferData(GL_ARRAY_BUFFER, sizeof(kQuadVertices), kQuadVertices, GL_STATIC_DRAW);
  glEnableVertexAttribArray(0);
  glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float), nullptr);
  glEnableVertexAttribArray(1);
  glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(float),
                        reinterpret_cast<const void*>(2 * sizeof(float)));
  glBindVertexArray(0);
  glBindBuffer(GL_ARRAY_BUFFER, 0);

  glGenVertexArrays(1, &mesh_vao_);
  glGenBuffers(1, &mesh_vbo_);
  glGenBuffers(1, &mesh_ibo_);
  glBindVertexArray(mesh_vao_);
  glBindBuffer(GL_ARRAY_BUFFER, mesh_vbo_);
  glEnableVertexAttribArray(0);
  glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 5 * sizeof(float), nullptr);
  glEnableVertexAttribArray(1);
  glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 5 * sizeof(float),
                        reinterpret_cast<const void*>(2 * sizeof(float)));
  glEnableVertexAttribArray(2);
  glVertexAttribPointer(2, 1, GL_FLOAT, GL_FALSE, 5 * sizeof(float),
                        reinterpret_cast<const void*>(4 * sizeof(float)));
  glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, mesh_ibo_);
  glBindVertexArray(0);
  glBindBuffer(GL_ARRAY_BUFFER, 0);
  glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);

  ingest_oes_program_ = LinkProgram(kIngestVertSrc, kIngestOesFragSrc);
  ingest_2d_program_ = LinkProgram(kIngestVertSrc, kIngest2dFragSrc);
  passthrough_program_ = LinkProgram(kPassthroughVertSrc, kPassthroughFragSrc);
  beauty_blur_h_program_ = LinkProgram(kPassthroughVertSrc, kBlurHFragSrc);
  beauty_smooth_program_ = LinkProgram(kPassthroughVertSrc, kSkinSmoothFragSrc);
  face_reshape_program_ = LinkProgram(kPassthroughVertSrc, kFaceReshapeFragSrc);
  sprite2d_program_ = LinkProgram(kPassthroughVertSrc, kSprite2dFragSrc);
  makeup_program_ = LinkProgram(kPassthroughVertSrc, kMakeupFragSrc);
  lip_mesh_program_ = LinkProgram(kMeshVertSrc, kLipMeshFragSrc);
  accessory3d_program_ = LinkProgram(kPassthroughVertSrc, kAccessory3dFragSrc);

  if (ingest_2d_program_ == 0u || passthrough_program_ == 0u || beauty_blur_h_program_ == 0u ||
      beauty_smooth_program_ == 0u || face_reshape_program_ == 0u || sprite2d_program_ == 0u ||
      makeup_program_ == 0u || lip_mesh_program_ == 0u || accessory3d_program_ == 0u) {
    ReleaseGpuResources();
    return Status::GpuError("Failed to compile core GLES shaders");
  }

  timer_query_supported_ = LoadTimerQueryProcs();
  initialized_ = true;
  FAR_LOG_INFO("GLES", "GlesDevice initialized (timer_query=%d)", timer_query_supported_ ? 1 : 0);
  return Status::Ok();
}

void GlesDevice::ReleaseGpuResources() {
  pool_.Clear();

  if (timer_query_supported_ && g_glDeleteQueriesEXT) {
    for (auto& kv : timers_) {
      if (kv.second.query_ids[0] != 0u) {
        g_glDeleteQueriesEXT(2, kv.second.query_ids);
      }
    }
  }
  timers_.clear();

  if (ingest_oes_program_ != 0u) {
    glDeleteProgram(ingest_oes_program_);
    ingest_oes_program_ = 0u;
  }
  if (ingest_2d_program_ != 0u) {
    glDeleteProgram(ingest_2d_program_);
    ingest_2d_program_ = 0u;
  }
  if (passthrough_program_ != 0u) {
    glDeleteProgram(passthrough_program_);
    passthrough_program_ = 0u;
  }
  if (beauty_blur_h_program_ != 0u) {
    glDeleteProgram(beauty_blur_h_program_);
    beauty_blur_h_program_ = 0u;
  }
  if (beauty_smooth_program_ != 0u) {
    glDeleteProgram(beauty_smooth_program_);
    beauty_smooth_program_ = 0u;
  }
  if (face_reshape_program_ != 0u) {
    glDeleteProgram(face_reshape_program_);
    face_reshape_program_ = 0u;
  }
  if (sprite2d_program_ != 0u) {
    glDeleteProgram(sprite2d_program_);
    sprite2d_program_ = 0u;
  }
  if (makeup_program_ != 0u) {
    glDeleteProgram(makeup_program_);
    makeup_program_ = 0u;
  }
  if (lip_mesh_program_ != 0u) {
    glDeleteProgram(lip_mesh_program_);
    lip_mesh_program_ = 0u;
  }
  if (accessory3d_program_ != 0u) {
    glDeleteProgram(accessory3d_program_);
    accessory3d_program_ = 0u;
  }
  if (mesh_ibo_ != 0u) {
    glDeleteBuffers(1, &mesh_ibo_);
    mesh_ibo_ = 0u;
  }
  if (mesh_vbo_ != 0u) {
    glDeleteBuffers(1, &mesh_vbo_);
    mesh_vbo_ = 0u;
  }
  if (mesh_vao_ != 0u) {
    glDeleteVertexArrays(1, &mesh_vao_);
    mesh_vao_ = 0u;
  }
  if (quad_vbo_ != 0u) {
    glDeleteBuffers(1, &quad_vbo_);
    quad_vbo_ = 0u;
  }
  if (quad_vao_ != 0u) {
    glDeleteVertexArrays(1, &quad_vao_);
    quad_vao_ = 0u;
  }
  if (fbo_ != 0u) {
    glDeleteFramebuffers(1, &fbo_);
    fbo_ = 0u;
  }
  initialized_ = false;
}

Result<TextureHandle> GlesDevice::CreateTexture(const TextureDesc& desc) {
  return pool_.Acquire(desc);
}

void GlesDevice::DestroyTexture(TextureHandle handle) { pool_.Release(handle); }

Result<TextureHandle> GlesDevice::AcquirePooledTexture(const TextureDesc& desc) {
  return pool_.Acquire(desc);
}

void GlesDevice::ReleasePooledTexture(TextureHandle handle) { pool_.Release(handle); }

Status GlesDevice::BeginPass(const RenderPassDesc& desc) {
  if (!initialized_) {
    return Status::NotInitialized("GlesDevice not initialized");
  }

  active_pass_name_ = desc.debug_name ? desc.debug_name : "Pass";
  BeginTimer(active_pass_name_.c_str());

  if (desc.color_target.IsValid()) {
    glBindFramebuffer(GL_FRAMEBUFFER, fbo_);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D,
                           static_cast<GLuint>(desc.color_target.id), 0);
    glViewport(0, 0, static_cast<GLsizei>(desc.color_target.width),
               static_cast<GLsizei>(desc.color_target.height));
  } else {
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
  }

  if (desc.clear_color) {
    glClearColor(desc.clear_rgba[0], desc.clear_rgba[1], desc.clear_rgba[2], desc.clear_rgba[3]);
    glClear(GL_COLOR_BUFFER_BIT);
  }

  return Status::Ok();
}

Status GlesDevice::EndPass() {
  if (!initialized_) {
    return Status::NotInitialized("GlesDevice not initialized");
  }
  glBindFramebuffer(GL_FRAMEBUFFER, 0);
  if (!active_pass_name_.empty()) {
    EndTimer(active_pass_name_.c_str());
    active_pass_name_.clear();
  }
  return Status::Ok();
}

Status GlesDevice::DrawIngest(const IngestParams& params) {
  if (!initialized_) {
    return Status::NotInitialized("GlesDevice not initialized");
  }

  const GLuint prog = params.is_external_oes ? ingest_oes_program_ : ingest_2d_program_;
  if (prog == 0u) {
    return Status::GpuError("Ingest shader program unavailable");
  }

  RenderPassDesc pass;
  pass.debug_name = "Ingest";
  pass.color_target = params.target;
  Status st = BeginPass(pass);
  if (!st.ok()) {
    return st;
  }

  glUseProgram(prog);
  glUniformMatrix4fv(glGetUniformLocation(prog, "u_tex_matrix"), 1, GL_FALSE,
                     params.transform_matrix);
  glUniform1i(glGetUniformLocation(prog, "u_rotation_degrees"), params.rotation_degrees);
  glUniform1i(glGetUniformLocation(prog, "u_is_mirrored"), params.is_mirrored ? 1 : 0);

  glActiveTexture(GL_TEXTURE0);
  const GLenum target_type = params.is_external_oes ? GL_TEXTURE_EXTERNAL_OES : GL_TEXTURE_2D;
  glBindTexture(target_type, static_cast<GLuint>(params.source.id));
  glUniform1i(glGetUniformLocation(prog, params.is_external_oes ? "u_external_tex" : "u_tex"), 0);

  glBindVertexArray(quad_vao_);
  glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
  glBindVertexArray(0);
  glBindTexture(target_type, 0);
  glUseProgram(0);

  return EndPass();
}

Status GlesDevice::DrawPassthrough(TextureHandle source, TextureHandle target) {
  if (!initialized_) {
    return Status::NotInitialized("GlesDevice not initialized");
  }

  RenderPassDesc pass;
  pass.debug_name = "Passthrough";
  pass.color_target = target;
  Status st = BeginPass(pass);
  if (!st.ok()) {
    return st;
  }

  glUseProgram(passthrough_program_);
  glActiveTexture(GL_TEXTURE0);
  glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(source.id));
  glUniform1i(glGetUniformLocation(passthrough_program_, "u_tex"), 0);

  glBindVertexArray(quad_vao_);
  glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
  glBindVertexArray(0);
  glBindTexture(GL_TEXTURE_2D, 0);
  glUseProgram(0);

  return EndPass();
}

Status GlesDevice::DrawBeautySmooth(const BeautySmoothParams& params) {
  if (!initialized_) {
    return Status::NotInitialized("GlesDevice not initialized");
  }

  TextureDesc tmp_desc;
  tmp_desc.width = params.target.width;
  tmp_desc.height = params.target.height;
  tmp_desc.format = TextureFormat::RGBA8;
  tmp_desc.usage_flags = static_cast<uint32_t>(TextureUsage::Sampled) |
                         static_cast<uint32_t>(TextureUsage::RenderTarget);
  Result<TextureHandle> tmp_res = pool_.Acquire(tmp_desc);
  if (!tmp_res.ok()) {
    return tmp_res.status();
  }
  const TextureHandle blur_h_tex = tmp_res.value();

  const float inv_w =
      params.source.width > 0u ? (1.0f / static_cast<float>(params.source.width)) : 0.0f;
  const float inv_h =
      params.source.height > 0u ? (1.0f / static_cast<float>(params.source.height)) : 0.0f;

  // Pass A: Horizontal 9-tap Surface Blur -> blur_h_tex
  RenderPassDesc pass_a;
  pass_a.debug_name = "BeautyBlurH";
  pass_a.color_target = blur_h_tex;
  Status st_a = BeginPass(pass_a);
  if (!st_a.ok()) {
    pool_.Release(blur_h_tex);
    return st_a;
  }
  const float blur_step = (params.eye_radius > 0.0001f)
                            ? std::fmin(std::fmax(params.eye_radius * 55.0f, 2.2f), 4.2f)
                            : 2.8f;

  glUseProgram(beauty_blur_h_program_);
  glActiveTexture(GL_TEXTURE0);
  glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(params.source.id));
  glUniform1i(glGetUniformLocation(beauty_blur_h_program_, "u_tex"), 0);
  glUniform2f(glGetUniformLocation(beauty_blur_h_program_, "u_texel_size"), inv_w, inv_h);
  glUniform1f(glGetUniformLocation(beauty_blur_h_program_, "u_blur_step"), blur_step);
  glBindVertexArray(quad_vao_);
  glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
  glBindVertexArray(0);
  glBindTexture(GL_TEXTURE_2D, 0);
  glUseProgram(0);
  EndPass();

  // Pass B: Vertical 9-tap Surface Blur + YCbCr Skin Gate + High-Pass + Studio LUT -> params.target
  RenderPassDesc pass;
  pass.debug_name = "BeautySmooth";
  pass.color_target = params.target;
  Status st = BeginPass(pass);
  if (!st.ok()) {
    pool_.Release(blur_h_tex);
    return st;
  }

  glUseProgram(beauty_smooth_program_);
  glActiveTexture(GL_TEXTURE0);
  glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(params.source.id));
  glUniform1i(glGetUniformLocation(beauty_smooth_program_, "u_tex"), 0);
  glActiveTexture(GL_TEXTURE1);
  glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(blur_h_tex.id));
  glUniform1i(glGetUniformLocation(beauty_smooth_program_, "u_blur_h_tex"), 1);

  glUniform2f(glGetUniformLocation(beauty_smooth_program_, "u_texel_size"), inv_w, inv_h);
  glUniform1f(glGetUniformLocation(beauty_smooth_program_, "u_blur_step"), blur_step);
  glUniform1f(glGetUniformLocation(beauty_smooth_program_, "u_smooth_strength"),
              params.smooth_strength);
  glUniform1f(glGetUniformLocation(beauty_smooth_program_, "u_whiten_strength"),
              params.whiten_strength);
  glUniform1f(glGetUniformLocation(beauty_smooth_program_, "u_rosy_strength"),
              params.rosy_strength);
  glUniform1f(glGetUniformLocation(beauty_smooth_program_, "u_acne_strength"),
              params.acne_strength);
  glUniform1f(glGetUniformLocation(beauty_smooth_program_, "u_clarity_strength"),
              params.clarity_strength);
  glUniform1f(glGetUniformLocation(beauty_smooth_program_, "u_sharpen_strength"),
              params.sharpen_strength);
  glUniform1f(glGetUniformLocation(beauty_smooth_program_, "u_face_3d_strength"),
              params.face_3d_strength);
  glUniform1f(glGetUniformLocation(beauty_smooth_program_, "u_bright_eye_strength"),
              params.bright_eye_strength);
  glUniform1f(glGetUniformLocation(beauty_smooth_program_, "u_teeth_strength"),
              params.teeth_strength);
  glUniform1f(glGetUniformLocation(beauty_smooth_program_, "u_dark_circle_strength"),
              params.dark_circle_strength);
  glUniform1f(glGetUniformLocation(beauty_smooth_program_, "u_wrinkles_strength"),
              params.wrinkles_strength);
  glUniform2fv(glGetUniformLocation(beauty_smooth_program_, "u_face_center"), 1,
               params.face_center);
  glUniform2fv(glGetUniformLocation(beauty_smooth_program_, "u_face_radii"), 1, params.face_radii);
  glUniform2fv(glGetUniformLocation(beauty_smooth_program_, "u_left_eye"), 1, params.left_eye);
  glUniform2fv(glGetUniformLocation(beauty_smooth_program_, "u_right_eye"), 1, params.right_eye);
  glUniform1f(glGetUniformLocation(beauty_smooth_program_, "u_eye_radius"), params.eye_radius);
  glUniform2fv(glGetUniformLocation(beauty_smooth_program_, "u_mouth_center"), 1,
               params.mouth_center);
  glUniform2fv(glGetUniformLocation(beauty_smooth_program_, "u_mouth_radii"), 1,
               params.mouth_radii);
  glUniform2fv(glGetUniformLocation(beauty_smooth_program_, "u_forehead_center"), 1,
               params.forehead_center);
  glUniform2fv(glGetUniformLocation(beauty_smooth_program_, "u_nose_bridge"), 1,
               params.nose_bridge);
  glUniform2fv(glGetUniformLocation(beauty_smooth_program_, "u_left_cheek"), 1, params.left_cheek);
  glUniform2fv(glGetUniformLocation(beauty_smooth_program_, "u_right_cheek"), 1,
               params.right_cheek);
  glUniform1f(glGetUniformLocation(beauty_smooth_program_, "u_mouth_open"), params.mouth_open);

  glBindVertexArray(quad_vao_);
  glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
  glBindVertexArray(0);
  glActiveTexture(GL_TEXTURE1);
  glBindTexture(GL_TEXTURE_2D, 0);
  glActiveTexture(GL_TEXTURE0);
  glBindTexture(GL_TEXTURE_2D, 0);
  glUseProgram(0);
  EndPass();

  pool_.Release(blur_h_tex);
  return Status::Ok();
}

Status GlesDevice::DrawFaceReshape(const FaceReshapeParams& params) {
  if (!initialized_) {
    return Status::NotInitialized("GlesDevice not initialized");
  }
  RenderPassDesc pass;
  pass.debug_name = "FaceReshape";
  pass.color_target = params.target;
  Status st = BeginPass(pass);
  if (!st.ok()) {
    return st;
  }

  if (params.mesh_vertices != nullptr && params.mesh_vertex_count > 0u &&
      params.mesh_indices != nullptr && params.mesh_index_count > 0u) {
    glUseProgram(passthrough_program_);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(params.source.id));
    glUniform1i(glGetUniformLocation(passthrough_program_, "u_tex"), 0);

    glBindVertexArray(mesh_vao_);
    glBindBuffer(GL_ARRAY_BUFFER, mesh_vbo_);
    glBufferData(GL_ARRAY_BUFFER,
                 static_cast<GLsizeiptr>(params.mesh_vertex_count * 5u * sizeof(float)),
                 params.mesh_vertices, GL_STREAM_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, mesh_ibo_);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER,
                 static_cast<GLsizeiptr>(params.mesh_index_count * sizeof(uint16_t)),
                 params.mesh_indices, GL_STREAM_DRAW);
    glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(params.mesh_index_count),
                   GL_UNSIGNED_SHORT, nullptr);
    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindTexture(GL_TEXTURE_2D, 0);
    glUseProgram(0);
    return EndPass();
  }

  glUseProgram(face_reshape_program_);
  glActiveTexture(GL_TEXTURE0);
  glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(params.source.id));
  glUniform1i(glGetUniformLocation(face_reshape_program_, "u_tex"), 0);
  glUniform2fv(glGetUniformLocation(face_reshape_program_, "u_face_center"), 1, params.face_center);
  glUniform2fv(glGetUniformLocation(face_reshape_program_, "u_left_eye"), 1, params.left_eye);
  glUniform2fv(glGetUniformLocation(face_reshape_program_, "u_right_eye"), 1, params.right_eye);
  glUniform2fv(glGetUniformLocation(face_reshape_program_, "u_nose_tip"), 1, params.nose_tip);
  glUniform2fv(glGetUniformLocation(face_reshape_program_, "u_chin"), 1, params.chin);
  glUniform2fv(glGetUniformLocation(face_reshape_program_, "u_forehead_pt"), 1, params.forehead_pt);
  glUniform2fv(glGetUniformLocation(face_reshape_program_, "u_mouth_center"), 1, params.mouth_center);
  glUniform2fv(glGetUniformLocation(face_reshape_program_, "u_mouth_l"), 1, params.mouth_l);
  glUniform2fv(glGetUniformLocation(face_reshape_program_, "u_mouth_r"), 1, params.mouth_r);
  glUniform1f(glGetUniformLocation(face_reshape_program_, "u_face_radius"), params.face_radius);
  const float aspect =
      params.target.height > 0u
          ? (static_cast<float>(params.target.width) / static_cast<float>(params.target.height))
          : 1.0f;
  glUniform1f(glGetUniformLocation(face_reshape_program_, "u_aspect"), aspect);
  glUniform1f(glGetUniformLocation(face_reshape_program_, "u_face_slim"), params.face_slim);
  glUniform1f(glGetUniformLocation(face_reshape_program_, "u_v_face"), params.v_face);
  glUniform1f(glGetUniformLocation(face_reshape_program_, "u_cheekbone"), params.cheekbone);
  glUniform1f(glGetUniformLocation(face_reshape_program_, "u_eye_enlarge"), params.eye_enlarge);
  glUniform1f(glGetUniformLocation(face_reshape_program_, "u_nose_slim"), params.nose_slim);
  glUniform1f(glGetUniformLocation(face_reshape_program_, "u_chin_length"), params.chin_length);
  glUniform1f(glGetUniformLocation(face_reshape_program_, "u_forehead_adj"), params.forehead);
  glUniform1f(glGetUniformLocation(face_reshape_program_, "u_mouth_size"), params.mouth_size);
  glUniform1f(glGetUniformLocation(face_reshape_program_, "u_smile"), params.smile);

  glBindVertexArray(quad_vao_);
  glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
  glBindVertexArray(0);
  glBindTexture(GL_TEXTURE_2D, 0);
  glUseProgram(0);
  return EndPass();
}

Status GlesDevice::DrawSprite2D(const Sprite2DParams& params) {
  if (!initialized_) return Status::NotInitialized("GlesDevice not initialized");
  RenderPassDesc pass;
  pass.debug_name = "Sprite2D";
  pass.color_target = params.target;
  Status st = BeginPass(pass);
  if (!st.ok()) return st;

  glUseProgram(sprite2d_program_);
  glActiveTexture(GL_TEXTURE0);
  glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(params.source.id));
  glUniform1i(glGetUniformLocation(sprite2d_program_, "u_tex"), 0);
  glUniform2fv(glGetUniformLocation(sprite2d_program_, "u_anchor_uv"), 1, params.anchor_uv);
  glUniform2fv(glGetUniformLocation(sprite2d_program_, "u_size_uv"), 1, params.size_uv);
  glUniform1f(glGetUniformLocation(sprite2d_program_, "u_opacity"), params.opacity);
  glUniform1f(glGetUniformLocation(sprite2d_program_, "u_roll_rad"), params.roll_rad);
  glUniform4fv(glGetUniformLocation(sprite2d_program_, "u_tint_rgba"), 1, params.tint_rgba);

  glBindVertexArray(quad_vao_);
  glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
  glBindVertexArray(0);
  glBindTexture(GL_TEXTURE_2D, 0);
  glUseProgram(0);
  return EndPass();
}

Status GlesDevice::DrawMakeup(const MakeupParams& params) {
  if (!initialized_) return Status::NotInitialized("GlesDevice not initialized");
  RenderPassDesc pass;
  pass.debug_name = "Makeup";
  pass.color_target = params.target;
  Status st = BeginPass(pass);
  if (!st.ok()) return st;

  const bool has_lip_mesh = (params.mesh_vertices != nullptr && params.mesh_vertex_count > 0u &&
                             params.mesh_indices != nullptr && params.mesh_index_count > 0u);

  glUseProgram(makeup_program_);
  glActiveTexture(GL_TEXTURE0);
  glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(params.source.id));
  glUniform1i(glGetUniformLocation(makeup_program_, "u_tex"), 0);
  glUniform2fv(glGetUniformLocation(makeup_program_, "u_mouth_center"), 1, params.mouth_center);
  glUniform2fv(glGetUniformLocation(makeup_program_, "u_mouth_radii"), 1, params.mouth_radii);
  glUniform2fv(glGetUniformLocation(makeup_program_, "u_left_eye"), 1, params.left_eye);
  glUniform2fv(glGetUniformLocation(makeup_program_, "u_right_eye"), 1, params.right_eye);
  glUniform1f(glGetUniformLocation(makeup_program_, "u_eye_radius"), params.eye_radius);
  const float aspect =
      params.target.height > 0u
          ? (static_cast<float>(params.target.width) / static_cast<float>(params.target.height))
          : 0.5625f;
  glUniform4fv(glGetUniformLocation(makeup_program_, "u_color_rgba"), 1, params.color_rgba);
  glUniform1f(glGetUniformLocation(makeup_program_, "u_opacity"), params.opacity);
  glUniform1f(glGetUniformLocation(makeup_program_, "u_aspect"), aspect);
  glUniform1i(glGetUniformLocation(makeup_program_, "u_mode"), params.mode);
  glUniform1i(glGetUniformLocation(makeup_program_, "u_skip_lip"), has_lip_mesh ? 1 : 0);

  glBindVertexArray(quad_vao_);
  glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
  glBindVertexArray(0);

  if (has_lip_mesh && params.opacity > 0.001f) {
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glUseProgram(lip_mesh_program_);
    glUniform1i(glGetUniformLocation(lip_mesh_program_, "u_tex"), 0);
    glUniform4fv(glGetUniformLocation(lip_mesh_program_, "u_color_rgba"), 1, params.color_rgba);
    glUniform1f(glGetUniformLocation(lip_mesh_program_, "u_opacity"), params.opacity);

    glBindVertexArray(mesh_vao_);
    glBindBuffer(GL_ARRAY_BUFFER, mesh_vbo_);
    glBufferData(GL_ARRAY_BUFFER,
                 static_cast<GLsizeiptr>(params.mesh_vertex_count * 5u * sizeof(float)),
                 params.mesh_vertices, GL_STREAM_DRAW);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, mesh_ibo_);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER,
                 static_cast<GLsizeiptr>(params.mesh_index_count * sizeof(uint16_t)),
                 params.mesh_indices, GL_STREAM_DRAW);
    glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(params.mesh_index_count),
                   GL_UNSIGNED_SHORT, nullptr);
    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glDisable(GL_BLEND);
  }

  glBindTexture(GL_TEXTURE_2D, 0);
  glUseProgram(0);
  return EndPass();
}

Status GlesDevice::DrawAccessory3D(const Accessory3DParams& params) {
  if (!initialized_) return Status::NotInitialized("GlesDevice not initialized");
  RenderPassDesc pass;
  pass.debug_name = "Accessory3D";
  pass.color_target = params.target;
  Status st = BeginPass(pass);
  if (!st.ok()) return st;

  glUseProgram(accessory3d_program_);
  glActiveTexture(GL_TEXTURE0);
  glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(params.source.id));
  glUniform1i(glGetUniformLocation(accessory3d_program_, "u_tex"), 0);
  glUniform2fv(glGetUniformLocation(accessory3d_program_, "u_anchor_uv"), 1, params.anchor_uv);
  glUniform1f(glGetUniformLocation(accessory3d_program_, "u_scale"), params.scale);
  glUniform1f(glGetUniformLocation(accessory3d_program_, "u_opacity"), params.opacity);
  glUniform1f(glGetUniformLocation(accessory3d_program_, "u_roll_rad"), params.roll_rad);
  glUniform1i(glGetUniformLocation(accessory3d_program_, "u_depth_occlusion"),
              params.depth_occlusion ? 1 : 0);

  glBindVertexArray(quad_vao_);
  glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
  glBindVertexArray(0);
  glBindTexture(GL_TEXTURE_2D, 0);
  glUseProgram(0);
  return EndPass();
}

void GlesDevice::BeginTimer(const char* pass_name) {
  if (!timer_query_supported_ || pass_name == nullptr) {
    return;
  }
  auto& timer = timers_[pass_name];
  if (timer.query_ids[0] == 0u) {
    g_glGenQueriesEXT(2, timer.query_ids);
  }
  const int read_idx = 1 - timer.write_index;
  if (timer.query_ids[read_idx] != 0u) {
    GLuint available = 0u;
    g_glGetQueryObjectuivEXT(timer.query_ids[read_idx], GL_QUERY_RESULT_AVAILABLE_EXT, &available);
    if (available != 0u) {
      GLuint64 elapsed_ns = 0u;
      g_glGetQueryObjectui64vEXT(timer.query_ids[read_idx], GL_QUERY_RESULT_EXT, &elapsed_ns);
      timer.last_ns = elapsed_ns;
    }
  }
  g_glBeginQueryEXT(GL_TIME_ELAPSED_EXT, timer.query_ids[timer.write_index]);
  timer.active = true;
}

void GlesDevice::EndTimer(const char* pass_name) {
  if (!timer_query_supported_ || pass_name == nullptr) {
    return;
  }
  auto it = timers_.find(pass_name);
  if (it == timers_.end() || !it->second.active) {
    return;
  }
  g_glEndQueryEXT(GL_TIME_ELAPSED_EXT);
  it->second.active = false;
  it->second.write_index = 1 - it->second.write_index;
}

uint64_t GlesDevice::ReadGpuTimerNs(const char* pass_name) {
  if (pass_name == nullptr) {
    return 0u;
  }
  auto it = timers_.find(pass_name);
  return (it != timers_.end()) ? it->second.last_ns : 0u;
}

std::unique_ptr<GpuDevice> CreateDefaultGpuDevice() { return std::make_unique<GlesDevice>(); }

}  // namespace gpu
}  // namespace far
