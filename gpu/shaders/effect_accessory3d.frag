#version 300 es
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

  // Rotate glasses by head roll angle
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
