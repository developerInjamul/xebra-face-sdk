#include <metal_stdlib>
using namespace metal;

struct VertexOut {
  float4 position [[position]];
  float2 uv;
};

constant float2 kQuadPos[4] = {
  float2(-1.0, -1.0),
  float2( 1.0, -1.0),
  float2(-1.0,  1.0),
  float2( 1.0,  1.0)
};

// Canonical UV origin: (0, 0) bottom-left, (1, 1) top-right (matches GLES 1:1)
constant float2 kQuadUv[4] = {
  float2(0.0, 0.0),
  float2(1.0, 0.0),
  float2(0.0, 1.0),
  float2(1.0, 1.0)
};

struct IngestUniforms {
  float4x4 tex_matrix;
  int rotation_degrees;
  int is_mirrored;
};

vertex VertexOut far_quad_vertex(uint vid [[vertex_id]]) {
  VertexOut out;
  out.position = float4(kQuadPos[vid], 0.0, 1.0);
  out.uv = kQuadUv[vid];
  return out;
}

vertex VertexOut far_ingest_vertex(uint vid [[vertex_id]],
                                   constant IngestUniforms& u [[buffer(0)]]) {
  VertexOut out;
  out.position = float4(kQuadPos[vid], 0.0, 1.0);
  float2 uv = kQuadUv[vid];
  if (u.is_mirrored != 0) {
    uv.x = 1.0 - uv.x;
  }
  float2 centered = uv - float2(0.5);
  float2 rotated = centered;
  if (u.rotation_degrees == 90) {
    rotated = float2(centered.y, -centered.x);
  } else if (u.rotation_degrees == 180) {
    rotated = float2(-centered.x, -centered.y);
  } else if (u.rotation_degrees == 270) {
    rotated = float2(-centered.y, centered.x);
  }
  uv = rotated + float2(0.5);
  // Flip Y for Metal top-left sampled CVPixelBuffer texture coordinates
  float2 metal_uv = float2(uv.x, 1.0 - uv.y);
  out.uv = (u.tex_matrix * float4(metal_uv, 0.0, 1.0)).xy;
  return out;
}

fragment float4 far_passthrough_fragment(VertexOut in [[stage_in]],
                                         texture2d<float> tex [[texture(0)]]) {
  constexpr sampler s(mag_filter::linear, min_filter::linear, address::clamp_to_edge);
  return tex.sample(s, float2(in.uv.x, 1.0 - in.uv.y));
}
