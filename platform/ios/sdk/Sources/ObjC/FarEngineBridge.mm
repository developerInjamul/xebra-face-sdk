#import "FarEngineBridge.h"
#include "core/api/far.h"

@implementation FarEngineBridge {
  far_engine_t _engine;
  CVMetalTextureCacheRef _textureCache;
}

- (nullable instancetype)initWithModelDir:(nullable NSString *)modelDir
                             licenseToken:(nullable NSString *)licenseToken
                                 maxFaces:(uint32_t)maxFaces {
  self = [super init];
  if (self == nil) return nil;

  far_config_t cfg = far_config_default();
  cfg.max_faces = maxFaces > 0 ? maxFaces : 1u;
  cfg.model_dir = modelDir ? [modelDir UTF8String] : nullptr;
  cfg.license_token = licenseToken ? [licenseToken UTF8String] : nullptr;

  if (far_engine_create(&cfg, &_engine) != FAR_STATUS_OK) {
    return nil;
  }

  id<MTLDevice> dev = MTLCreateSystemDefaultDevice();
  if (dev != nil) {
    CVMetalTextureCacheCreate(kCFAllocatorDefault, nullptr, dev, nullptr, &_textureCache);
  }
  return self;
}

- (void)setBeautyWithSkinSmooth:(float)skinSmooth
                       faceSlim:(float)faceSlim
                     eyeEnlarge:(float)eyeEnlarge
                       noseSlim:(float)noseSlim
                     chinLength:(float)chinLength
                         whiten:(float)whiten {
  if (_engine == nullptr) return;
  far_beauty_params_t params = far_beauty_params_default();
  params.skin_smooth = skinSmooth;
  params.face_slim = faceSlim;
  params.eye_enlarge = eyeEnlarge;
  params.nose_slim = noseSlim;
  params.chin_length = chinLength;
  params.whiten = whiten;
  far_set_beauty(_engine, &params);
}

- (nullable id<MTLTexture>)processPixelBuffer:(CVPixelBufferRef)pixelBuffer
                                  timestampNs:(int64_t)timestampNs
                              rotationDegrees:(int32_t)rotationDegrees
                                   isMirrored:(BOOL)isMirrored {
  if (_engine == nullptr || _textureCache == nullptr || pixelBuffer == nullptr) return nil;

  const size_t w = CVPixelBufferGetWidth(pixelBuffer);
  const size_t h = CVPixelBufferGetHeight(pixelBuffer);
  CVMetalTextureRef cvTex = nullptr;
  const CVReturn rc = CVMetalTextureCacheCreateTextureFromImage(
      kCFAllocatorDefault, _textureCache, pixelBuffer, nullptr, MTLPixelFormatBGRA8Unorm, w, h, 0,
      &cvTex);
  if (rc != kCVReturnSuccess || cvTex == nullptr) return nil;

  id<MTLTexture> inMtl = CVMetalTextureGetTexture(cvTex);
  far_frame_t frame = far_frame_default();
  frame.width = static_cast<uint32_t>(w);
  frame.height = static_cast<uint32_t>(h);
  frame.format = FAR_PIXEL_FORMAT_BGRA8888;
  frame.timestamp_ns = timestampNs;
  frame.rotation_degrees = rotationDegrees;
  frame.is_mirrored = isMirrored ? 1u : 0u;
  frame.texture_id = 1u;
  frame.native_handle = (__bridge void *)inMtl;

  far_texture_t outTex = far_texture_default();
  const far_status_t st = far_engine_process(_engine, &frame, &outTex);
  id<MTLTexture> result = (st == FAR_STATUS_OK && outTex.native_handle != nullptr)
                              ? (__bridge id<MTLTexture>)outTex.native_handle
                              : nil;
  CFRelease(cvTex);
  return result;
}

- (void)releaseGpu {
  if (_engine != nullptr) {
    far_engine_release_gpu(_engine);
  }
  if (_textureCache != nullptr) {
    CVMetalTextureCacheFlush(_textureCache, 0);
  }
}

- (void)dealloc {
  [self releaseGpu];
  if (_textureCache != nullptr) {
    CFRelease(_textureCache);
    _textureCache = nullptr;
  }
  if (_engine != nullptr) {
    far_engine_destroy(_engine);
    _engine = nullptr;
  }
}

@end
