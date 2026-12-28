# Copyright (c) Meta Platforms, Inc. and affiliates.
#
# This source code is licensed under the MIT license found in the
# LICENSE file in the root directory of this source tree.

cmake_minimum_required(VERSION 3.13)

include(${REACT_COMMON_DIR}/cmake-utils/react-native-flags.cmake)

add_library(react_resource_loader OBJECT
    ResourceLoader.cpp
    ResourceLoader.h

    # Desktop implementation; Android sources are selected by Buck.
    platform/cxx/ResourceLoader.cpp
)
target_include_directories(react_resource_loader PUBLIC ${REACT_COMMON_DIR})
target_link_libraries(react_resource_loader PRIVATE glog react_cxxreact)
target_compile_reactnative_options(react_resource_loader PRIVATE)
target_compile_options(react_resource_loader PRIVATE -Wpedantic)
