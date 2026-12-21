#import <CoreVideo/CoreVideo.h>
#import <Foundation/Foundation.h>
#import <Metal/Metal.h>

NS_ASSUME_NONNULL_BEGIN

@interface FarEngineBridge : NSObject

- (nullable instancetype)initWithModelDir:(nullable NSString *)modelDir
                             licenseToken:(nullable NSString *)licenseToken
                                 maxFaces:(uint32_t)maxFaces;

- (void)setBeautyWithSkinSmooth:(float)skinSmooth
                       faceSlim:(float)faceSlim
                     eyeEnlarge:(float)eyeEnlarge
                       noseSlim:(float)noseSlim
                     chinLength:(float)chinLength
                         whiten:(float)whiten;

- (nullable id<MTLTexture>)processPixelBuffer:(CVPixelBufferRef)pixelBuffer
                                  timestampNs:(int64_t)timestampNs
                              rotationDegrees:(int32_t)rotationDegrees
                                   isMirrored:(BOOL)isMirrored;

- (void)releaseGpu;

@end

NS_ASSUME_NONNULL_END
