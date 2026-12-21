#version 300 es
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

  // Rotate around UV center (0.5, 0.5) to produce upright canonical frame.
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
