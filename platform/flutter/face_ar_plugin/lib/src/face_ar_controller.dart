import 'dart:async';
import 'package:flutter/services.dart';
import 'beauty_params.dart';

/// Typed Dart controller for the native Face AR texture pipeline.
/// Frames are rendered directly to Flutter's TextureRegistry (zero channel copies).
class FaceArController {
  static const MethodChannel _channel = MethodChannel('com.xebra.facear/methods');
  static const EventChannel _events = EventChannel('com.xebra.facear/events');

  int? _textureId;
  int? get textureId => _textureId;

  Stream<Map<dynamic, dynamic>> get events =>
      _events.receiveBroadcastStream().cast<Map<dynamic, dynamic>>();

  Future<int> initialize({
    int width = 720,
    int height = 1280,
    String? modelDir,
    String? licenseToken,
  }) async {
    final id = await _channel.invokeMethod<int>('initialize', {
      'width': width,
      'height': height,
      'modelDir': modelDir,
      'licenseToken': licenseToken,
    });
    _textureId = id;
    return id ?? -1;
  }

  Future<void> setBeauty(BeautyParams params) async {
    await _channel.invokeMethod<void>('setBeauty', params.toMap());
  }

  Future<EffectHandle?> loadEffect(String path) async {
    final id = await _channel.invokeMethod<String>('loadEffect', {'path': path});
    return id != null ? EffectHandle(id) : null;
  }

  Future<void> unloadEffect(EffectHandle handle) async {
    await _channel.invokeMethod<void>('unloadEffect', {'id': handle.id});
  }

  Future<void> setEffectParam(EffectHandle handle, String name, double value) async {
    await _channel.invokeMethod<void>('setEffectParam', {
      'id': handle.id,
      'name': name,
      'value': value,
    });
  }

  Future<void> dispose() async {
    await _channel.invokeMethod<void>('dispose');
    _textureId = null;
  }
}
