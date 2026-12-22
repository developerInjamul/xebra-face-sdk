#version 300 es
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

  // Tool 1: 13-tap vertical creamy bilateral blur (1.8px step, range=24.0 smooths pores while keeping brows/lashes crisp)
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

  // Tool 2: Creamy frequency separation (suppresses forehead lines & pores at high smooth)
  vec3 high_pass = clamp(orig.rgb - surface_blur, vec3(-0.010), vec3(0.010));
  vec3 velvet_skin = surface_blur + high_pass * mix(0.20, 0.02, u_smooth_strength);

  float smooth_amt = u_smooth_strength * face_oval * feature_protect;
  vec3 out_rgb = mix(orig.rgb, velvet_skin, smooth_amt);

  // Tool 3: Eye-only micro-clarity & sparkle (crisp iris/eyelashes against creamy skin)
  out_rgb += clamp(orig.rgb - surface_blur, vec3(-0.09), vec3(0.09)) * (0.38 * eye_sparkle * max(u_smooth_strength, u_whiten_strength));

  // Tool 4: Shadow-locked, skin-chroma-aware Whiten (never turns black beard/hair/shadows grey!)
  float luma = dot(out_rgb, vec3(0.299, 0.587, 0.114));
  float shadow_lock = smoothstep(0.12, 0.42, luma);
  float skin_warmth = smoothstep(-0.02, 0.08, out_rgb.r - out_rgb.b);
  float region_weight = mix(0.35, 1.0, wide_region) * mix(0.55, 1.0, skin_warmth);
  float whiten_amt = u_whiten_strength * shadow_lock * region_weight;

  // Soft-screen porcelain lift + warm healthy peach tint (no chalky/ashy wash)
  vec3 lifted = 1.0 - (1.0 - out_rgb) * (1.0 - vec3(0.26, 0.23, 0.20) * whiten_amt);
  vec3 final_rgb = mix(out_rgb, lifted, clamp(whiten_amt * 1.1, 0.0, 1.0));

  // Tool 5: FaceUnity De-Haze Black Anchor + Rich Skin Vibrance
  float beauty_on = clamp(max(u_smooth_strength, u_whiten_strength), 0.0, 1.0);
  // Subtle black-point anchor removes indoor camera grey haze so hair/beard/brows stay deep black
  float haze_cut = 0.025 * beauty_on;
  final_rgb = clamp((final_rgb - haze_cut) / (1.0 - haze_cut), 0.0, 1.0);
  // Gentle S-curve contrast + warm midtone vibrance
  vec3 s_curve = final_rgb * final_rgb * (3.0 - 2.0 * final_rgb);
  final_rgb = mix(final_rgb, s_curve, 0.12 * beauty_on);
  float final_luma = dot(final_rgb, vec3(0.299, 0.587, 0.114));
  final_rgb = mix(vec3(final_luma), final_rgb, 1.0 + 0.14 * beauty_on * shadow_lock);

  frag_color = vec4(clamp(final_rgb, 0.0, 1.0), orig.a);
}
