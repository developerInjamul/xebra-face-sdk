#!/usr/bin/env bash
set -euo pipefail

# Builds FaceArCore.xcframework for iOS device (arm64) + Simulator (arm64/x86_64)
ROOT_DIR="$(cd "$(dirname "$0")/.." && pwd)"
OUT_DIR="${ROOT_DIR}/build/ios-xcframework"
mkdir -p "${OUT_DIR}"

cmake -S "${ROOT_DIR}" -B "${OUT_DIR}/iphoneos" \
  -DCMAKE_SYSTEM_NAME=iOS \
  -DCMAKE_OSX_ARCHITECTURES=arm64 \
  -DCMAKE_OSX_DEPLOYMENT_TARGET=15.0 \
  -DCMAKE_BUILD_TYPE=Release \
  -DFAR_BUILD_TESTS=OFF \
  -DFAR_BUILD_BENCHMARK=OFF
cmake --build "${OUT_DIR}/iphoneos" --target far_core --parallel

cmake -S "${ROOT_DIR}" -B "${OUT_DIR}/iphonesimulator" \
  -DCMAKE_SYSTEM_NAME=iOS \
  -DCMAKE_OSX_SYSROOT=iphonesimulator \
  -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64" \
  -DCMAKE_OSX_DEPLOYMENT_TARGET=15.0 \
  -DCMAKE_BUILD_TYPE=Release \
  -DFAR_BUILD_TESTS=OFF \
  -DFAR_BUILD_BENCHMARK=OFF
cmake --build "${OUT_DIR}/iphonesimulator" --target far_core --parallel

xcodebuild -create-xcframework \
  -library "${OUT_DIR}/iphoneos/libfar_core.a" -headers "${ROOT_DIR}/core/api" \
  -library "${OUT_DIR}/iphonesimulator/libfar_core.a" -headers "${ROOT_DIR}/core/api" \
  -output "${ROOT_DIR}/platform/ios/Frameworks/FaceArCore.xcframework"
