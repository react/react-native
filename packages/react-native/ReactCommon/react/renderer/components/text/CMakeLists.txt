# Copyright (c) Meta Platforms, Inc. and affiliates.
#
# This source code is licensed under the MIT license found in the
# LICENSE file in the root directory of this source tree.

cmake_minimum_required(VERSION 3.13)
set(CMAKE_VERBOSE_MAKEFILE on)

include(${REACT_COMMON_DIR}/cmake-utils/internal/react-native-platform-selector.cmake)
include(${REACT_COMMON_DIR}/cmake-utils/react-native-flags.cmake)

react_native_android_selector(platform_SRC
        platform/android/react/renderer/components/text/*.cpp
        platform/cxx/react/renderer/components/text/*.cpp
)
file(GLOB rrc_text_SRC CONFIGURE_DEPENDS *.cpp ${platform_SRC})

if(NOT ANDROID OR NOT REACT_NATIVE_ENABLE_SKIA)
  list(REMOVE_ITEM rrc_text_SRC "${CMAKE_CURRENT_SOURCE_DIR}/SkiaSurface.cpp" "${CMAKE_CURRENT_SOURCE_DIR}/SkiaCanvas.cpp"
                                "${CMAKE_CURRENT_SOURCE_DIR}/SkiaRasterLedger.cpp" "${CMAKE_CURRENT_SOURCE_DIR}/SkiaImagePixels.cpp" "${CMAKE_CURRENT_SOURCE_DIR}/SkiaRenderRecord.cpp")
  list(APPEND rrc_text_SRC "${CMAKE_CURRENT_SOURCE_DIR}/platform/native/SkiaSurfaceFallback.cpp")
else()
  list(APPEND rrc_text_SRC "${CMAKE_CURRENT_SOURCE_DIR}/platform/skia/SkiaParagraphLayout.cpp"
                           "${CMAKE_CURRENT_SOURCE_DIR}/platform/skia/android/SkiaHardwareBufferWatch.cpp")
endif()

add_library(rrc_text OBJECT ${rrc_text_SRC})

react_native_android_selector(platform_DIR
        ${CMAKE_CURRENT_SOURCE_DIR}/platform/android/
        ${CMAKE_CURRENT_SOURCE_DIR}/platform/cxx/)
target_include_directories(rrc_text PUBLIC
        ${REACT_COMMON_DIR}
        ${platform_DIR})

react_native_android_selector(platform_DIR_PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/platform/android/react/renderer/components/text/
        ${CMAKE_CURRENT_SOURCE_DIR}/platform/cxx/react/renderer/components/text/)
target_include_directories(rrc_text PRIVATE
        ${platform_DIR_PRIVATE})

target_link_libraries(rrc_text
        glog
        folly_runtime
        glog_init
        jsi
        react_debug
        react_renderer_attributedstring
        react_renderer_core
        react_renderer_debug
        react_renderer_graphics
        react_renderer_mapbuffer
        react_renderer_mounting
        react_renderer_textlayoutmanager
        react_utils
        rrc_view
        yoga
)
target_compile_reactnative_options(rrc_text PRIVATE)
target_compile_options(rrc_text PRIVATE -Wpedantic)

if(ANDROID AND REACT_NATIVE_ENABLE_SKIA)
  # The Android Skia archive omits RTTI for its drawable and bounds-index bases.
  set_property(SOURCE SkiaRenderRecord.cpp APPEND PROPERTY COMPILE_OPTIONS -fno-rtti)
  target_link_libraries(rrc_text rrc_scrollview rrc_image)
  set(skia_vendor "${REACT_COMMON_DIR}/skia-vendor")
  target_include_directories(rrc_text SYSTEM PRIVATE "${skia_vendor}/headers")
endif()
