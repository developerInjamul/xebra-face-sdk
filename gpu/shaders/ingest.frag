#version 300 es
#extension GL_OES_EGL_image_external_essl3 : require
precision mediump float;

uniform samplerExternalOES u_external_tex;
in vec2 v_uv;
out vec4 frag_color;

void main() {
  frag_color = texture(u_external_tex, v_uv);
}
