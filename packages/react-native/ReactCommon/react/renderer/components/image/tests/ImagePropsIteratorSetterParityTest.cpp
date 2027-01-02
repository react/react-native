/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <gtest/gtest.h>

#include <react/renderer/components/image/ImageProps.h>
#include <react/test_utils/PropsIteratorSetterParity.h>

namespace facebook::react {

using folly::dynamic;

TEST(ImagePropsIteratorSetterParityTest, setsAndClearsImageProps) {
  const auto parity = buildIteratorSetterParity<ImageProps>(dynamic::object(
      "source",
      dynamic::array(
          dynamic::object("uri", "https://example.com/a.png")("width", 10)(
              "height", 20)))(
      "defaultSource", dynamic::object("uri", "https://example.com/b.png"))(
      "loadingIndicatorSrc",
      dynamic::object("uri", "https://example.com/c.png"))(
      "resizeMode", "contain")("blurRadius", 2)(
      "capInsets",
      dynamic::object("top", 1)("left", 2)("bottom", 3)("right", 4))(
      "tintColor", 0xFF00FF00)("internal_analyticTag", "tag")(
      "resizeMethod", "resize")("resizeMultiplier", 2)(
      "shouldNotifyLoadEvents", true)("onLoadStart", true)("onProgress", true)(
      "onLoad", true)("onLoadEnd", true)("onError", true)(
      "overlayColor", 0xFFFF0000)("fadeDuration", 100)(
      "progressiveRenderingEnabled", true));

  EXPECT_ITERATOR_SETTER_PARITY(parity, sources);
  EXPECT_ITERATOR_SETTER_PARITY(parity, defaultSource);
  EXPECT_ITERATOR_SETTER_PARITY(parity, loadingIndicatorSource);
  EXPECT_ITERATOR_SETTER_PARITY(parity, resizeMode);
  EXPECT_ITERATOR_SETTER_PARITY(parity, blurRadius);
  EXPECT_ITERATOR_SETTER_PARITY(parity, capInsets);
  EXPECT_ITERATOR_SETTER_PARITY(parity, tintColor);
  EXPECT_ITERATOR_SETTER_PARITY(parity, internal_analyticTag);
  EXPECT_ITERATOR_SETTER_PARITY(parity, resizeMethod);
  EXPECT_ITERATOR_SETTER_PARITY(parity, resizeMultiplier);
  EXPECT_ITERATOR_SETTER_PARITY(parity, shouldNotifyLoadEvents);
  EXPECT_ITERATOR_SETTER_PARITY(parity, onLoadStart);
  EXPECT_ITERATOR_SETTER_PARITY(parity, onProgress);
  EXPECT_ITERATOR_SETTER_PARITY(parity, onLoad);
  EXPECT_ITERATOR_SETTER_PARITY(parity, onLoadEnd);
  EXPECT_ITERATOR_SETTER_PARITY(parity, onError);
  EXPECT_ITERATOR_SETTER_PARITY(parity, overlayColor);
  EXPECT_ITERATOR_SETTER_PARITY(parity, fadeDuration);
  EXPECT_ITERATOR_SETTER_PARITY(parity, progressiveRenderingEnabled);
}

} // namespace facebook::react
