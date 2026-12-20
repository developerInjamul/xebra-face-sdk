cmake_minimum_required(VERSION 3.16)

project(face_ar_sdk
  VERSION 0.1.0
  DESCRIPTION "Commercial Face AR SDK C++17 Core"
  LANGUAGES C CXX
)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(CMAKE_C_VISIBILITY_PRESET hidden)
set(CMAKE_CXX_VISIBILITY_PRESET hidden)
set(CMAKE_VISIBILITY_INLINES_HIDDEN ON)

option(BUILD_SHARED_LIBS "Build far_core as a shared library" OFF)
option(FAR_BUILD_TESTS "Build Face AR SDK unit tests" ON)
option(FAR_BUILD_BENCHMARK "Build Face AR SDK host benchmark CLI" ON)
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
target_link_libraries(far_core PRIVATE far::common)
far_apply_target_options(far_core)

if(BUILD_SHARED_LIBS)
  target_compile_definitions(far_core
    PRIVATE FAR_BUILDING_SHARED
    INTERFACE FAR_USE_SHARED
  )
endif()

# Android 16 KB ELF page alignment for shared libraries (Android 15+ requirement)
if(ANDROID AND BUILD_SHARED_LIBS)
  target_link_options(far_core PRIVATE "-Wl,-z,max-page-size=16384")
endif()

include(CTest)

if(BUILD_TESTING AND FAR_BUILD_TESTS)
  add_executable(far_core_tests
    tests/test_far_api.cpp
  )
  target_link_libraries(far_core_tests PRIVATE far::core)
  far_apply_target_options(far_core_tests)
  add_test(NAME far_core_tests COMMAND far_core_tests)

  add_executable(far_common_tests
    tests/test_common.cpp
  )
  target_link_libraries(far_common_tests PRIVATE far::common)
  far_apply_target_options(far_common_tests)
  add_test(NAME far_common_tests COMMAND far_common_tests)
endif()

if(FAR_BUILD_BENCHMARK AND NOT ANDROID)
  add_executable(far_benchmark
    tools/benchmark/main.cpp
  )
  target_link_libraries(far_benchmark PRIVATE far::core)
  far_apply_target_options(far_benchmark)
endif()
