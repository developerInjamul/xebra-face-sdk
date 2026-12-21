#include "gpu/gles/gles_device.h"

#include "core/common/log.h"

#include <EGL/egl.h>
#include <GLES3/gl3.h>
#include <GLES2/gl2ext.h>

#include <cstring>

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

const char* kSkinSmoothFragSrc = R"(#version 300 es
precision mediump float;
uniform sampler2D u_tex;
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
float compute_skin_mask(vec2 uv) {
  if (u_eye_radius <= 0.0001) {
    return 1.0;
  }
  vec2 img_uv = vec2(uv.x, 1.0 - uv.y);
  float face_w = 1.0 - smoothstep(0.80, 1.0, ellipse_dist(img_uv, u_face_center, u_face_radii));
  float le_w = smoothstep(0.75, 1.15, ellipse_dist(img_uv, u_left_eye, vec2(u_eye_radius, u_eye_radius * 0.75)));
  float re_w = smoothstep(0.75, 1.15, ellipse_dist(img_uv, u_right_eye, vec2(u_eye_radius, u_eye_radius * 0.75)));
  float m_w = smoothstep(0.75, 1.15, ellipse_dist(img_uv, u_mouth_center, u_mouth_radii));
  return face_w * le_w * re_w * m_w;
}
void main() {
  vec4 center = texture(u_tex, v_uv);
  float mask = compute_skin_mask(v_uv);
  vec2 offsets[12] = vec2[12](
      vec2(-1.5, -1.5), vec2(0.0, -2.0), vec2(1.5, -1.5),
      vec2(-2.0,  0.0), vec2(2.0,  0.0),
      vec2(-1.5,  1.5), vec2(0.0,  2.0), vec2(1.5,  1.5),
      vec2(-3.5, -1.5), vec2(3.5, -1.5), vec2(-3.5, 1.5), vec2(3.5, 1.5));
  vec3 sum = center.rgb;
  float weight_sum = 1.0;
  for (int i = 0; i < 12; ++i) {
    vec3 s = texture(u_tex, v_uv + offsets[i] * u_texel_size).rgb;
    float color_diff = dot(s - center.rgb, s - center.rgb);
    float w = exp(-color_diff * 36.0);
    sum += s * w;
    weight_sum += w;
  }
  vec3 surface_blur = sum / weight_sum;
  vec3 high_pass = center.rgb - surface_blur;
  vec3 crisp_skin = surface_blur + high_pass * 0.28;
  vec3 out_rgb = mix(center.rgb, crisp_skin, u_smooth_strength * mask);
  float oval_mask = (u_eye_radius <= 0.0001)
      ? 1.0
      : (1.0 - smoothstep(0.75, 1.0, ellipse_dist(vec2(v_uv.x, 1.0 - v_uv.y), u_face_center, u_face_radii)));
  float tone_amt = u_whiten_strength * oval_mask;
  vec3 s_curve = out_rgb * out_rgb * (3.0 - 2.0 * out_rgb);
  vec3 porcelain = mix(out_rgb, s_curve, 0.25 * tone_amt);
  porcelain += out_rgb * (1.0 - out_rgb) * vec3(0.28, 0.24, 0.22) * tone_amt;
  frag_color = vec4(clamp(porcelain, 0.0, 1.0), center.a);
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
uniform float u_face_slim;
uniform float u_eye_enlarge;
uniform float u_nose_slim;
uniform float u_chin_length;
in vec2 v_uv;
out vec4 frag_color;
vec2 enlarge_circle(vec2 uv, vec2 center, float radius, float amount) {
  vec2 d = uv - center;
  float dist = length(d);
  if (dist < radius && radius > 0.0001) {
    float k = 1.0 - dist / radius;
    return uv - d * (amount * 0.25 * k * k);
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
vec2 to_gl(vec2 p) {
  return vec2(p.x, 1.0 - p.y);
}
void main() {
  vec2 uv = v_uv;
  vec2 fc = to_gl(u_face_center);
  vec2 le = to_gl(u_left_eye);
  vec2 re = to_gl(u_right_eye);
  vec2 nt = to_gl(u_nose_tip);
  vec2 ch = to_gl(u_chin);
  if (u_eye_enlarge > 0.001) {
    float eye_r = u_face_radius * 0.24;
    uv = enlarge_circle(uv, le, eye_r, u_eye_enlarge);
    uv = enlarge_circle(uv, re, eye_r, u_eye_enlarge);
  }
  if (u_face_slim > 0.001) {
    vec2 left_cheek = fc + vec2(-u_face_radius * 0.55, -u_face_radius * 0.15);
    vec2 right_cheek = fc + vec2(u_face_radius * 0.55, -u_face_radius * 0.15);
    uv = pull_toward(uv, left_cheek, fc, u_face_radius * 0.55, u_face_slim * 0.15);
    uv = pull_toward(uv, right_cheek, fc, u_face_radius * 0.55, u_face_slim * 0.15);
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
  frag_color = texture(u_tex, clamp(uv, vec2(0.0), vec2(1.0)));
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
  g_glGetQueryObjectui64vEXT = reinterpret_cast<PFN_glGetQueryObjectui64vEXT>(
      eglGetProcAddress("glGetQueryObjectui64vEXT"));

  return g_glGenQueriesEXT && g_glDeleteQueriesEXT && g_glBeginQueryEXT && g_glEndQueryEXT &&
         g_glGetQueryObjectuivEXT && g_glGetQueryObjectui64vEXT;
}

}  // namespace

GlesDevice::~GlesDevice() {
  ReleaseGpuResources();
}

Status GlesDevice::Initialize() {
  if (initialized_) {
    return Status::Ok();
  }

  glGenFramebuffers(1, &fbo_);
  glGenVertexArrays(1, &quad_vao_);
  glGenBuffers(1, &quad_vbo_);

  static constexpr float kQuadVertices[] = {
      // pos (x, y),   uv (u, v)
      -1.0f, -1.0f, 0.0f, 0.0f,
       1.0f, -1.0f, 1.0f, 0.0f,
      -1.0f,  1.0f, 0.0f, 1.0f,
       1.0f,  1.0f, 1.0f, 1.0f,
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
  beauty_smooth_program_ = LinkProgram(kPassthroughVertSrc, kSkinSmoothFragSrc);
  face_reshape_program_ = LinkProgram(kPassthroughVertSrc, kFaceReshapeFragSrc);
  sprite2d_program_ = LinkProgram(kPassthroughVertSrc, kSprite2dFragSrc);
  makeup_program_ = LinkProgram(kPassthroughVertSrc, kMakeupFragSrc);
  accessory3d_program_ = LinkProgram(kPassthroughVertSrc, kAccessory3dFragSrc);

  if (ingest_2d_program_ == 0u || passthrough_program_ == 0u ||
      beauty_smooth_program_ == 0u || face_reshape_program_ == 0u ||
      sprite2d_program_ == 0u || makeup_program_ == 0u || accessory3d_program_ == 0u) {
    ReleaseGpuResources();
    return Status::GpuError("Failed to compile core GLES shaders");
  }

  timer_query_supported_ = LoadTimerQueryProcs();
  initialized_ = true;
  FAR_LOG_INFO("GLES", "GlesDevice initialized (timer_query=%d)",
               timer_query_supported_ ? 1 : 0);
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

void GlesDevice::DestroyTexture(TextureHandle handle) {
  pool_.Release(handle);
}

Result<TextureHandle> GlesDevice::AcquirePooledTexture(const TextureDesc& desc) {
  return pool_.Acquire(desc);
}

void GlesDevice::ReleasePooledTexture(TextureHandle handle) {
  pool_.Release(handle);
}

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
  RenderPassDesc pass;
  pass.debug_name = "BeautySmooth";
  pass.color_target = params.target;
  Status st = BeginPass(pass);
  if (!st.ok()) {
    return st;
  }

  glUseProgram(beauty_smooth_program_);
  glActiveTexture(GL_TEXTURE0);
  glBindTexture(GL_TEXTURE_2D, static_cast<GLuint>(params.source.id));
  glUniform1i(glGetUniformLocation(beauty_smooth_program_, "u_tex"), 0);
  const float inv_w = params.source.width > 0u ? (1.0f / static_cast<float>(params.source.width)) : 0.0f;
  const float inv_h = params.source.height > 0u ? (1.0f / static_cast<float>(params.source.height)) : 0.0f;
  glUniform2f(glGetUniformLocation(beauty_smooth_program_, "u_texel_size"), inv_w, inv_h);
  glUniform1f(glGetUniformLocation(beauty_smooth_program_, "u_smooth_strength"), params.smooth_strength);
  glUniform1f(glGetUniformLocation(beauty_smooth_program_, "u_whiten_strength"), params.whiten_strength);
  glUniform2fv(glGetUniformLocation(beauty_smooth_program_, "u_face_center"), 1, params.face_center);
  glUniform2fv(glGetUniformLocation(beauty_smooth_program_, "u_face_radii"), 1, params.face_radii);
  glUniform2fv(glGetUniformLocation(beauty_smooth_program_, "u_left_eye"), 1, params.left_eye);
  glUniform2fv(glGetUniformLocation(beauty_smooth_program_, "u_right_eye"), 1, params.right_eye);
  glUniform1f(glGetUniformLocation(beauty_smooth_program_, "u_eye_radius"), params.eye_radius);
  glUniform2fv(glGetUniformLocation(beauty_smooth_program_, "u_mouth_center"), 1, params.mouth_center);
  glUniform2fv(glGetUniformLocation(beauty_smooth_program_, "u_mouth_radii"), 1, params.mouth_radii);

  glBindVertexArray(quad_vao_);
  glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
  glBindVertexArray(0);
  glBindTexture(GL_TEXTURE_2D, 0);
  glUseProgram(0);
  return EndPass();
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

std::unique_ptr<GpuDevice> CreateDefaultGpuDevice() {
  return std::make_unique<GlesDevice>();
}

}  // namespace gpu
}  // namespace far
