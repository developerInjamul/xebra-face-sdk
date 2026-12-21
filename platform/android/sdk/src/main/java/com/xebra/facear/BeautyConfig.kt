package com.xebra.facear

data class BeautyConfig(
    val skinSmooth: Float = 0f,
    val faceSlim: Float = 0f,
    val eyeEnlarge: Float = 0f,
    val noseSlim: Float = 0f,
    val chinLength: Float = 0f,
    val whiten: Float = 0f
)

enum class PixelFormat(val code: Int) {
    RGBA8888(0),
    BGRA8888(1),
    NV21(2),
    NV12(3),
    EXTERNAL_OES(4)
}

class EffectHandle internal constructor(
    internal val nativePtr: Long
)
