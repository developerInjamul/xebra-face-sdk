import 'package:face_ar_plugin/face_ar_plugin.dart';
import 'package:flutter/material.dart';

void main() => runApp(const MaterialApp(home: FaceArSamplePage()));

class FaceArSamplePage extends StatefulWidget {
  const FaceArSamplePage({super.key});

  @override
  State<FaceArSamplePage> createState() => _FaceArSamplePageState();
}

class _FaceArSamplePageState extends State<FaceArSamplePage> {
  final _controller = FaceArController();
  int? _textureId;
  double _skinSmooth = 0.4;

  @override
  void initState() {
    super.initState();
    _init();
  }

  Future<void> _init() async {
    final id = await _controller.initialize();
    await _controller.setBeauty(BeautyParams(skinSmooth: _skinSmooth));
    if (mounted) {
      setState(() => _textureId = id);
    }
  }

  @override
  void dispose() {
    _controller.dispose();
    super.dispose();
  }

  @override
  Widget build(BuildContext context) {
    return Scaffold(
      backgroundColor: Colors.black,
      body: Stack(
        children: [
          if (_textureId != null && _textureId! >= 0)
            Positioned.fill(child: Texture(textureId: _textureId!))
          else
            const Center(child: CircularProgressIndicator()),
          Positioned(
            left: 16,
            right: 16,
            bottom: 32,
            child: Column(
              children: [
                Text('Skin Smooth: ${(_skinSmooth * 100).round()}%',
                    style: const TextStyle(color: Colors.white)),
                Slider(
                  value: _skinSmooth,
                  onChanged: (v) {
                    setState(() => _skinSmooth = v);
                    _controller.setBeauty(BeautyParams(skinSmooth: v));
                  },
                ),
              ],
            ),
          ),
        ],
      ),
    );
  }
}
