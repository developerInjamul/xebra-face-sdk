#include "core/render/render_graph.h"

#include <cstring>

namespace far {
namespace render {

Result<gpu::TextureHandle> RenderGraph::Execute(
    gpu::GpuDevice& device,
    const far_frame_t& in_frame,
    const beauty::BeautyFramePlan* beauty_plan,
    const std::vector<effects::EffectRenderPlan>* effect_plans) {
  Status init_st = device.Initialize();
  if (!init_st.ok()) {
    return init_st;
  }

  // Return previous frame's output texture to the pool now that a new frame begins.
  if (last_output_.IsValid()) {
    device.ReleasePooledTexture(last_output_);
    last_output_ = {};
  }

  const bool swap_dims = (in_frame.rotation_degrees == 90 || in_frame.rotation_degrees == 270);
  const uint32_t out_w = swap_dims ? in_frame.height : in_frame.width;
  const uint32_t out_h = swap_dims ? in_frame.width : in_frame.height;

  gpu::TextureDesc target_desc;
  target_desc.width = out_w;
  target_desc.height = out_h;
  target_desc.format = gpu::TextureFormat::RGBA8;
  target_desc.usage_flags = static_cast<uint32_t>(gpu::TextureUsage::Sampled) |
                            static_cast<uint32_t>(gpu::TextureUsage::RenderTarget);

  Result<gpu::TextureHandle> current_res = device.AcquirePooledTexture(target_desc);
  if (!current_res.ok()) {
    return current_res.status();
  }
  gpu::TextureHandle current_tex = current_res.value();

  gpu::IngestParams ingest;
  ingest.source.id = in_frame.texture_id;
  ingest.source.width = in_frame.width;
  ingest.source.height = in_frame.height;
  ingest.source.native_handle = in_frame.native_handle;
  ingest.target = current_tex;
  std::memcpy(ingest.transform_matrix, in_frame.transform_matrix, sizeof(ingest.transform_matrix));
  ingest.rotation_degrees = in_frame.rotation_degrees;
  ingest.is_mirrored = (in_frame.is_mirrored != 0u);
  ingest.is_external_oes = (in_frame.format == FAR_PIXEL_FORMAT_EXTERNAL_OES);

  Status ingest_st = device.DrawIngest(ingest);
  if (!ingest_st.ok()) {
    device.ReleasePooledTexture(current_tex);
    return ingest_st;
  }

  bool ran_beauty = false;
  if (beauty_plan != nullptr && beauty_plan->run_smoothing) {
    Result<gpu::TextureHandle> next_res = device.AcquirePooledTexture(target_desc);
    if (!next_res.ok()) {
      device.ReleasePooledTexture(current_tex);
      return next_res.status();
    }
    gpu::BeautySmoothParams smooth;
    smooth.source = current_tex;
    smooth.target = next_res.value();
    smooth.smooth_strength = beauty_plan->skin_smooth;
    smooth.whiten_strength = beauty_plan->whiten;
    smooth.face_center[0] = beauty_plan->mask.face_center.x;
    smooth.face_center[1] = beauty_plan->mask.face_center.y;
    smooth.face_radii[0] = beauty_plan->mask.face_radii.x;
    smooth.face_radii[1] = beauty_plan->mask.face_radii.y;
    smooth.left_eye[0] = beauty_plan->mask.left_eye_center.x;
    smooth.left_eye[1] = beauty_plan->mask.left_eye_center.y;
    smooth.right_eye[0] = beauty_plan->mask.right_eye_center.x;
    smooth.right_eye[1] = beauty_plan->mask.right_eye_center.y;
    smooth.eye_radius = beauty_plan->mask.eye_radius;
    smooth.mouth_center[0] = beauty_plan->mask.mouth_center.x;
    smooth.mouth_center[1] = beauty_plan->mask.mouth_center.y;
    smooth.mouth_radii[0] = beauty_plan->mask.mouth_radii.x;
    smooth.mouth_radii[1] = beauty_plan->mask.mouth_radii.y;

    Status st = device.DrawBeautySmooth(smooth);
    device.ReleasePooledTexture(current_tex);
    if (!st.ok()) {
      device.ReleasePooledTexture(next_res.value());
      return st;
    }
    current_tex = next_res.value();
    ran_beauty = true;
  }

  if (beauty_plan != nullptr && beauty_plan->run_reshape) {
    Result<gpu::TextureHandle> next_res = device.AcquirePooledTexture(target_desc);
    if (!next_res.ok()) {
      device.ReleasePooledTexture(current_tex);
      return next_res.status();
    }
    gpu::FaceReshapeParams reshape;
    reshape.source = current_tex;
    reshape.target = next_res.value();
    reshape.face_center[0] = beauty_plan->reshape.face_center.x;
    reshape.face_center[1] = beauty_plan->reshape.face_center.y;
    reshape.left_eye[0] = beauty_plan->reshape.left_eye.x;
    reshape.left_eye[1] = beauty_plan->reshape.left_eye.y;
    reshape.right_eye[0] = beauty_plan->reshape.right_eye.x;
    reshape.right_eye[1] = beauty_plan->reshape.right_eye.y;
    reshape.nose_tip[0] = beauty_plan->reshape.nose_tip.x;
    reshape.nose_tip[1] = beauty_plan->reshape.nose_tip.y;
    reshape.chin[0] = beauty_plan->reshape.chin.x;
    reshape.chin[1] = beauty_plan->reshape.chin.y;
    reshape.face_radius = beauty_plan->reshape.face_radius;
    reshape.face_slim = beauty_plan->reshape.face_slim;
    reshape.eye_enlarge = beauty_plan->reshape.eye_enlarge;
    reshape.nose_slim = beauty_plan->reshape.nose_slim;
    reshape.chin_length = beauty_plan->reshape.chin_length;

    Status st = device.DrawFaceReshape(reshape);
    device.ReleasePooledTexture(current_tex);
    if (!st.ok()) {
      device.ReleasePooledTexture(next_res.value());
      return st;
    }
    current_tex = next_res.value();
    ran_beauty = true;
  }

  if (effect_plans != nullptr) {
    for (const auto& plan : *effect_plans) {
      for (const auto& node : plan.active_nodes) {
        if (node.type == effects::EffectNodeType::Beauty) {
          continue;
        }
        Result<gpu::TextureHandle> next_res = device.AcquirePooledTexture(target_desc);
        if (!next_res.ok()) {
          device.ReleasePooledTexture(current_tex);
          return next_res.status();
        }
        Status st = Status::Ok();
        const float face_w_scale = (beauty_plan != nullptr && beauty_plan->mask.valid)
                                       ? (beauty_plan->mask.face_radii.x * 3.2f)
                                       : 1.0f;
        if (node.type == effects::EffectNodeType::Sprite2D) {
          gpu::Sprite2DParams sp;
          sp.source = current_tex;
          sp.target = next_res.value();
          sp.anchor_uv[0] = node.anchor_uv.x;
          sp.anchor_uv[1] = node.anchor_uv.y;
          sp.size_uv[0] = 0.09f * node.scale * face_w_scale;
          sp.size_uv[1] = 0.09f * node.scale * face_w_scale;
          sp.opacity = node.opacity;
          sp.roll_rad = node.roll_rad;
          st = device.DrawSprite2D(sp);
        } else if (node.type == effects::EffectNodeType::Makeup) {
          gpu::MakeupParams mk;
          mk.source = current_tex;
          mk.target = next_res.value();
          mk.opacity = node.opacity;
          if (beauty_plan != nullptr && beauty_plan->mask.valid) {
            mk.mouth_center[0] = beauty_plan->mask.mouth_center.x;
            mk.mouth_center[1] = beauty_plan->mask.mouth_center.y;
            mk.mouth_radii[0] = beauty_plan->mask.mouth_radii.x;
            mk.mouth_radii[1] = beauty_plan->mask.mouth_radii.y;
            mk.left_eye[0] = beauty_plan->mask.left_eye_center.x;
            mk.left_eye[1] = beauty_plan->mask.left_eye_center.y;
            mk.right_eye[0] = beauty_plan->mask.right_eye_center.x;
            mk.right_eye[1] = beauty_plan->mask.right_eye_center.y;
            mk.eye_radius = beauty_plan->mask.eye_radius;
          }
          mk.mode = (node.anchor_uv.y > 0.55f) ? 0 : 1;
          st = device.DrawMakeup(mk);
        } else if (node.type == effects::EffectNodeType::Accessory3D) {
          gpu::Accessory3DParams acc;
          acc.source = current_tex;
          acc.target = next_res.value();
          acc.anchor_uv[0] = node.anchor_uv.x;
          acc.anchor_uv[1] = node.anchor_uv.y;
          acc.scale = node.scale * face_w_scale;
          acc.opacity = node.opacity;
          acc.roll_rad = node.roll_rad;
          acc.depth_occlusion = node.depth_occlusion;
          st = device.DrawAccessory3D(acc);
        }
        device.ReleasePooledTexture(current_tex);
        if (!st.ok()) {
          device.ReleasePooledTexture(next_res.value());
          return st;
        }
        current_tex = next_res.value();
        ran_beauty = true;
      }
    }
  }

  if (!ran_beauty) {
    Result<gpu::TextureHandle> out_res = device.AcquirePooledTexture(target_desc);
    if (!out_res.ok()) {
      device.ReleasePooledTexture(current_tex);
      return out_res.status();
    }
    const gpu::TextureHandle out_tex = out_res.value();

    Status pass_st = device.DrawPassthrough(current_tex, out_tex);
    device.ReleasePooledTexture(current_tex);
    if (!pass_st.ok()) {
      device.ReleasePooledTexture(out_tex);
      return pass_st;
    }
    current_tex = out_tex;
  }

  last_output_ = current_tex;
  return current_tex;
}

void RenderGraph::ReleaseGpu(gpu::GpuDevice& device) {
  if (last_output_.IsValid()) {
    device.ReleasePooledTexture(last_output_);
    last_output_ = {};
  }
  device.ReleaseGpuResources();
}

}  // namespace render
}  // namespace far
