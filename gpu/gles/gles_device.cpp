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
in vec2 v_uv;
out vec4 frag_color;
void main() {
  vec4 center = texture(u_tex, v_uv);
  vec3 sum = center.rgb;
  float wsum = 1.0;
  for (int i = -6; i <= 6; ++i) {
    if (i == 0) continue;
    vec3 s = texture(u_tex, v_uv + vec2(float(i) * 1.8 * u_texel_size.x, 0.0)).rgb;
    float diff = dot(s - center.rgb, s - center.rgb);
    float w = exp(-diff * 24.0 - float(i * i) * 0.04);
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
uniform float u_smooth_strength;
uniform float u_whiten_strength;
uniform vec2 u_face_center;
uniform vec2 u_face_radii;
uniform vec2 u_left_eye;
uniform vec2 u_right_eye;
uniform float u_eye_radius;
uniform vec2 u_mouth_center;
uniform vec2 u_mouth_radii;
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
  for (int i = -6; i <= 6; ++i) {
    if (i == 0) continue;
    vec3 s = texture(u_blur_h_tex, v_uv + vec2(0.0, float(i) * 1.8 * u_texel_size.y)).rgb;
    float diff = dot(s - blur_center, s - blur_center);
    float w = exp(-diff * 24.0 - float(i * i) * 0.04);
    sum += s * w;
    wsum += w;
  }
  vec3 surface_blur = sum / wsum;
  float face_oval = 1.0;
  float feature_protect = 1.0;
  float eye_sparkle = 0.0;
  float wide_region = 1.0;
  if (u_eye_radius > 0.0001) {
    vec2 img_uv = vec2(v_uv.x, 1.0 - v_uv.y);
    face_oval = 1.0 - smoothstep(0.82, 1.18, ellipse_dist(img_uv, u_face_center, u_face_radii));
    float le = smoothstep(0.75, 1.35, length(img_uv - u_left_eye) / u_eye_radius);
    float re = smoothstep(0.75, 1.35, length(img_uv - u_right_eye) / u_eye_radius);
    float mo = smoothstep(0.75, 1.30, ellipse_dist(img_uv, u_mouth_center, u_mouth_radii));
    feature_protect = le * re * mo;
    eye_sparkle = clamp(1.0 - le * re, 0.0, 1.0);
    vec2 neck_center = u_face_center + vec2(0.0, u_face_radii.y * 0.18);
    vec2 neck_radii = u_face_radii * vec2(1.25, 1.45);
    wide_region = 1.0 - smoothstep(0.45, 1.85, ellipse_dist(img_uv, neck_center, neck_radii));
  }
  vec3 high_pass = clamp(orig.rgb - surface_blur, vec3(-0.010), vec3(0.010));
  vec3 velvet_skin = surface_blur + high_pass * mix(0.20, 0.02, u_smooth_strength);
  float smooth_amt = u_smooth_strength * face_oval * feature_protect;
  vec3 out_rgb = mix(orig.rgb, velvet_skin, smooth_amt);
  out_rgb += clamp(orig.rgb - surface_blur, vec3(-0.09), vec3(0.09)) * (0.38 * eye_sparkle * max(u_smooth_strength, u_whiten_strength));
  float luma = dot(out_rgb, vec3(0.299, 0.587, 0.114));
  float shadow_lock = smoothstep(0.12, 0.42, luma);
  float skin_warmth = smoothstep(-0.02, 0.08, out_rgb.r - out_rgb.b);
  float region_weight = mix(0.35, 1.0, wide_region) * mix(0.55, 1.0, skin_warmth);
  float whiten_amt = u_whiten_strength * shadow_lock * region_weight;
  vec3 lifted = 1.0 - (1.0 - out_rgb) * (1.0 - vec3(0.26, 0.23, 0.20) * whiten_amt);
  vec3 final_rgb = mix(out_rgb, lifted, clamp(whiten_amt * 1.1, 0.0, 1.0));
  float beauty_on = clamp(max(u_smooth_strength, u_whiten_strength), 0.0, 1.0);
  float haze_cut = 0.025 * beauty_on;
  final_rgb = clamp((final_rgb - haze_cut) / (1.0 - haze_cut), 0.0, 1.0);
  vec3 s_curve = final_rgb * final_rgb * (3.0 - 2.0 * final_rgb);
  final_rgb = mix(final_rgb, s_curve, 0.12 * beauty_on);
  float final_luma = dot(final_rgb, vec3(0.299, 0.587, 0.114));
  final_rgb = mix(vec3(final_luma), final_rgb, 1.0 + 0.14 * beauty_on * shadow_lock);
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
uniform float u_face_radius;
uniform float u_aspect;
uniform float u_face_slim;
uniform float u_eye_enlarge;
uniform float u_nose_slim;
uniform float u_chin_length;
in vec2 v_uv;
out vec4 frag_color;
vec2 enlarge_eye_elliptical(vec2 uv, vec2 center, vec2 right_dir, vec2 up_dir,
                            float rx, float ry, float amount) {
  vec2 d = uv - center;
  float dx = dot(d, right_dir) / max(rx, 0.0001);
  float dy = dot(d, up_dir) / max(ry, 0.0001);
  float dist = sqrt(dx * dx + dy * dy);
  if (dist < 1.0) {
    float k = 1.0 - dist;
    return uv - d * (amount * 0.34 * k * k);
  }
  return uv;
}
vec2 pull_toward(vec2 uv, vec2 anchor, vec2 target, float radius, float strength) {
  float dist = length(uv - anchor);
  if (dist < radius && radius > 0.0001) {
    float k = 1.0 - dist / radius;
    return uv - (target - anchor) * (strength * k * k);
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
  vec2 axis_v = fc - ch;
  float axis_len = length(axis_v);
  vec2 up_dir = (axis_len > 0.001) ? (axis_v / axis_len) : vec2(0.0, 1.0);
  vec2 right_dir = vec2(up_dir.y, -up_dir.x);
  float R = max(u_face_radius, 0.001);
  if (u_eye_enlarge > 0.001) {
    float rx = R * 0.21;
    float ry = R * 0.16;
    uv = enlarge_eye_elliptical(uv, le, right_dir, up_dir, rx, ry, u_eye_enlarge);
    uv = enlarge_eye_elliptical(uv, re, right_dir, up_dir, rx, ry, u_eye_enlarge);
  }
  if (u_face_slim > 0.001) {
    vec2 rel = (uv - fc) / R;
    float x = dot(rel, right_dir);
    float y = dot(rel, up_dir);
    float below_eyes = smoothstep(0.14, -0.06, y);
    float vy = exp(-pow((y + 0.32) / 0.40, 2.0)) * below_eyes;
    float hx = sin(clamp(x / 1.15, -1.0, 1.0) * 3.14159265);
    float squeeze = u_face_slim * 0.11 * vy * hx;
    uv += right_dir * (squeeze * R);
  }
  if (u_nose_slim > 0.001) {
    vec2 left_ala = nt + vec2(-u_face_radius * 0.14, 0.0);
    vec2 right_ala = nt + vec2(u_face_radius * 0.14, 0.0);
    uv = pull_toward(uv, left_ala, nt, u_face_radius * 0.20, u_nose_slim * 0.18);
    uv = pull_toward(uv, right_ala, nt, u_face_radius * 0.20, u_nose_slim * 0.18);
  }
  if (abs(u_chin_length) > 0.001) {
    vec2 shift = vec2(0.0, -u_chin_length * u_face_radius * 0.10);
    uv = pull_toward(uv, ch, ch + shift, u_face_radius * 0.35, 1.0);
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
uniform int u_mode;
in vec2 v_uv;
out vec4 frag_color;
float ellipse_dist(vec2 p, vec2 c, vec2 r) {
  return length((p - c) / max(r, vec2(0.0001)));
}
vec3 apply_iris_and_liner(vec2 img_uv, vec2 eye_c, float eye_r, vec3 rgb, float op, float side) {
  vec2 d = (img_uv - eye_c) / max(eye_r, 0.001);
  d.y *= 1.7778;
  float eye_open = length(vec2(d.x * 0.72, d.y * 1.45));
  float in_eye = 1.0 - smoothstep(0.60, 0.85, eye_open);
  float r = length(d);
  float iris_ring = (1.0 - smoothstep(0.32, 0.42, r)) * smoothstep(0.11, 0.17, r) * in_eye;
  float limbal = (1.0 - smoothstep(0.0, 0.05, abs(r - 0.36))) * in_eye;
  float catchlight = (1.0 - smoothstep(0.04, 0.09, length(d - vec2(0.11, -0.10)))) * in_eye;
  vec3 iris_col = vec3(0.76, 0.08, 0.12);
  rgb = mix(rgb, mix(rgb, iris_col, 0.78), iris_ring * op);
  rgb = mix(rgb, vec3(0.08, 0.02, 0.03), limbal * 0.55 * op);
  rgb = mix(rgb, vec3(1.0, 0.98, 0.98), catchlight * 0.65 * op);
  vec2 liner_p = d - vec2(side * 0.15, -0.30);
  float liner_dist = length(vec2(liner_p.x * 0.48, liner_p.y * 3.2));
  float liner = (1.0 - smoothstep(0.45, 0.85, liner_dist)) * step(-0.55, d.y);
  rgb = mix(rgb, vec3(0.05, 0.04, 0.06), liner * 0.60 * op);
  return rgb;
}
void main() {
  vec4 bg = texture(u_tex, v_uv);
  vec2 img_uv = vec2(v_uv.x, 1.0 - v_uv.y);
  vec2 mp = (img_uv - u_mouth_center) / max(u_mouth_radii, vec2(0.001));
  float upper_l = length((mp - vec2(-0.28, -0.18)) / vec2(0.55, 0.42));
  float upper_r = length((mp - vec2( 0.28, -0.18)) / vec2(0.55, 0.42));
  float lower = length((mp - vec2(0.0, 0.22)) / vec2(0.82, 0.55));
  float lip_dist = min(min(upper_l, upper_r), lower);
  float lip_mask = 1.0 - smoothstep(0.65, 1.08, lip_dist);
  float gloss = (1.0 - smoothstep(0.0, 0.45, length((mp - vec2(0.0, 0.28)) / vec2(0.45, 0.18)))) * 0.22;
  float iod = max(length(u_right_eye - u_left_eye), 0.08);
  vec2 blush_l_pos = u_left_eye + vec2(-iod * 0.12, iod * 0.55);
  vec2 blush_r_pos = u_right_eye + vec2(iod * 0.12, iod * 0.55);
  float blush_l = 1.0 - smoothstep(0.25, 1.0, ellipse_dist(img_uv, blush_l_pos, vec2(iod * 0.32, iod * 0.24)));
  float blush_r = 1.0 - smoothstep(0.25, 1.0, ellipse_dist(img_uv, blush_r_pos, vec2(iod * 0.32, iod * 0.24)));
  float blush_mask = max(blush_l, blush_r) * 0.38;
  vec3 out_rgb = bg.rgb;
  out_rgb = apply_iris_and_liner(img_uv, u_left_eye, u_eye_radius, out_rgb, u_opacity, -1.0);
  out_rgb = apply_iris_and_liner(img_uv, u_right_eye, u_eye_radius, out_rgb, u_opacity, 1.0);
  out_rgb = mix(out_rgb, vec3(0.95, 0.42, 0.48), blush_mask * u_opacity);
  vec3 lip_color = mix(out_rgb, out_rgb * u_color_rgba.rgb * 1.25 + u_color_rgba.rgb * 0.35, 0.75) + vec3(gloss);
  out_rgb = mix(out_rgb, lip_color, lip_mask * u_opacity * 0.74);
  frag_color = vec4(clamp(out_rgb, 0.0, 1.0), bg.a);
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

  ingest_oes_program_ = LinkProgram(kIngestVertSrc, kIngestOesFragSrc);
  ingest_2d_program_ = LinkProgram(kIngestVertSrc, kIngest2dFragSrc);
  passthrough_program_ = LinkProgram(kPassthroughVertSrc, kPassthroughFragSrc);
  beauty_blur_h_program_ = LinkProgram(kPassthroughVertSrc, kBlurHFragSrc);
  beauty_smooth_program_ = LinkProgram(kPassthroughVertSrc, kSkinSmoothFragSrc);
  face_reshape_program_ = LinkProgram(kPassthroughVertSrc, kFaceReshapeFragSrc);
  sprite2d_program_ = LinkProgram(kPassthroughVertSrc, kSprite2dFragSrc);
  makeup_program_ = LinkProgram(kPassthroughVertSrc, kMakeupFragSrc);
  accessory3d_program_ = LinkProgram(kPassthroughVertSrc, kAccessory3dFragSrc);

  if (ingest_2d_program_ == 0u || passthrough_program_ == 0u || beauty_blur_h_program_ == 0u ||
      beauty_smooth_program_ == 0u || face_reshape_program_ == 0u || sprite2d_program_ == 0u ||
      makeup_program_ == 0u || accessory3d_program_ == 0u) {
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
  if (accessory3d_program_ != 0u) {
    glDeleteProgram(accessory3d_program_);
    accessory3d_program_ = 0u;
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
  glUseProgram(beauty_blur_h_program_);
  glActiveTexture(GL_TEXTURE0);
  glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(params.source.id));
  glUniform1i(glGetUniformLocation(beauty_blur_h_program_, "u_tex"), 0);
  glUniform2f(glGetUniformLocation(beauty_blur_h_program_, "u_texel_size"), inv_w, inv_h);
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
  glUniform1f(glGetUniformLocation(beauty_smooth_program_, "u_smooth_strength"),
              params.smooth_strength);
  glUniform1f(glGetUniformLocation(beauty_smooth_program_, "u_whiten_strength"),
              params.whiten_strength);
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

  glUseProgram(face_reshape_program_);
  glActiveTexture(GL_TEXTURE0);
  glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(params.source.id));
  glUniform1i(glGetUniformLocation(face_reshape_program_, "u_tex"), 0);
  glUniform2fv(glGetUniformLocation(face_reshape_program_, "u_face_center"), 1, params.face_center);
  glUniform2fv(glGetUniformLocation(face_reshape_program_, "u_left_eye"), 1, params.left_eye);
  glUniform2fv(glGetUniformLocation(face_reshape_program_, "u_right_eye"), 1, params.right_eye);
  glUniform2fv(glGetUniformLocation(face_reshape_program_, "u_nose_tip"), 1, params.nose_tip);
  glUniform2fv(glGetUniformLocation(face_reshape_program_, "u_chin"), 1, params.chin);
  glUniform1f(glGetUniformLocation(face_reshape_program_, "u_face_radius"), params.face_radius);
  const float aspect =
      params.target.height > 0u
          ? (static_cast<float>(params.target.width) / static_cast<float>(params.target.height))
          : 1.0f;
  glUniform1f(glGetUniformLocation(face_reshape_program_, "u_aspect"), aspect);
  glUniform1f(glGetUniformLocation(face_reshape_program_, "u_face_slim"), params.face_slim);
  glUniform1f(glGetUniformLocation(face_reshape_program_, "u_eye_enlarge"), params.eye_enlarge);
  glUniform1f(glGetUniformLocation(face_reshape_program_, "u_nose_slim"), params.nose_slim);
  glUniform1f(glGetUniformLocation(face_reshape_program_, "u_chin_length"), params.chin_length);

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

  glUseProgram(makeup_program_);
  glActiveTexture(GL_TEXTURE0);
  glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(params.source.id));
  glUniform1i(glGetUniformLocation(makeup_program_, "u_tex"), 0);
  glUniform2fv(glGetUniformLocation(makeup_program_, "u_mouth_center"), 1, params.mouth_center);
  glUniform2fv(glGetUniformLocation(makeup_program_, "u_mouth_radii"), 1, params.mouth_radii);
  glUniform2fv(glGetUniformLocation(makeup_program_, "u_left_eye"), 1, params.left_eye);
  glUniform2fv(glGetUniformLocation(makeup_program_, "u_right_eye"), 1, params.right_eye);
  glUniform1f(glGetUniformLocation(makeup_program_, "u_eye_radius"), params.eye_radius);
  glUniform4fv(glGetUniformLocation(makeup_program_, "u_color_rgba"), 1, params.color_rgba);
  glUniform1f(glGetUniformLocation(makeup_program_, "u_opacity"), params.opacity);
  glUniform1i(glGetUniformLocation(makeup_program_, "u_mode"), params.mode);

  glBindVertexArray(quad_vao_);
  glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
  glBindVertexArray(0);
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
