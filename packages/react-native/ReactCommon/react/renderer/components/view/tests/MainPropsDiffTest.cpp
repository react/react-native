/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#if defined(RN_SERIALIZABLE_STATE) && defined(PROPS_DIFF_GOLDENS_PATH)
#include <react/renderer/components/image/ImageProps.h>
#include <react/renderer/components/scrollview/ScrollViewProps.h>
#include <react/renderer/components/text/ParagraphProps.h>
#include <react/renderer/components/view/ViewProps.h>
#include <react/test_utils/MainPropsDiff.h>

namespace facebook::react {
TEST(MainPropsDiffTest, ViewFlagOffDiffMatchesMainGolden) {
  expectMainPropsDiff<ViewProps>("View");
}

TEST(MainPropsDiffTest, AndroidCoreGoldensContainChangedProps) {
  std::ifstream input(PROPS_DIFF_GOLDENS_PATH);
  auto fixtures =
      folly::parseJson(std::string{std::istreambuf_iterator<char>{input}, {}});
  for (size_t i : {0, 3}) {
    const auto& paragraph = fixtures["components"]["Paragraph"]["expected"][i];
    EXPECT_TRUE(paragraph.count("numberOfLines"));
    EXPECT_TRUE(paragraph.count("textAlign"));
    const auto& scroll = fixtures["components"]["ScrollView"]["expected"][i];
    EXPECT_TRUE(scroll.count("scrollEnabled"));
    EXPECT_TRUE(scroll.count("pagingEnabled"));
    EXPECT_TRUE(scroll.count("contentOffset"));
  }
}

TEST(MainPropsDiffTest, CoreFlagOffDiffMatchesMainGolden) {
  expectMainPropsDiff<ParagraphProps>("Paragraph");
  expectMainPropsDiff<ImageProps>("Image");
  expectMainPropsDiff<ScrollViewProps>("ScrollView");
}
} // namespace facebook::react
#endif
