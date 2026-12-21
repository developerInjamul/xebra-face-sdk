package com.xebra.facear.samples.rtc

import com.xebra.facear.BeautyConfig
import com.xebra.facear.FaceArEngine
import com.xebra.facear.PixelFormat

/**
 * Minimal RTC video-frame processor showing how an external WebRTC / Agora / LiveKit
 * pipeline feeds camera frames into FaceArEngine without using CameraX.
 */
class RtcFrameProcessorSample {
    private val engine = FaceArEngine().apply {
        setBeauty(BeautyConfig(skinSmooth = 0.5f, whiten = 0.2f))
    }

    /** Call on your RTC EGL render thread for OES textures. */
    fun onExternalTextureFrame(
        oesTexId: Int,
        width: Int,
        height: Int,
        timestampNs: Long,
        rotationDegrees: Int,
        isMirrored: Boolean,
        transformMatrix: FloatArray
    ): Int {
        return engine.processExternalTexture(
            oesTextureId = oesTexId,
            width = width,
            height = height,
            timestampNs = timestampNs,
            rotationDegrees = rotationDegrees,
            isMirrored = isMirrored,
            transformMatrix = transformMatrix
        )
    }

    /** Call for CPU NV21 / RGBA8888 RTC frames. */
    fun onCpuFrame(
        bytes: ByteArray,
        width: Int,
        height: Int,
        stride: Int,
        timestampNs: Long
    ): Int {
        return engine.processCpuBuffer(
            data = bytes,
            width = width,
            height = height,
            stride = stride,
            format = PixelFormat.NV21,
            timestampNs = timestampNs
        )
    }

    fun releaseGpu() = engine.releaseGpu()
    fun close() = engine.close()
}
