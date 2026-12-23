package com.xebra.facear

import java.io.Closeable

class FaceArEngine(
    modelDir: String? = null,
    licenseToken: String? = null,
    maxFaces: Int = 1,
    qualityTier: Int = 0
) : Closeable {

    private var nativeHandle: Long = nativeCreate(modelDir, licenseToken, maxFaces, qualityTier)

    init {
        check(nativeHandle != 0L) { "Failed to initialize native FaceArEngine" }
    }

    /**
     * Must be called on the active EGL/GL render thread.
     * Returns the processed RGBA 2D texture ID, or <= 0 on error.
     */
    fun processExternalTexture(
        oesTextureId: Int,
        width: Int,
        height: Int,
        timestampNs: Long,
        rotationDegrees: Int,
        isMirrored: Boolean,
        transformMatrix: FloatArray
    ): Int {
        check(nativeHandle != 0L) { "FaceArEngine already closed" }
        return nativeProcessExternalOes(
            nativeHandle,
            oesTextureId,
            width,
            height,
            timestampNs,
            rotationDegrees,
            isMirrored,
            transformMatrix
        )
    }

    fun setBeauty(
        skinSmooth: Float = 0f,
        faceSlim: Float = 0f,
        eyeEnlarge: Float = 0f,
        noseSlim: Float = 0f,
        chinLength: Float = 0f,
        whiten: Float = 0f
    ) {
        if (nativeHandle != 0L) {
            nativeSetBeauty(
                nativeHandle,
                skinSmooth,
                faceSlim,
                eyeEnlarge,
                noseSlim,
                chinLength,
                whiten
            )
        }
    }

    fun setBeauty(config: BeautyConfig) {
        if (nativeHandle != 0L) {
            nativeSetBeautyFull(
                nativeHandle,
                config.skinSmooth,
                config.faceSlim,
                config.eyeEnlarge,
                config.noseSlim,
                config.chinLength,
                config.whiten,
                config.rosy,
                config.acne,
                config.clarity,
                config.sharpen,
                config.face3d,
                config.brightEye,
                config.teethWhiten,
                config.darkCircle,
                config.wrinkles,
                config.vFace,
                config.cheekbone,
                config.forehead,
                config.mouthSize,
                config.smile
            )
        }
    }

    fun processCpuBuffer(
        data: ByteArray,
        width: Int,
        height: Int,
        stride: Int,
        format: PixelFormat,
        timestampNs: Long,
        rotationDegrees: Int = 0,
        isMirrored: Boolean = false
    ): Int {
        check(nativeHandle != 0L) { "FaceArEngine already closed" }
        return nativeProcessCpuBuffer(
            nativeHandle,
            data,
            width,
            height,
            stride,
            format.code,
            timestampNs,
            rotationDegrees,
            isMirrored
        )
    }

    fun loadEffect(path: String): EffectHandle? {
        check(nativeHandle != 0L) { "FaceArEngine already closed" }
        val ptr = nativeLoadEffect(nativeHandle, path)
        return if (ptr != 0L) EffectHandle(ptr) else null
    }

    fun unloadEffect(effect: EffectHandle) {
        if (nativeHandle != 0L && effect.nativePtr != 0L) {
            nativeUnloadEffect(nativeHandle, effect.nativePtr)
        }
    }

    fun setEffectParam(effect: EffectHandle, name: String, value: Float) {
        if (nativeHandle != 0L && effect.nativePtr != 0L) {
            nativeSetEffectParam(nativeHandle, effect.nativePtr, name, value)
        }
    }

    fun updateFace(
        timestampNs: Long,
        confidence: Float,
        bboxX: Float,
        bboxY: Float,
        bboxW: Float,
        bboxH: Float,
        leftEyeX: Float,
        leftEyeY: Float,
        rightEyeX: Float,
        rightEyeY: Float,
        noseX: Float,
        noseY: Float,
        mouthX: Float,
        mouthY: Float,
        chinX: Float,
        chinY: Float,
        headRollDeg: Float = 0f
    ) {
        if (nativeHandle != 0L) {
            nativeUpdateFace(
                nativeHandle,
                timestampNs,
                confidence,
                bboxX,
                bboxY,
                bboxW,
                bboxH,
                leftEyeX,
                leftEyeY,
                rightEyeX,
                rightEyeY,
                noseX,
                noseY,
                mouthX,
                mouthY,
                chinX,
                chinY,
                headRollDeg
            )
        }
    }

    fun updateMesh(
        timestampNs: Long,
        confidence: Float,
        landmarksXyz: FloatArray?,
        landmarkCount: Int,
        headRollDeg: Float = 0f,
        headYawDeg: Float = 0f
    ) {
        if (nativeHandle != 0L) {
            nativeUpdateMesh(
                nativeHandle,
                timestampNs,
                confidence,
                landmarksXyz,
                landmarkCount,
                headRollDeg,
                headYawDeg
            )
        }
    }

    /** Must be called on EGL context loss / onSurfaceDestroyed. */
    fun releaseGpu() {
        if (nativeHandle != 0L) {
            nativeReleaseGpu(nativeHandle)
        }
    }

    override fun close() {
        if (nativeHandle != 0L) {
            nativeDestroy(nativeHandle)
            nativeHandle = 0L
        }
    }

    private external fun nativeCreate(
        modelDir: String?,
        licenseToken: String?,
        maxFaces: Int,
        qualityTier: Int
    ): Long

    private external fun nativeProcessExternalOes(
        handle: Long,
        oesTextureId: Int,
        width: Int,
        height: Int,
        timestampNs: Long,
        rotationDegrees: Int,
        isMirrored: Boolean,
        transformMatrix: FloatArray
    ): Int

    private external fun nativeSetBeauty(
        handle: Long,
        skinSmooth: Float,
        faceSlim: Float,
        eyeEnlarge: Float,
        noseSlim: Float,
        chinLength: Float,
        whiten: Float
    ): Int
    private external fun nativeSetBeautyFull(
        handle: Long,
        skinSmooth: Float,
        faceSlim: Float,
        eyeEnlarge: Float,
        noseSlim: Float,
        chinLength: Float,
        whiten: Float,
        rosy: Float,
        acne: Float,
        clarity: Float,
        sharpen: Float,
        face3d: Float,
        brightEye: Float,
        teethWhiten: Float,
        darkCircle: Float,
        wrinkles: Float,
        vFace: Float,
        cheekbone: Float,
        forehead: Float,
        mouthSize: Float,
        smile: Float
    ): Int
    private external fun nativeProcessCpuBuffer(
        handle: Long,
        buffer: ByteArray,
        width: Int,
        height: Int,
        stride: Int,
        pixelFormat: Int,
        timestampNs: Long,
        rotationDegrees: Int,
        isMirrored: Boolean
    ): Int
    private external fun nativeLoadEffect(handle: Long, path: String): Long
    private external fun nativeUnloadEffect(handle: Long, effectHandle: Long): Int
    private external fun nativeSetEffectParam(
        handle: Long,
        effectHandle: Long,
        name: String,
        value: Float
    ): Int
    private external fun nativeUpdateFace(
        handle: Long,
        timestampNs: Long,
        confidence: Float,
        bboxX: Float,
        bboxY: Float,
        bboxW: Float,
        bboxH: Float,
        leftEyeX: Float,
        leftEyeY: Float,
        rightEyeX: Float,
        rightEyeY: Float,
        noseX: Float,
        noseY: Float,
        mouthX: Float,
        mouthY: Float,
        chinX: Float,
        chinY: Float,
        headRollDeg: Float
    )
    private external fun nativeUpdateMesh(
        handle: Long,
        timestampNs: Long,
        confidence: Float,
        landmarksXyz: FloatArray?,
        landmarkCount: Int,
        headRollDeg: Float,
        headYawDeg: Float
    )
    private external fun nativeReleaseGpu(handle: Long): Int
    private external fun nativeDestroy(handle: Long)

    companion object {
        init {
            System.loadLibrary("far_jni")
        }
    }
}
