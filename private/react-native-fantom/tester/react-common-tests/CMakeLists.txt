# Copyright (c) Meta Platforms, Inc. and affiliates.
#
# This source code is licensed under the MIT license found in the
# LICENSE file in the root directory of this source tree.

# Builds the C++ unit tests in ReactCommon/**/tests and ReactCommon/yoga/test
# against the libraries the Fantom tester already compiles, one GoogleTest
# executable per test directory. Run them with ctest from this directory's
# build directory.

cmake_minimum_required(VERSION 3.13)

enable_testing()
include(GoogleTest)

set(INSTALL_GTEST OFF CACHE BOOL "" FORCE)
add_subdirectory(${FANTOM_THIRD_PARTY_DIR}/googletest googletest EXCLUDE_FROM_ALL)

add_react_common_subdir(react/networking)
add_react_common_subdir(react/renderer/animations)
add_react_common_subdir(react/renderer/element)

# rrc_textinput compiles the Android platform sources, which need the Android
# text layout; the tests only use the cross-platform base.
file(GLOB react_common_tests_textinput_SRC CONFIGURE_DEPENDS
  ${REACT_COMMON_DIR}/react/renderer/components/textinput/*.cpp)
add_library(react_common_tests_textinput OBJECT ${react_common_tests_textinput_SRC})
target_link_libraries(react_common_tests_textinput
  PUBLIC
    react_renderer_attributedstring
    react_renderer_core
    rrc_text
    rrc_view)
target_compile_reactnative_options(react_common_tests_textinput PRIVATE)

# The folly executors some tests use, and what they pull in, which
# folly_runtime leaves out.
set(folly_DIR ${FANTOM_THIRD_PARTY_DIR}/folly/folly)
add_library(react_common_tests_folly STATIC
  ${folly_DIR}/ExceptionString.cpp
  ${folly_DIR}/Executor.cpp
  ${folly_DIR}/SingletonThreadLocal.cpp
  ${folly_DIR}/concurrency/ProcessLocalUniqueId.cpp
  ${folly_DIR}/detail/MemoryIdler.cpp
  ${folly_DIR}/detail/StaticSingletonManager.cpp
  ${folly_DIR}/detail/ThreadLocalDetail.cpp
  ${folly_DIR}/detail/thread_local_globals.cpp
  ${folly_DIR}/executors/ManualExecutor.cpp
  ${folly_DIR}/executors/QueuedImmediateExecutor.cpp
  ${folly_DIR}/io/async/Request.cpp
  ${folly_DIR}/memory/MallctlHelper.cpp
  ${folly_DIR}/memory/ReentrantAllocator.cpp
  ${folly_DIR}/portability/SysMembarrier.cpp
  ${folly_DIR}/synchronization/AsymmetricThreadFence.cpp
  ${folly_DIR}/synchronization/Hazptr.cpp
  ${folly_DIR}/synchronization/HazptrDomain.cpp
  ${folly_DIR}/system/Pid.cpp)
target_compile_options(react_common_tests_folly PRIVATE -fexceptions -frtti)
target_link_libraries(react_common_tests_folly PUBLIC folly_runtime)

# Test headers are included by the paths Buck exports them under.
set(react_common_tests_INCLUDE_DIR ${CMAKE_CURRENT_BINARY_DIR}/include)
configure_file(
  ${REACT_COMMON_DIR}/callinvoker/ReactCommon/tests/TestCallInvoker.h
  ${react_common_tests_INCLUDE_DIR}/ReactCommon/TestCallInvoker.h
  COPYONLY)

get_target_property(react_common_tests_LIBS fantom_tester LINK_LIBRARIES)
if(FANTOM_BINARY_ANIMATIONS)
  list(FILTER react_common_tests_LIBS EXCLUDE REGEX "^(bridgeless|hermes_executor|hermes_inspector|react_nativemodule_|react_cxx_platform_|rrc_image$|rrc_native$|fantom_skia$)")
  list(APPEND react_common_tests_LIBS react_nativemodule_core fbjni)
endif()

# Pre-existing failures in OSS, on macOS and Linux alike, excluded by gtest
# name per test target.
set(jsinspector_modern_tests_EXCLUDED
  # Debugger.setBreakpointByUrl resolves no locations for a columnless
  # breakpoint.
  JsiIntegrationHermesTest/*.ResolveColumnlessBreakpointAfterEval
  JsiIntegrationHermesTest/*.ResolveColumnlessBreakpointAfterReload
  # The second session gets no Debugger.scriptParsed once the first disables
  # Debugger.
  JsiIntegrationHermesTest/*.TwoConnectionsDebuggerLifecycle)

file(GLOB_RECURSE react_common_tests_SRC CONFIGURE_DEPENDS ${REACT_COMMON_DIR}/*.cpp)
list(FILTER react_common_tests_SRC INCLUDE REGEX "/tests/|/yoga/test/")
list(FILTER react_common_tests_SRC EXCLUDE REGEX "/benchmarks/")
if(FANTOM_BINARY_ANIMATIONS)
  list(FILTER react_common_tests_SRC INCLUDE REGEX "/react/renderer/(animated|animationbackend)/tests/")
endif()

set(react_common_tests_DIRS)
foreach(source ${react_common_tests_SRC})
  string(REGEX REPLACE "^(.*/(tests|yoga/test))/.*$" "\\1" test_dir ${source})
  list(APPEND react_common_tests_DIRS ${test_dir})
