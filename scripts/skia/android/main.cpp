/*
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <gtest/gtest.h>
#include <react/renderer/components/text/SkiaSurface.h>
#include <fstream>
#include <iostream>

#ifndef __ANDROID__
#error "This runner must be built with the Android toolchain"
#endif

extern "C" __attribute__((visibility("default"))) int runSkiaRegressionTests(
    int argc,
    char** argv) {
  if (argc != 2 || argv[1][0] != '/') {
    std::cerr << "Usage: skia_regression_tests /absolute/report.xml\n";
    return 2;
  }
  if (!facebook::react::skia::available()) {
    std::cerr << "Skia backend is unavailable\n";
    return 2;
  }
  const std::string report = argv[1];
  GTEST_FLAG_SET(output, "xml:" + report);
  GTEST_FLAG_SET(
      filter,
      "SkiaFrameTest.*:SkiaHitTest.*:SkiaParagraphTest.*:SkiaAccessibilityTest.*");
  GTEST_FLAG_SET(list_tests, false);
  GTEST_FLAG_SET(repeat, 1);
  GTEST_FLAG_SET(shuffle, false);
  GTEST_FLAG_SET(break_on_failure, false);
  GTEST_FLAG_SET(throw_on_failure, false);
  // Keep the report path out of GoogleTest's argument parser, and configure the
  // output before initialization creates its XML listener.
  int testArgc = 1;
  testing::InitGoogleTest(&testArgc, argv);
  const int result = RUN_ALL_TESTS();
  const auto* unit = testing::UnitTest::GetInstance();
  if (result != 0 || unit->test_to_run_count() == 0 ||
      unit->successful_test_count() != unit->test_to_run_count() ||
      unit->skipped_test_count() != 0 || !std::ifstream(report).good()) {
    return 1;
  }
  return 0;
}
