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

if(BUILD_SHARED_LIBS)
  target_compile_definitions(far_core
    PRIVATE FAR_BUILDING_SHARED
    INTERFACE FAR_USE_SHARED
  )
endif()

if(MSVC)
  target_compile_options(far_core PRIVATE /W4 /WX)
else()
  target_compile_options(far_core PRIVATE -Wall -Wextra -Wpedantic)
endif()

include(CTest)

if(BUILD_TESTING AND FAR_BUILD_TESTS)
  add_executable(far_core_tests
    tests/test_far_api.cpp
  )
  target_link_libraries(far_core_tests PRIVATE far::core)

  if(MSVC)
    target_compile_options(far_core_tests PRIVATE /W4)
  else()
    target_compile_options(far_core_tests PRIVATE -Wall -Wextra -Wpedantic)
  endif()

  add_test(NAME far_core_tests COMMAND far_core_tests)
endif()
