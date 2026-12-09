# Test-only Android executable. Included by ReactAndroid after its native targets.
if(NOT ANDROID OR NOT REACT_NATIVE_ENABLE_SKIA)
  message(FATAL_ERROR "Skia regressions require Android and REACT_NATIVE_ENABLE_SKIA=ON")
endif()
if(NOT EXISTS "${SKIA_GTEST_ROOT}/googletest/src/gtest-all.cc")
  message(FATAL_ERROR "Set SKIA_GTEST_ROOT to GoogleTest v1.18.0 sources (not gtest_main)")
endif()

add_library(skia_regression_gtest STATIC
  "${SKIA_GTEST_ROOT}/googletest/src/gtest-all.cc")
target_include_directories(skia_regression_gtest SYSTEM PUBLIC
  "${SKIA_GTEST_ROOT}/googletest/include")
target_include_directories(skia_regression_gtest PRIVATE
  "${SKIA_GTEST_ROOT}/googletest")
target_compile_features(skia_regression_gtest PUBLIC cxx_std_20)

set(skia_test_dir "${REACT_COMMON_DIR}/react/renderer/components/text/tests")
add_library(skia_regression_suite SHARED
  main.cpp
  "${skia_test_dir}/SkiaFrameTest.cpp"
  "${skia_test_dir}/SkiaHitTest.cpp"
  "${skia_test_dir}/SkiaParagraphTest.cpp"
  "${skia_test_dir}/SkiaAccessibilityTest.cpp")
target_compile_reactnative_options(skia_regression_suite PRIVATE)
target_link_libraries(skia_regression_suite PRIVATE
  skia_regression_gtest reactnative jsi glog folly_runtime yoga)

# Initialize the platform graphics dependencies before loading Folly's allocator
# symbols into the standalone process.
add_executable(skia_regression_tests launcher.c)
target_link_libraries(skia_regression_tests PRIVATE
  "-Wl,--no-as-needed" jnigraphics "-Wl,--as-needed" dl)
add_dependencies(skia_regression_tests skia_regression_suite)
