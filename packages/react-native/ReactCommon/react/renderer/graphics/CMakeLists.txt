# Copyright (c) Meta Platforms, Inc. and affiliates.
#
# This source code is licensed under the MIT license found in the
# LICENSE file in the root directory of this source tree.

cmake_minimum_required(VERSION 3.13)
set(CMAKE_VERBOSE_MAKEFILE on)

include(${REACT_COMMON_DIR}/cmake-utils/internal/react-native-platform-selector.cmake)
include(${REACT_COMMON_DIR}/cmake-utils/react-native-flags.cmake)

react_native_android_selector(platform_SRC
        platform/android/react/renderer/graphics/*.cpp
        platform/cxx/react/renderer/graphics/*.cpp)
file(GLOB react_renderer_graphics_SRC CONFIGURE_DEPENDS *.cpp ${platform_SRC})
add_library(react_renderer_graphics OBJECT ${react_renderer_graphics_SRC})

react_native_android_selector(platform_DIR
        ${CMAKE_CURRENT_BINARY_DIR}/platform_headers/
        ${CMAKE_CURRENT_SOURCE_DIR}/platform/cxx/)
if(ANDROID)
  # Android builds against forwarding headers: the Android headers, except
  # Float.h, which comes from platform/cxx. Prefab still ships the Android
  # Float.h, so the two files must stay identical.
  set(android_headers_DIR ${CMAKE_CURRENT_SOURCE_DIR}/platform/android/react/renderer/graphics)
  set(portable_float ${CMAKE_CURRENT_SOURCE_DIR}/platform/cxx/react/renderer/graphics/Float.h)
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
          ${android_headers_DIR}/Float.h ${portable_float})
  file(SHA256 ${android_headers_DIR}/Float.h android_float_SHA)
  file(SHA256 ${portable_float} portable_float_SHA)
  if(NOT android_float_SHA STREQUAL portable_float_SHA)
    message(FATAL_ERROR "graphics: platform/android Float.h differs from ${portable_float}, which Android builds use")
  endif()
  file(GLOB platform_headers CONFIGURE_DEPENDS ${android_headers_DIR}/*.h)
  list(REMOVE_ITEM platform_headers ${android_headers_DIR}/Float.h)
  list(APPEND platform_headers ${portable_float})
  set(forwarders_DIR ${CMAKE_CURRENT_BINARY_DIR}/platform_headers/react/renderer/graphics)
  file(GLOB stale_forwarders ${forwarders_DIR}/*.h)
  foreach(header IN LISTS platform_headers)
    get_filename_component(header_name ${header} NAME)
    list(REMOVE_ITEM stale_forwarders ${forwarders_DIR}/${header_name})
    file(GENERATE
            OUTPUT ${forwarders_DIR}/${header_name}
            CONTENT "#include \"${header}\"\n")
  endforeach()
  if(stale_forwarders)
    file(REMOVE ${stale_forwarders})
  endif()
endif()
target_include_directories(react_renderer_graphics
        PUBLIC
          ${REACT_COMMON_DIR}
          ${platform_DIR}
        )
target_include_directories(react_renderer_graphics INTERFACE ${REACT_COMMON_DIR}/react/renderer/graphics)

react_native_android_selector(fbjni fbjni "")
target_link_libraries(react_renderer_graphics
        PUBLIC
          ${fbjni}
          folly_runtime
          react_cxxstableapi
          react_renderer_debug
          react_utils
        PRIVATE
          glog
          react_debug
          react_featureflags
          react_renderer_css
)
target_compile_reactnative_options(react_renderer_graphics PRIVATE)
target_compile_options(react_renderer_graphics PRIVATE -Wpedantic)