endforeach()
list(REMOVE_DUPLICATES react_common_tests_DIRS)
list(SORT react_common_tests_DIRS)

set(react_common_tests_TARGETS)
foreach(test_dir ${react_common_tests_DIRS})
  file(RELATIVE_PATH test_name ${REACT_COMMON_DIR} ${test_dir})
  string(MAKE_C_IDENTIFIER ${test_name} test_target)

  set(test_dir_SRC ${react_common_tests_SRC})
  list(FILTER test_dir_SRC INCLUDE REGEX "^${test_dir}/")

  add_executable(${test_target} EXCLUDE_FROM_ALL ${test_dir_SRC})
  # Header-only ReactCommon libraries export -Werror -Wpedantic, and source
  # options are the only ones placed after them on the command line.
  set_source_files_properties(${test_dir_SRC} PROPERTIES COMPILE_OPTIONS -Wno-error)
  target_include_directories(${test_target}
    PRIVATE
      ${react_common_tests_INCLUDE_DIR}
      ${test_dir}
      ${test_dir}/..)
  set(test_platform_libraries react_common_tests_textinput react_networking)
  if(FANTOM_BINARY_ANIMATIONS)
    set(test_platform_libraries)
  endif()
  target_link_libraries(${test_target}
    PRIVATE
      ${react_common_tests_LIBS}
      react_common_tests_folly
      ${test_platform_libraries}
      react_renderer_animations
      react_renderer_element
      GTest::gmock_main)
  target_compile_definitions(${test_target} PRIVATE
    PROPS_DIFF_GOLDENS_PATH="${REACT_COMMON_DIR}/react/test_utils/props-diff-main.json"
    BINARY_PROPS_TEST_FIXTURE_PATH="${REACT_COMMON_DIR}/../ReactAndroid/src/test/resources/com/facebook/react/uimanager/binary-props-tables.json")
  target_compile_options(${test_target}
    PRIVATE
      -fexceptions
      -frtti
      -std=c++20)

  set(test_FILTER "*")
  if(DEFINED ${test_target}_EXCLUDED)
    list(JOIN ${test_target}_EXCLUDED ":" test_EXCLUDED)
    set(test_FILTER "*-${test_EXCLUDED}")
  endif()

  # One process per test case: some suites leave global state behind, such as
  # registered HostTargets in jsinspector-modern, that later suites trip over.
  gtest_discover_tests(${test_target}
    TEST_PREFIX ${test_name}/
    TEST_FILTER ${test_FILTER}
    NO_PRETTY_TYPES
    NO_PRETTY_VALUES
    DISCOVERY_MODE PRE_TEST)
  list(APPEND react_common_tests_TARGETS ${test_target})
endforeach()

add_custom_target(react_common_tests)
add_dependencies(react_common_tests ${react_common_tests_TARGETS})

if(FANTOM_BINARY_ANIMATIONS)
  target_sources(react_renderer_animationbackend_tests PRIVATE
    ${REACT_COMMON_DIR}/react/renderer/components/view/tests/BinaryPropsWriterTest.cpp
    ${REACT_COMMON_DIR}/react/renderer/components/view/tests/MainPropsDiffTest.cpp
    ${REACT_COMMON_DIR}/react/renderer/components/view/tests/ViewPropsDiffTest.cpp
    ${REACT_COMMON_DIR}/react/renderer/components/image/ImageProps.cpp
    ${REACT_COMMON_DIR}/react/renderer/components/image/conversions.cpp)
endif()

if(FANTOM_BINARY_ANIMATIONS)
  set(binary_codegen_dir ${CMAKE_CURRENT_BINARY_DIR}/binary-codegen)
  file(GLOB binary_codegen_inputs CONFIGURE_DEPENDS
    ${REACT_COMMON_DIR}/../../react-native-codegen/lib/generators/components/*.js)
  set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
    ${binary_codegen_inputs}
    ${REACT_COMMON_DIR}/../../react-native-codegen/src/generators/components/__test_fixtures__/binary-props-schema.js)
  execute_process(
    COMMAND node ${REACT_COMMON_DIR}/../../react-native-codegen/scripts/generate-binary-props-test.js ${binary_codegen_dir}
    COMMAND_ERROR_IS_FATAL ANY)
  target_sources(react_renderer_animationbackend_tests PRIVATE
    ${binary_codegen_dir}/react/renderer/components/binaryprops/Props.cpp
    ${binary_codegen_dir}/react/renderer/components/binaryprops/Tests.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/BinaryPropsCodegenTest.cpp)
  target_include_directories(react_renderer_animationbackend_tests PRIVATE
    ${binary_codegen_dir}
    ${REACT_COMMON_DIR}/react/renderer/components/image)
  set_source_files_properties(
    ${binary_codegen_dir}/react/renderer/components/binaryprops/Props.cpp
    ${binary_codegen_dir}/react/renderer/components/binaryprops/Tests.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/BinaryPropsCodegenTest.cpp
    PROPERTIES COMPILE_DEFINITIONS ANDROID)
  target_compile_definitions(react_renderer_animationbackend_tests PRIVATE
    BINARY_PROPS_TEST_FIXTURE_PATH="${REACT_COMMON_DIR}/../ReactAndroid/src/test/resources/com/facebook/react/uimanager/binary-props-tables.json"
    BINARY_PROPS_MIXED_FIXTURE_PATH="${REACT_COMMON_DIR}/../ReactAndroid/src/test/resources/com/facebook/react/uimanager/binary-props-mixed.json")
endif()
