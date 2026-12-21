class BeautyParams {
  final double skinSmooth;
  final double faceSlim;
  final double eyeEnlarge;
  final double noseSlim;
  final double chinLength;
  final double whiten;

  const BeautyParams({
    this.skinSmooth = 0.0,
    this.faceSlim = 0.0,
    this.eyeEnlarge = 0.0,
    this.noseSlim = 0.0,
    this.chinLength = 0.0,
    this.whiten = 0.0,
  });

  Map<String, double> toMap() => {
        'skinSmooth': skinSmooth,
        'faceSlim': faceSlim,
        'eyeEnlarge': eyeEnlarge,
        'noseSlim': noseSlim,
        'chinLength': chinLength,
        'whiten': whiten,
      };
}

class EffectHandle {
  final String id;
  const EffectHandle(this.id);
}
