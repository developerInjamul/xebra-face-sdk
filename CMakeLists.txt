cmake_minimum_required(VERSION 3.16)

project(face_ar_sdk
  VERSION 1.0.0
  DESCRIPTION "Commercial Face AR SDK C++17 Core"
  LANGUAGES C CXX
)

if(APPLE)
  enable_language(OBJCXX)
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CMAKE_C_VISIBILITY_PRESET hidden)
set(CMAKE_CXX_VISIBILITY_PRESET hidden)
set(CMAKE_VISIBILITY_INLINES_HIDDEN ON)

option(BUILD_SHARED_LIBS "Build far_core as a shared library" OFF)
option(FAR_BUILD_TESTS "Build Face AR SDK unit tests" ON)
option(FAR_BUILD_BENCHMARK "Build Face AR SDK host benchmark CLI" ON)
option(FAR_ENABLE_METAL "Enable Metal GPU backend on Apple platforms" ON)
option(FAR_ENABLE_ASAN_UBSAN "Enable AddressSanitizer and UndefinedBehaviorSanitizer" OFF)
option(FAR_ENABLE_TSAN "Enable ThreadSanitizer" OFF)

if(FAR_ENABLE_ASAN_UBSAN AND FAR_ENABLE_TSAN)
  message(FATAL_ERROR "FAR_ENABLE_ASAN_UBSAN and FAR_ENABLE_TSAN cannot both be ON.")
endif()

function(far_apply_target_options target_name)
  if(MSVC)
    target_compile_options(${target_name} PRIVATE /W4 /WX)
  else()
    target_compile_options(${target_name} PRIVATE -Wall -Wextra -Wpedantic)
    if(FAR_ENABLE_ASAN_UBSAN)
      target_compile_options(${target_name} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer -g)
      target_link_options(${target_name} PRIVATE -fsanitize=address,undefined)
    elseif(FAR_ENABLE_TSAN)
      target_compile_options(${target_name} PRIVATE -fsanitize=thread -fno-omit-frame-pointer -g)
      target_link_options(${target_name} PRIVATE -fsanitize=thread)
    endif()
  endif()
endfunction()

# Sub-target: core/common (platform-independent utilities)
add_library(far_common STATIC
  core/common/license_verifier.cpp
  core/common/license_verifier.h
  core/common/log.cpp
  core/common/log.h
  core/common/math.h
  core/common/memory.h
  core/common/status.h
)
add_library(far::common ALIAS far_common)
target_include_directories(far_common
  PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>
    $<INSTALL_INTERFACE:include>
)
set_target_properties(far_common PROPERTIES POSITION_INDEPENDENT_CODE ON)
far_apply_target_options(far_common)

# Sub-target: gpu backend (GLES 3.0 on Android, Metal on Apple, stub on headless Linux)
if(ANDROID)
  add_library(far_gpu STATIC
    gpu/gles/gles_device.cpp
    gpu/gles/gles_device.h
    gpu/gles/texture_pool.cpp
    gpu/gles/texture_pool.h
    gpu/gpu_device.h
  )
  target_link_libraries(far_gpu PRIVATE far::common GLESv3 EGL)
elseif(APPLE AND FAR_ENABLE_METAL)
  add_library(far_gpu STATIC
    gpu/gpu_device.h
    gpu/metal/metal_device.h
    gpu/metal/metal_device.mm
  )
  set_source_files_properties(gpu/metal/metal_device.mm PROPERTIES COMPILE_FLAGS "-fobjc-arc")
  target_link_libraries(far_gpu PRIVATE
    far::common
    "-framework Metal"
    "-framework CoreVideo"
    "-framework Foundation"
  )
else()
  add_library(far_gpu STATIC
    gpu/gpu_device.h
    gpu/gpu_device_stub.cpp
  )
  target_link_libraries(far_gpu PRIVATE far::common)
endif()
add_library(far::gpu ALIAS far_gpu)
target_include_directories(far_gpu
  PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>
    $<INSTALL_INTERFACE:include>
)
set_target_properties(far_gpu PROPERTIES POSITION_INDEPENDENT_CODE ON)
far_apply_target_options(far_gpu)

# Sub-target: core/ml (inference abstraction)
add_library(far_ml STATIC
  core/ml/inference.h
  core/ml/litert_session.cpp
  core/ml/litert_session.h
)
add_library(far::ml ALIAS far_ml)
target_include_directories(far_ml
  PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>
    $<INSTALL_INTERFACE:include>
)
target_link_libraries(far_ml PRIVATE far::common)
set_target_properties(far_ml PROPERTIES POSITION_INDEPENDENT_CODE ON)
far_apply_target_options(far_ml)

# Sub-target: core/tracking (tracker state, One Euro filter, loss handling)
add_library(far_tracking STATIC
  core/tracking/face_tracker.cpp
  core/tracking/face_tracker.h
  core/tracking/one_euro_filter.cpp
  core/tracking/one_euro_filter.h
  core/tracking/tracker_types.h
)
add_library(far::tracking ALIAS far_tracking)
target_include_directories(far_tracking
  PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>
    $<INSTALL_INTERFACE:include>
)
target_link_libraries(far_tracking PRIVATE far::common far::ml)
set_target_properties(far_tracking PROPERTIES POSITION_INDEPENDENT_CODE ON)
far_apply_target_options(far_tracking)

# Sub-target: core/pipeline (async inference worker)
add_library(far_pipeline STATIC
  core/pipeline/async_inference_worker.cpp
  core/pipeline/async_inference_worker.h
)
add_library(far::pipeline ALIAS far_pipeline)
target_include_directories(far_pipeline
  PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>
    $<INSTALL_INTERFACE:include>
)
target_link_libraries(far_pipeline PRIVATE far::common far::tracking far::ml)
set_target_properties(far_pipeline PROPERTIES POSITION_INDEPENDENT_CODE ON)
far_apply_target_options(far_pipeline)

