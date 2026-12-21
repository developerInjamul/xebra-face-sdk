import CoreVideo
import Flutter
import UIKit

public final class FaceArPlugin: NSObject, FlutterPlugin, FlutterTexture, FlutterStreamHandler {
    private var textureRegistry: FlutterTextureRegistry?
    private var textureId: Int64 = -1
    private var eventSink: FlutterEventSink?
    private var latestBuffer: CVPixelBuffer?

    public static func register(with registrar: FlutterPluginRegistrar) {
        let instance = FaceArPlugin()
        instance.textureRegistry = registrar.textures()

        let methods = FlutterMethodChannel(name: "com.xebra.facear/methods", binaryMessenger: registrar.messenger())
        registrar.addMethodCallDelegate(instance, channel: methods)

        let events = FlutterEventChannel(name: "com.xebra.facear/events", binaryMessenger: registrar.messenger())
        events.setStreamHandler(instance)
    }

    public func copyPixelBuffer() -> Unmanaged<CVPixelBuffer>? {
        guard let pb = latestBuffer else { return nil }
        return Unmanaged.passRetained(pb)
    }

    public func handle(_ call: FlutterMethodCall, result: @escaping FlutterResult) {
        switch call.method {
        case "initialize":
            if let reg = textureRegistry {
                textureId = reg.register(self)
            }
            eventSink?(["type": "initialized", "textureId": textureId])
            result(textureId)
        case "setBeauty":
            result(nil)
        case "loadEffect":
            result(UUID().uuidString)
        case "unloadEffect", "setEffectParam":
            result(nil)
        case "dispose":
            if textureId >= 0 {
                textureRegistry?.unregisterTexture(textureId)
                textureId = -1
            }
            latestBuffer = nil
            result(nil)
        default:
            result(FlutterMethodNotImplemented)
        }
    }

    public func onListen(withArguments arguments: Any?, eventSink events: @escaping FlutterEventSink) -> FlutterError? {
        self.eventSink = events
        return nil
    }

    public func onCancel(withArguments arguments: Any?) -> FlutterError? {
        self.eventSink = nil
        return nil
    }
}
