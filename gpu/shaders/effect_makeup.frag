#version 300 es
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
uniform int u_skip_lip;

in vec2 v_uv;
out vec4 frag_color;

float ellipse_dist(vec2 p, vec2 c, vec2 r) {
  return length((p - c) / max(r, vec2(0.0001)));
}

vec3 apply_iris_and_liner(vec2 img_uv, vec2 eye_c, float eye_r, vec3 rgb, float op, float side) {
  // Aspect-corrected offset for 9:16 portrait
  vec2 d = (img_uv - eye_c) / max(eye_r, 0.001);
  d.y *= 1.7778;

  // Clip inside almond eye opening
  float eye_open = length(vec2(d.x * 0.72, d.y * 1.45));
  float in_eye = 1.0 - smoothstep(0.60, 0.85, eye_open);

  float r = length(d);
  // Crimson iris ring with dark limbal border & black pupil center
  float iris_ring = (1.0 - smoothstep(0.32, 0.42, r)) * smoothstep(0.11, 0.17, r) * in_eye;
  float limbal = (1.0 - smoothstep(0.0, 0.05, abs(r - 0.36))) * in_eye;
  float catchlight = (1.0 - smoothstep(0.04, 0.09, length(d - vec2(0.11, -0.10)))) * in_eye;

  vec3 iris_col = vec3(0.76, 0.08, 0.12);  // Rich FaceUnity-style crimson iris
  rgb = mix(rgb, mix(rgb, iris_col, 0.78), iris_ring * op);
  rgb = mix(rgb, vec3(0.08, 0.02, 0.03), limbal * 0.55 * op);
  rgb = mix(rgb, vec3(1.0, 0.98, 0.98), catchlight * 0.65 * op);

  // Winged upper eyeliner
  vec2 liner_p = d - vec2(side * 0.15, -0.30);
  float liner_dist = length(vec2(liner_p.x * 0.48, liner_p.y * 3.2));
  float liner = (1.0 - smoothstep(0.45, 0.85, liner_dist)) * step(-0.55, d.y);
  rgb = mix(rgb, vec3(0.05, 0.04, 0.06), liner * 0.60 * op);

  return rgb;
}

void main() {
  vec4 bg = texture(u_tex, v_uv);
  vec2 img_uv = vec2(v_uv.x, 1.0 - v_uv.y);

  // 1. Natural cupid's-bow lipstick + subtle gloss
  vec2 mp = (img_uv - u_mouth_center) / max(u_mouth_radii, vec2(0.001));
  float upper_l = length((mp - vec2(-0.28, -0.18)) / vec2(0.55, 0.42));
  float upper_r = length((mp - vec2( 0.28, -0.18)) / vec2(0.55, 0.42));
  float lower = length((mp - vec2(0.0, 0.22)) / vec2(0.82, 0.55));
  float lip_dist = min(min(upper_l, upper_r), lower);
  float lip_mask = 1.0 - smoothstep(0.65, 1.08, lip_dist);
  float gloss = (1.0 - smoothstep(0.0, 0.45, length((mp - vec2(0.0, 0.28)) / vec2(0.45, 0.18)))) * 0.22;

  // 2. Soft rose cheek blush below both eyes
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
  if (u_skip_lip == 0) {
    out_rgb = mix(out_rgb, lip_color, lip_mask * u_opacity * 0.74);
  }

  frag_color = vec4(clamp(out_rgb, 0.0, 1.0), bg.a);
}
