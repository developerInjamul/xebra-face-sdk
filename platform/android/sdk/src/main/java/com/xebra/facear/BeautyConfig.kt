package com.xebra.facear

data class BeautyConfig(
    val skinSmooth: Float = 0f,
    val faceSlim: Float = 0f,
    val eyeEnlarge: Float = 0f,
    val noseSlim: Float = 0f,
    val chinLength: Float = 0f,
    val whiten: Float = 0f,
    val rosy: Float = 0f,
    val acne: Float = 0f,
    val clarity: Float = 0f,
    val sharpen: Float = 0f,
    val face3d: Float = 0f,
    val brightEye: Float = 0f,
    val teethWhiten: Float = 0f,
    val darkCircle: Float = 0f,
    val wrinkles: Float = 0f,
    val vFace: Float = 0f,
    val cheekbone: Float = 0f,
    val forehead: Float = 0f,
    val mouthSize: Float = 0f,
    val smile: Float = 0f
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
