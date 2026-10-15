# Copyright (c) Meta Platforms, Inc. and affiliates.
#
# This source code is licensed under the MIT license found in the
# LICENSE file in the root directory of this source tree.

file(GLOB android_view_sources CONFIGURE_DEPENDS
  ${REACT_COMMON_DIR}/react/renderer/components/view/platform/android/react/renderer/components/view/*.cpp)
target_sources(rrc_view PRIVATE ${android_view_sources})
target_sources(rrc_text PRIVATE ${REACT_COMMON_DIR}/react/renderer/components/text/platform/android/react/renderer/components/text/HostPlatformParagraphProps.cpp)
target_sources(rrc_scrollview PRIVATE ${REACT_COMMON_DIR}/react/renderer/components/scrollview/platform/android/react/renderer/components/scrollview/HostPlatformScrollViewProps.cpp)

# Host text layout has no JNI state. Only the Android props/replay path is exercised.
set(binary_color_header ${CMAKE_CURRENT_LIST_DIR}/Color.h)
foreach(target react_renderer_attributedstring rrc_text rrc_scrollview rrc_view
    react_renderer_animationbackend_tests react_renderer_animated_tests)
  target_compile_options(${target} PRIVATE -include ${binary_color_header})
endforeach()

get_target_property(modal_libraries rrc_modal LINK_LIBRARIES)
list(REMOVE_ITEM modal_libraries rrc_image)
set_property(TARGET rrc_modal PROPERTY LINK_LIBRARIES ${modal_libraries})
set_property(TARGET rrc_modal PROPERTY INTERFACE_LINK_LIBRARIES ${modal_libraries})

set(textinput_dir ${REACT_COMMON_DIR}/react/renderer/components/textinput)
target_include_directories(react_renderer_animationbackend_tests PRIVATE ${textinput_dir}/platform/android)
target_sources(react_renderer_animationbackend_tests PRIVATE
  ${textinput_dir}/platform/android/react/renderer/components/androidtextinput/AndroidTextInputProps.cpp
  ${textinput_dir}/BaseTextInputProps.cpp)

# GoogleTest exports inherited includes as system paths, after the C++ platform fallbacks.
foreach(target gtest gtest_main gmock gmock_main)
  set_property(TARGET ${target} PROPERTY INTERFACE_SYSTEM_INCLUDE_DIRECTORIES "")
endforeach()
# WITH_LOOM_TRACE expands TraceSection to declarations, rather than a type.
add_library(animationbackend_loom_trace_compile OBJECT
  ${REACT_COMMON_DIR}/react/renderer/animationbackend/AnimationBackendCommitHook.cpp)
get_target_property(loom_test_libraries react_renderer_animationbackend_tests LINK_LIBRARIES)
target_link_libraries(animationbackend_loom_trace_compile PRIVATE ${loom_test_libraries})
target_include_directories(animationbackend_loom_trace_compile BEFORE PRIVATE ${CMAKE_CURRENT_LIST_DIR}/loom)
target_compile_definitions(animationbackend_loom_trace_compile PRIVATE WITH_LOOM_TRACE WITH_FBSYSTRACE)
target_compile_options(animationbackend_loom_trace_compile PRIVATE -std=c++20 -include ${binary_color_header})
add_dependencies(react_common_tests animationbackend_loom_trace_compile)
