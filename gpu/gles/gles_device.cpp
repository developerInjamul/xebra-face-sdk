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
  float face_w = 1.0 - smoothstep(0.80, 1.0, ellipse_dist(uv, u_face_center, u_face_radii));
  float le_w = smoothstep(0.75, 1.15, ellipse_dist(uv, u_left_eye, vec2(u_eye_radius, u_eye_radius * 0.75)));
  float re_w = smoothstep(0.75, 1.15, ellipse_dist(uv, u_right_eye, vec2(u_eye_radius, u_eye_radius * 0.75)));
  float m_w = smoothstep(0.75, 1.15, ellipse_dist(uv, u_mouth_center, u_mouth_radii));
  return face_w * le_w * re_w * m_w;
}
void main() {
  vec4 center = texture(u_tex, v_uv);
  float mask = compute_skin_mask(v_uv);
  if (mask < 0.01) {
    frag_color = center;
    return;
  }
  vec2 offsets[8] = vec2[8](
      vec2(-2.0, -2.0), vec2(0.0, -3.0), vec2(2.0, -2.0), vec2(-3.0, 0.0),
      vec2(3.0, 0.0),   vec2(-2.0, 2.0), vec2(0.0, 3.0),  vec2(2.0, 2.0));
  vec3 sum = center.rgb;
  float weight_sum = 1.0;
  for (int i = 0; i < 8; ++i) {
    vec3 s = texture(u_tex, v_uv + offsets[i] * u_texel_size).rgb;
    float color_diff = dot(s - center.rgb, s - center.rgb);
    float w = exp(-color_diff * 18.0);
    sum += s * w;
    weight_sum += w;
  }
  vec3 smoothed = sum / weight_sum;
  vec3 out_rgb = mix(center.rgb, smoothed, u_smooth_strength * mask);
  vec3 lifted = out_rgb + out_rgb * (1.0 - out_rgb) * (0.25 * u_whiten_strength * mask);
  frag_color = vec4(clamp(lifted, 0.0, 1.0), center.a);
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
void main() {
  vec2 uv = v_uv;
  if (u_eye_enlarge > 0.001) {
    float eye_r = u_face_radius * 0.24;
    uv = enlarge_circle(uv, u_left_eye, eye_r, u_eye_enlarge);
    uv = enlarge_circle(uv, u_right_eye, eye_r, u_eye_enlarge);
  }
  if (u_face_slim > 0.001) {
    vec2 left_cheek = u_face_center + vec2(-u_face_radius * 0.55, u_face_radius * 0.15);
    vec2 right_cheek = u_face_center + vec2(u_face_radius * 0.55, u_face_radius * 0.15);
    uv = pull_toward(uv, left_cheek, u_face_center, u_face_radius * 0.55, u_face_slim * 0.12);
    uv = pull_toward(uv, right_cheek, u_face_center, u_face_radius * 0.55, u_face_slim * 0.12);
  }
  if (u_nose_slim > 0.001) {
    vec2 left_ala = u_nose_tip + vec2(-u_face_radius * 0.14, 0.0);
    vec2 right_ala = u_nose_tip + vec2(u_face_radius * 0.14, 0.0);
    uv = pull_toward(uv, left_ala, u_nose_tip, u_face_radius * 0.20, u_nose_slim * 0.18);
    uv = pull_toward(uv, right_ala, u_nose_tip, u_face_radius * 0.20, u_nose_slim * 0.18);
  }
  if (abs(u_chin_length) > 0.001) {
    vec2 shift = vec2(0.0, u_chin_length * u_face_radius * 0.10);
    uv = pull_toward(uv, u_chin, u_chin + shift, u_face_radius * 0.35, 1.0);
  }
  frag_color = texture(u_tex, clamp(uv, vec2(0.0), vec2(1.0)));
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

  if (ingest_2d_program_ == 0u || passthrough_program_ == 0u ||
      beauty_smooth_program_ == 0u || face_reshape_program_ == 0u) {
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
