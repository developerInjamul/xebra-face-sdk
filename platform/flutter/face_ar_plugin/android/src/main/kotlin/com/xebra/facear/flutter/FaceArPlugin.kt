package com.xebra.facear.flutter

import com.xebra.facear.BeautyConfig
import com.xebra.facear.EffectHandle
import com.xebra.facear.FaceArEngine
import io.flutter.embedding.engine.plugins.FlutterPlugin
import io.flutter.plugin.common.EventChannel
import io.flutter.plugin.common.MethodCall
import io.flutter.plugin.common.MethodChannel
import io.flutter.view.TextureRegistry
import java.util.UUID

class FaceArPlugin : FlutterPlugin, MethodChannel.MethodCallHandler, EventChannel.StreamHandler {
    private lateinit var methodChannel: MethodChannel
    private lateinit var eventChannel: EventChannel
    private lateinit var textureRegistry: TextureRegistry

    private var eventSink: EventChannel.EventSink? = null
    private var textureEntry: TextureRegistry.SurfaceTextureEntry? = null
    private var engine: FaceArEngine? = null
    private val effects = mutableMapOf<String, EffectHandle>()

    override fun onAttachedToEngine(binding: FlutterPlugin.FlutterPluginBinding) {
        textureRegistry = binding.textureRegistry
        methodChannel = MethodChannel(binding.binaryMessenger, "com.xebra.facear/methods")
        methodChannel.setMethodCallHandler(this)
        eventChannel = EventChannel(binding.binaryMessenger, "com.xebra.facear/events")
        eventChannel.setStreamHandler(this)
    }

    override fun onMethodCall(call: MethodCall, result: MethodChannel.Result) {
        when (call.method) {
            "initialize" -> {
                val modelDir = call.argument<String>("modelDir")
                val token = call.argument<String>("licenseToken")
                val width = call.argument<Int>("width") ?: 720
                val height = call.argument<Int>("height") ?: 1280

                textureEntry = textureRegistry.createSurfaceTexture().apply {
                    surfaceTexture().setDefaultBufferSize(width, height)
                }
                engine = FaceArEngine(modelDir = modelDir, licenseToken = token)
                eventSink?.success(mapOf("type" to "initialized", "textureId" to textureEntry?.id()))
                result.success(textureEntry?.id())
            }
            "setBeauty" -> {
                val cfg = BeautyConfig(
                    skinSmooth = (call.argument<Double>("skinSmooth") ?: 0.0).toFloat(),
                    faceSlim = (call.argument<Double>("faceSlim") ?: 0.0).toFloat(),
                    eyeEnlarge = (call.argument<Double>("eyeEnlarge") ?: 0.0).toFloat(),
                    noseSlim = (call.argument<Double>("noseSlim") ?: 0.0).toFloat(),
                    chinLength = (call.argument<Double>("chinLength") ?: 0.0).toFloat(),
                    whiten = (call.argument<Double>("whiten") ?: 0.0).toFloat()
                )
                engine?.setBeauty(cfg)
                result.success(null)
            }
            "loadEffect" -> {
                val path = call.argument<String>("path") ?: ""
                val handle = engine?.loadEffect(path)
                if (handle == null) {
                    result.error("EFFECT_ERROR", "Failed to load effect at $path", null)
                    return
                }
                val id = UUID.randomUUID().toString()
                effects[id] = handle
                result.success(id)
            }
            "unloadEffect" -> {
                val id = call.argument<String>("id")
                effects.remove(id)?.let { engine?.unloadEffect(it) }
                result.success(null)
            }
            "setEffectParam" -> {
                val id = call.argument<String>("id")
                val name = call.argument<String>("name") ?: ""
                val value = (call.argument<Double>("value") ?: 0.0).toFloat()
                effects[id]?.let { engine?.setEffectParam(it, name, value) }
                result.success(null)
            }
            "dispose" -> {
                cleanup()
                result.success(null)
            }
            else -> result.notImplemented()
        }
    }

    private fun cleanup() {
        effects.values.forEach { engine?.unloadEffect(it) }
        effects.clear()
        engine?.releaseGpu()
        engine?.close()
        engine = null
        textureEntry?.release()
        textureEntry = null
    }

    override fun onListen(arguments: Any?, events: EventChannel.EventSink?) {
        eventSink = events
    }

    override fun onCancel(arguments: Any?) {
        eventSink = null
    }

    override fun onDetachedFromEngine(binding: FlutterPlugin.FlutterPluginBinding) {
        cleanup()
        methodChannel.setMethodCallHandler(null)
        eventChannel.setStreamHandler(null)
    }
}
