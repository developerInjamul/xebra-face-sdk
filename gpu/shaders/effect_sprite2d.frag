#version 300 es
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

  // Main center star + two smaller flanking accent stars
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
