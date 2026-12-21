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

  // 1. 12-tap edge-preserving surface blur (multi-ring for smooth skin without halo)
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
    // Strict bilateral threshold preserves hair, eyebrows, beard & eyelashes
    float w = exp(-color_diff * 36.0);
    sum += s * w;
    weight_sum += w;
  }
  vec3 surface_blur = sum / weight_sum;

  // 2. High-Pass detail restoration (keeps fine skin texture & crisp edges, zero milky haze)
  vec3 high_pass = center.rgb - surface_blur;
  vec3 crisp_skin = surface_blur + high_pass * 0.28;
  vec3 out_rgb = mix(center.rgb, crisp_skin, u_smooth_strength * mask);

  // 3. Studio Porcelain LUT tone curve (gentle S-curve + warm-rose highlight lift)
  float oval_mask = (u_eye_radius <= 0.0001)
      ? 1.0
      : (1.0 - smoothstep(0.75, 1.0, ellipse_dist(vec2(v_uv.x, 1.0 - v_uv.y), u_face_center, u_face_radii)));
  float tone_amt = u_whiten_strength * oval_mask;
  vec3 s_curve = out_rgb * out_rgb * (3.0 - 2.0 * out_rgb);
  vec3 porcelain = mix(out_rgb, s_curve, 0.25 * tone_amt);
  porcelain += out_rgb * (1.0 - out_rgb) * vec3(0.28, 0.24, 0.22) * tone_amt;

  frag_color = vec4(clamp(porcelain, 0.0, 1.0), center.a);
}
