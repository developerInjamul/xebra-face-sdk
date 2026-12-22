#version 300 es
precision mediump float;

uniform sampler2D u_tex;
uniform vec2 u_face_center;
uniform vec2 u_left_eye;
uniform vec2 u_right_eye;
uniform vec2 u_nose_tip;
uniform vec2 u_chin;
uniform float u_face_radius;
uniform float u_aspect;

uniform float u_face_slim;
uniform float u_eye_enlarge;
uniform float u_nose_slim;
uniform float u_chin_length;

in vec2 v_uv;
out vec4 frag_color;

vec2 enlarge_eye_elliptical(vec2 uv, vec2 center, vec2 right_dir, vec2 up_dir,
                            float rx, float ry, float amount) {
  vec2 d = uv - center;
  float dx = dot(d, right_dir) / max(rx, 0.0001);
  float dy = dot(d, up_dir) / max(ry, 0.0001);
  float dist = sqrt(dx * dx + dy * dy);
  if (dist < 1.0) {
    float k = 1.0 - dist;
    return uv - d * (amount * 0.34 * k * k);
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

vec2 to_iso(vec2 p, float asp) {
  return vec2(p.x * asp, (1.0 - p.y));
}

void main() {
  float asp = (u_aspect > 0.01) ? u_aspect : 1.0;
  vec2 uv = vec2(v_uv.x * asp, v_uv.y);
  vec2 fc = to_iso(u_face_center, asp);
  vec2 le = to_iso(u_left_eye, asp);
  vec2 re = to_iso(u_right_eye, asp);
  vec2 nt = to_iso(u_nose_tip, asp);
  vec2 ch = to_iso(u_chin, asp);

  // Derive face axes from chin -> face_center in isotropic space (never flips on mirrored front camera)
  vec2 axis_v = fc - ch;
  float axis_len = length(axis_v);
  vec2 up_dir = (axis_len > 0.001) ? (axis_v / axis_len) : vec2(0.0, 1.0);
  vec2 right_dir = vec2(up_dir.y, -up_dir.x);
  float R = max(u_face_radius, 0.001);

  if (u_eye_enlarge > 0.001) {
    float rx = R * 0.21;
    float ry = R * 0.16;
    uv = enlarge_eye_elliptical(uv, le, right_dir, up_dir, rx, ry, u_eye_enlarge);
    uv = enlarge_eye_elliptical(uv, re, right_dir, up_dir, rx, ry, u_eye_enlarge);
  }

  if (u_face_slim > 0.001) {
    vec2 rel = (uv - fc) / R;
    float x = dot(rel, right_dir);
    float y = dot(rel, up_dir);

    // Smooth vertical envelope: 0 above eyes, peaks at cheek/jawline (-0.32*R), fades cleanly at chin/neck
    float below_eyes = smoothstep(0.14, -0.06, y);
    float vy = exp(-pow((y + 0.32) / 0.40, 2.0)) * below_eyes;

    // Odd sine curve: 0 at nose/lips (x=0), peaks at cheek/jaw contour (|x|~0.575), 0 in background (|x|>=1.15)
    float hx = sin(clamp(x / 1.15, -1.0, 1.0) * 3.14159265);
    float squeeze = u_face_slim * 0.11 * vy * hx;
    uv += right_dir * (squeeze * R);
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

  vec2 out_uv = vec2(uv.x / asp, uv.y);
  frag_color = texture(u_tex, clamp(out_uv, vec2(0.0), vec2(1.0)));
}
