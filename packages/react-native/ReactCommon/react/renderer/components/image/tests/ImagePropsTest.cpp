/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <gtest/gtest.h>

#include <react/renderer/components/image/ImageProps.h>
#include <react/renderer/core/PropsParserContext.h>
#include <react/renderer/core/RawProps.h>
#include <react/renderer/core/RawPropsParser.h>
#include <react/utils/ContextContainer.h>

namespace facebook::react {

using folly::dynamic;

TEST(ImagePropsTest, resizeMultiplierFallsBackToOne) {
  ImageProps source{};
  source.resizeMultiplier = 3;
  auto parse = [&source](const dynamic& values) {
    ContextContainer contextContainer{};
    PropsParserContext context{-1, contextContainer};
    RawPropsParser parser;
    parser.prepare<ImageProps>();
    RawProps rawProps{values};
    rawProps.parse(parser);
    return ImageProps{context, source, rawProps}.resizeMultiplier;
  };

  EXPECT_EQ(parse(dynamic::object()), 3);
  EXPECT_EQ(parse(dynamic::object("resizeMultiplier", 2.5)), 2.5);
  EXPECT_EQ(parse(dynamic::object("resizeMultiplier", nullptr)), 1);
  EXPECT_EQ(parse(dynamic::object("resizeMultiplier", dynamic::object())), 1);
}

} // namespace facebook::react
