/**
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <gtest/gtest.h>
#include <react/renderer/components/text/SkiaSurface.h>

namespace facebook::react {

class SkiaSurfaceTest : public ::testing::Test {
 protected:
  void SetUp() override
  {
    if (!skia::available()) {
      GTEST_SKIP() << "Skia was omitted from this build";
    }
  }
};

} // namespace facebook::react
