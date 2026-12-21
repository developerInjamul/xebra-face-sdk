#version 300 es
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

  // Fast 8-tap bilateral approximation preserving edges (eyes/brows/hairline)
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

  // Shadow-preserving tone lift (keeps blacks rich without milky haze)
  vec3 lifted = out_rgb + out_rgb * (1.0 - out_rgb) * (0.25 * u_whiten_strength * mask);
  frag_color = vec4(clamp(lifted, 0.0, 1.0), center.a);
}
