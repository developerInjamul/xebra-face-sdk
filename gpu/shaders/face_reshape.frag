#version 300 es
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
