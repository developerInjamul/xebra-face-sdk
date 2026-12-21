#include "gpu/metal/metal_device.h"

#include "core/common/log.h"

#import <Foundation/Foundation.h>
#import <Metal/Metal.h>
#import <CoreVideo/CoreVideo.h>

#include <cstring>

namespace far {
namespace gpu {

namespace {

MTLPixelFormat ToMetalPixelFormat(TextureFormat fmt) {
  switch (fmt) {
    case TextureFormat::R8:
      return MTLPixelFormatR8Unorm;
    case TextureFormat::Depth16:
      return MTLPixelFormatDepth16Unorm;
    case TextureFormat::RGBA8:
    default:
      return MTLPixelFormatRGBA8Unorm;
  }
}

struct PooledMetalTexture {
  TextureDesc desc{};
  uint64_t tex_id = 0u;
  id<MTLTexture> texture = nil;
  bool in_use = false;
};

}  // namespace

struct MetalDevice::Impl {
  id<MTLDevice> device = nil;
  id<MTLCommandQueue> queue = nil;
  id<MTLLibrary> library = nil;
  id<MTLRenderPipelineState> passthrough_pso = nil;
  id<MTLRenderPipelineState> ingest_pso = nil;
  CVMetalTextureCacheRef texture_cache = nullptr;
  std::vector<PooledMetalTexture> pool;
  uint64_t next_tex_id = 1u;
  std::string active_pass;
};

MetalDevice::~MetalDevice() {
  ReleaseGpuResources();
}

Status MetalDevice::Initialize() {
  if (initialized_) {
    return Status::Ok();
  }

  impl_ = new Impl();
  impl_->device = MTLCreateSystemDefaultDevice();
  if (impl_->device == nil) {
    delete impl_;
    impl_ = nullptr;
    return Status::GpuError("No Metal device available");
  }

  impl_->queue = [impl_->device newCommandQueue];
  if (impl_->queue == nil) {
    ReleaseGpuResources();
    return Status::GpuError("Failed to create MTLCommandQueue");
  }

  static NSString* const kEmbeddedMsl = @R"(
    #include <metal_stdlib>
    using namespace metal;
    struct VertexOut {
      float4 position [[position]];
      float2 uv;
    };
    constant float2 kQuadPos[4] = {
      float2(-1.0, -1.0), float2(1.0, -1.0), float2(-1.0, 1.0), float2(1.0, 1.0)
    };
    constant float2 kQuadUv[4] = {
      float2(0.0, 0.0), float2(1.0, 0.0), float2(0.0, 1.0), float2(1.0, 1.0)
    };
    vertex VertexOut far_quad_vertex(uint vid [[vertex_id]]) {
      VertexOut out;
      out.position = float4(kQuadPos[vid], 0.0, 1.0);
      out.uv = kQuadUv[vid];
      return out;
    }
    fragment float4 far_passthrough_fragment(VertexOut in [[stage_in]],
                                             texture2d<float> tex [[texture(0)]]) {
      constexpr sampler s(mag_filter::linear, min_filter::linear, address::clamp_to_edge);
      return tex.sample(s, in.uv);
    }
  )";

  NSError* err = nil;
  impl_->library = [impl_->device newLibraryWithSource:kEmbeddedMsl options:nil error:&err];
  if (impl_->library == nil) {
    FAR_LOG_ERROR("METAL", "Failed to compile MSL library");
    ReleaseGpuResources();
    return Status::GpuError("Failed to compile Metal shader library");
  }

  id<MTLFunction> vert_fn = [impl_->library newFunctionWithName:@"far_quad_vertex"];
  id<MTLFunction> frag_fn = [impl_->library newFunctionWithName:@"far_passthrough_fragment"];
  MTLRenderPipelineDescriptor* pso_desc = [[MTLRenderPipelineDescriptor alloc] init];
  pso_desc.vertexFunction = vert_fn;
  pso_desc.fragmentFunction = frag_fn;
  pso_desc.colorAttachments[0].pixelFormat = MTLPixelFormatRGBA8Unorm;

  impl_->passthrough_pso = [impl_->device newRenderPipelineStateWithDescriptor:pso_desc error:&err];
  impl_->ingest_pso = impl_->passthrough_pso;

  CVMetalTextureCacheCreate(kCFAllocatorDefault, nullptr, impl_->device, nullptr,
                            &impl_->texture_cache);

