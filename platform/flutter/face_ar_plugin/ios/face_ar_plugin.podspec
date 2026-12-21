Pod::Spec.new do |s|
  s.name             = 'face_ar_plugin'
  s.version          = '1.0.0-beta.1'
  s.summary          = 'Flutter Face AR plugin backed by Metal iOS SDK.'
  s.source_files     = 'Classes/**/*'
  s.dependency       'Flutter'
  s.platform         = :ios, '15.0'
  s.swift_version    = '5.0'
end
