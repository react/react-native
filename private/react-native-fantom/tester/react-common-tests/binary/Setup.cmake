# Copyright (c) Meta Platforms, Inc. and affiliates.
#
# This source code is licensed under the MIT license found in the
# LICENSE file in the root directory of this source tree.

include(FetchContent)
set(FBJNI_SKIP_TESTS ON)
FetchContent_Declare(fbjni
  URL https://github.com/facebookincubator/fbjni/archive/refs/tags/v0.8.1.tar.gz
  URL_HASH SHA256=30053bf081a9b57a504fa94eede21e493c03d3ffd3eda8e2813545f6333e5b6f)
FetchContent_MakeAvailable(fbjni)
include_directories(${fbjni_SOURCE_DIR}/cxx ${JAVA_HOME}/include)
if(APPLE)
  include_directories(${JAVA_HOME}/include/darwin)
else()
  include_directories(${JAVA_HOME}/include/linux)
endif()
add_compile_definitions(RN_SERIALIZABLE_STATE)
include_directories(BEFORE
  ${REACT_COMMON_DIR}/react/renderer/components/text/platform/android
  ${REACT_COMMON_DIR}/react/renderer/components/scrollview/platform/android
  ${REACT_COMMON_DIR}/react/renderer/components/view/platform/android
  ${REACT_COMMON_DIR}/react/renderer/graphics/platform/android)

include_directories(BEFORE ${CMAKE_CURRENT_LIST_DIR}/include)