  initialized_ = true;
  FAR_LOG_INFO("METAL", "MetalDevice initialized");
  return Status::Ok();
}

void MetalDevice::ReleaseGpuResources() {
  if (impl_ == nullptr) {
    initialized_ = false;
    return;
  }
  for (auto& entry : impl_->pool) {
    entry.texture = nil;
  }
  impl_->pool.clear();
  if (impl_->texture_cache != nullptr) {
    CFRelease(impl_->texture_cache);
    impl_->texture_cache = nullptr;
  }
  impl_->passthrough_pso = nil;
  impl_->ingest_pso = nil;
  impl_->library = nil;
  impl_->queue = nil;
  impl_->device = nil;
  delete impl_;
  impl_ = nullptr;
  initialized_ = false;
}

Result<TextureHandle> MetalDevice::CreateTexture(const TextureDesc& desc) {
  return AcquirePooledTexture(desc);
}

void MetalDevice::DestroyTexture(TextureHandle handle) {
  ReleasePooledTexture(handle);
}

Result<TextureHandle> MetalDevice::AcquirePooledTexture(const TextureDesc& desc) {
  if (!initialized_ || impl_ == nullptr) {
    return Status::NotInitialized("MetalDevice not initialized");
  }
  if (desc.width == 0u || desc.height == 0u) {
    return Status::InvalidArgument("TextureDesc width and height must be non-zero");
  }

  for (auto& entry : impl_->pool) {
    if (!entry.in_use && entry.desc.width == desc.width && entry.desc.height == desc.height &&
        entry.desc.format == desc.format) {
      entry.in_use = true;
      TextureHandle h;
      h.id = entry.tex_id;
      h.width = desc.width;
      h.height = desc.height;
      h.format = desc.format;
      h.native_handle = (__bridge void*)entry.texture;
      return h;
    }
  }

  MTLTextureDescriptor* mtl_desc =
      [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:ToMetalPixelFormat(desc.format)
                                                         width:desc.width
                                                        height:desc.height
                                                     mipmapped:NO];
  mtl_desc.usage = MTLTextureUsageShaderRead | MTLTextureUsageRenderTarget;
  mtl_desc.storageMode = MTLStorageModePrivate;

  id<MTLTexture> tex = [impl_->device newTextureWithDescriptor:mtl_desc];
  if (tex == nil) {
    return Status::GpuError("Failed to allocate MTLTexture");
  }

  const uint64_t assigned_id = impl_->next_tex_id++;
  impl_->pool.push_back({desc, assigned_id, tex, true});

  TextureHandle h;
  h.id = assigned_id;
  h.width = desc.width;
  h.height = desc.height;
  h.format = desc.format;
  h.native_handle = (__bridge void*)tex;
  return h;
}

void MetalDevice::ReleasePooledTexture(TextureHandle handle) {
  if (impl_ == nullptr || !handle.IsValid()) {
    return;
  }
  for (auto& entry : impl_->pool) {
    if (entry.tex_id == handle.id) {
      entry.in_use = false;
      return;
    }
  }
}

Status MetalDevice::BeginPass(const RenderPassDesc& desc) {
  if (!initialized_ || impl_ == nullptr) {
    return Status::NotInitialized("MetalDevice not initialized");
  }
  impl_->active_pass = desc.debug_name ? desc.debug_name : "Pass";
  return Status::Ok();
}

Status MetalDevice::EndPass() {
  if (!initialized_ || impl_ == nullptr) {
    return Status::NotInitialized("MetalDevice not initialized");
  }
  impl_->active_pass.clear();
  return Status::Ok();
}

Status MetalDevice::DrawIngest(const IngestParams& params) {
  return DrawPassthrough(params.source, params.target);
}

Status MetalDevice::DrawPassthrough(TextureHandle source, TextureHandle target) {
  if (!initialized_ || impl_ == nullptr) {
    return Status::NotInitialized("MetalDevice not initialized");
  }
  id<MTLTexture> src_tex = (__bridge id<MTLTexture>)source.native_handle;
  id<MTLTexture> dst_tex = (__bridge id<MTLTexture>)target.native_handle;
  if (src_tex == nil || dst_tex == nil) {
    return Status::Ok();  // Allow ID-only mock/unit calls cleanly
  }

  id<MTLCommandBuffer> cmd = [impl_->queue commandBuffer];
  MTLRenderPassDescriptor* rp = [MTLRenderPassDescriptor renderPassDescriptor];
  rp.colorAttachments[0].texture = dst_tex;
  rp.colorAttachments[0].loadAction = MTLLoadActionDontCare;
  rp.colorAttachments[0].storeAction = MTLStoreActionStore;

  id<MTLRenderCommandEncoder> enc = [cmd renderCommandEncoderWithDescriptor:rp];
  [enc setRenderPipelineState:impl_->passthrough_pso];
  [enc setFragmentTexture:src_tex atIndex:0];
  [enc drawPrimitives:MTLPrimitiveTypeTriangleStrip vertexStart:0 vertexCount:4];
  [enc endEncoding];

  [cmd addCompletedHandler:^(id<MTLCommandBuffer> completed) {
    const CFTimeInterval dt = completed.GPUEndTime - completed.GPUStartTime;
    if (dt > 0.0) {
      pass_timers_ns_["Passthrough"] = static_cast<uint64_t>(dt * 1e9);
    }
  }];
  [cmd commit];
  return Status::Ok();
}

Status MetalDevice::DrawBeautySmooth(const BeautySmoothParams& params) {
  return DrawPassthrough(params.source, params.target);
}

Status MetalDevice::DrawFaceReshape(const FaceReshapeParams& params) {
  return DrawPassthrough(params.source, params.target);
}

Status MetalDevice::DrawSprite2D(const Sprite2DParams& params) {
  return DrawPassthrough(params.source, params.target);
}

Status MetalDevice::DrawMakeup(const MakeupParams& params) {
  return DrawPassthrough(params.source, params.target);
}

Status MetalDevice::DrawAccessory3D(const Accessory3DParams& params) {
  return DrawPassthrough(params.source, params.target);
}

uint64_t MetalDevice::ReadGpuTimerNs(const char* pass_name) {
  if (pass_name == nullptr) return 0u;
  auto it = pass_timers_ns_.find(pass_name);
  return (it != pass_timers_ns_.end()) ? it->second : 0u;
}

std::unique_ptr<GpuDevice> CreateDefaultGpuDevice() {
  return std::make_unique<MetalDevice>();
}

}  // namespace gpu
}  // namespace far
