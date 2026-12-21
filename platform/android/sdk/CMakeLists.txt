cmake_minimum_required(VERSION 3.16)

project(far_android_sdk LANGUAGES C CXX)

set(FAR_ROOT "${CMAKE_CURRENT_SOURCE_DIR}/../../..")
set(FAR_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(FAR_BUILD_BENCHMARK OFF CACHE BOOL "" FORCE)
set(BUILD_SHARED_LIBS ON CACHE BOOL "" FORCE)

add_subdirectory("${FAR_ROOT}" "${CMAKE_CURRENT_BINARY_DIR}/far_core_build")

add_library(far_jni SHARED
  src/main/cpp/far_jni.cpp
)

target_link_libraries(far_jni
  PRIVATE
    far::core
    android
    log
    GLESv3
)

target_link_options(far_jni PRIVATE "-Wl,-z,max-page-size=16384")