# Sub-target: core/beauty (skin mask, smoothing & reshape planning)
add_library(far_beauty STATIC
  core/beauty/beauty_processor.cpp
  core/beauty/beauty_processor.h
  core/beauty/skin_mask.cpp
  core/beauty/skin_mask.h
)
add_library(far::beauty ALIAS far_beauty)
target_include_directories(far_beauty
  PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>
    $<INSTALL_INTERFACE:include>
)
target_link_libraries(far_beauty PRIVATE far::common far::tracking)
set_target_properties(far_beauty PROPERTIES POSITION_INDEPENDENT_CODE ON)
far_apply_target_options(far_beauty)

# Sub-target: core/effects (.far v1 loader, trigger & state runtime)
add_library(far_effects STATIC
  core/effects/effect_crypto.cpp
  core/effects/effect_crypto.h
  core/effects/effect_package.cpp
  core/effects/effect_package.h
  core/effects/effect_runtime.cpp
  core/effects/effect_runtime.h
)
add_library(far::effects ALIAS far_effects)
target_include_directories(far_effects
  PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>
    $<INSTALL_INTERFACE:include>
)
target_link_libraries(far_effects PRIVATE far::common far::tracking)
set_target_properties(far_effects PROPERTIES POSITION_INDEPENDENT_CODE ON)
far_apply_target_options(far_effects)

# Sub-target: core/render (platform-independent render graph)
add_library(far_render STATIC
  core/render/face_mesh.cpp
  core/render/face_mesh.h
  core/render/render_graph.cpp
  core/render/render_graph.h
)
add_library(far::render ALIAS far_render)
target_include_directories(far_render
  PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>
    $<INSTALL_INTERFACE:include>
)
target_link_libraries(far_render PRIVATE far::common far::gpu far::beauty far::effects)
set_target_properties(far_render PROPERTIES POSITION_INDEPENDENT_CODE ON)
far_apply_target_options(far_render)

# Public core library (C ABI boundary)
add_library(far_core
  core/api/far.cpp
  core/api/far.h
)
add_library(far::core ALIAS far_core)
target_include_directories(far_core
  PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}>
    $<INSTALL_INTERFACE:include>
)
target_link_libraries(far_core PRIVATE far::common far::render far::gpu far::beauty far::effects far::pipeline far::tracking far::ml)
far_apply_target_options(far_core)

if(BUILD_SHARED_LIBS)
  target_compile_definitions(far_core
    PRIVATE FAR_BUILDING_SHARED
    INTERFACE FAR_USE_SHARED
  )
endif()

# Android 16 KB ELF page alignment & hide static libc++ symbols in shared libs
if(ANDROID AND BUILD_SHARED_LIBS)
  target_link_options(far_core PRIVATE
    "-Wl,-z,max-page-size=16384"
    "-Wl,--exclude-libs,ALL"
  )
endif()

include(CTest)

if(BUILD_TESTING AND FAR_BUILD_TESTS)
  add_executable(far_core_tests
    tests/test_far_api.cpp
  )
  target_link_libraries(far_core_tests PRIVATE far::core)
  far_apply_target_options(far_core_tests)
  add_test(
    NAME far_core_tests
    COMMAND far_core_tests
    WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR}
  )

  add_executable(far_common_tests
    tests/test_common.cpp
  )
  target_link_libraries(far_common_tests PRIVATE far::common)
  far_apply_target_options(far_common_tests)
  add_test(NAME far_common_tests COMMAND far_common_tests)

  add_executable(far_render_tests
    tests/test_render_graph.cpp
  )
  target_link_libraries(far_render_tests PRIVATE far::render far::core far::common)
  far_apply_target_options(far_render_tests)
  add_test(NAME far_render_tests COMMAND far_render_tests)

  add_executable(far_tracking_tests
    tests/test_tracking.cpp
  )
  target_link_libraries(far_tracking_tests PRIVATE far::pipeline far::tracking far::ml far::common)
  far_apply_target_options(far_tracking_tests)
  add_test(NAME far_tracking_tests COMMAND far_tracking_tests)

  add_executable(far_beauty_tests
    tests/test_beauty.cpp
  )
  target_link_libraries(far_beauty_tests PRIVATE far::beauty far::render far::core far::common)
  far_apply_target_options(far_beauty_tests)
  add_test(NAME far_beauty_tests COMMAND far_beauty_tests)

  add_executable(far_effects_tests
    tests/test_effects.cpp
  )
  target_link_libraries(far_effects_tests PRIVATE far::effects far::tracking far::common)
  far_apply_target_options(far_effects_tests)
  add_test(NAME far_effects_tests COMMAND far_effects_tests)

  add_executable(far_security_tests
    tests/test_licensing_and_crypto.cpp
  )
  target_link_libraries(far_security_tests PRIVATE far::core far::effects far::common)
  far_apply_target_options(far_security_tests)
  add_test(NAME far_security_tests COMMAND far_security_tests)
endif()

if(FAR_BUILD_BENCHMARK AND NOT ANDROID)
  add_executable(far_benchmark
    tools/benchmark/main.cpp
  )
  target_link_libraries(far_benchmark PRIVATE far::core)
  far_apply_target_options(far_benchmark)

  add_executable(far_effect_tool
    tools/effect_compiler/main.cpp
  )
  target_link_libraries(far_effect_tool PRIVATE far::effects far::common)
  far_apply_target_options(far_effect_tool)
endif()
