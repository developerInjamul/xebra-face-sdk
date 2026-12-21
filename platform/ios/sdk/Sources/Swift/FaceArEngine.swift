import CoreVideo
import Metal

public struct BeautyConfig {
    public var skinSmooth: Float
    public var faceSlim: Float
    public var eyeEnlarge: Float
    public var noseSlim: Float
    public var chinLength: Float
    public var whiten: Float

    public init(
        skinSmooth: Float = 0,
        faceSlim: Float = 0,
        eyeEnlarge: Float = 0,
        noseSlim: Float = 0,
        chinLength: Float = 0,
        whiten: Float = 0
    ) {
        self.skinSmooth = skinSmooth
        self.faceSlim = faceSlim
        self.eyeEnlarge = eyeEnlarge
        self.noseSlim = noseSlim
        self.chinLength = chinLength
        self.whiten = whiten
    }
}

public final class FaceArEngine {
    private let bridge: FarEngineBridge

    public init?(modelDir: String? = nil, licenseToken: String? = nil, maxFaces: UInt32 = 1) {
        guard let b = FarEngineBridge(modelDir: modelDir, licenseToken: licenseToken, maxFaces: maxFaces) else {
            return nil
        }
        self.bridge = b
    }

    public func setBeauty(_ config: BeautyConfig) {
        bridge.setBeautyWithSkinSmooth(
            config.skinSmooth,
            faceSlim: config.faceSlim,
            eyeEnlarge: config.eyeEnlarge,
            noseSlim: config.noseSlim,
            chinLength: config.chinLength,
            whiten: config.whiten
        )
    }

    public func process(
        pixelBuffer: CVPixelBuffer,
        timestampNs: Int64,
        rotationDegrees: Int32 = 0,
        isMirrored: Bool = true
    ) -> MTLTexture? {
        return bridge.processPixelBuffer(
            pixelBuffer,
            timestampNs: timestampNs,
            rotationDegrees: rotationDegrees,
            isMirrored: isMirrored
        )
    }

    public func releaseGpu() {
        bridge.releaseGpu()
    }
}
