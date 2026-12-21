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
    private external fun nativeReleaseGpu(handle: Long): Int
    private external fun nativeDestroy(handle: Long)

    companion object {
        init {
            System.loadLibrary("far_jni")
        }
    }
}
