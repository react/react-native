/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <gtest/gtest.h>

#include <react/renderer/components/scrollview/ScrollViewProps.h>
#include <react/test_utils/PropsIteratorSetterParity.h>

namespace facebook::react {

using folly::dynamic;

TEST(ScrollViewPropsIteratorSetterParityTest, setsAndClearsScrollViewProps) {
  const dynamic edgeInsets =
      dynamic::object("top", 1)("left", 2)("bottom", 3)("right", 4);
  const auto parity = buildIteratorSetterParity<ScrollViewProps>(
      dynamic::object("alwaysBounceHorizontal", true)(
          "alwaysBounceVertical", true)("bounces", false)("bouncesZoom", false)(
          "canCancelContentTouches", false)("centerContent", true)(
          "automaticallyAdjustContentInsets", true)(
          "automaticallyAdjustsScrollIndicatorInsets", false)(
          "automaticallyAdjustKeyboardInsets", true)("decelerationRate", 0.5)(
          "directionalLockEnabled", true)("indicatorStyle", "black")(
          "keyboardDismissMode", "on-drag")(
          "maintainVisibleContentPosition",
          dynamic::object("minIndexForVisible", 1))("maximumZoomScale", 3)(
          "minimumZoomScale", 0.5)("scrollEnabled", false)(
          "endDraggingSensitivityMultiplier", 2)("pagingEnabled", true)(
          "pinchGestureEnabled", false)("scrollsToTop", false)(
          "showsHorizontalScrollIndicator", false)(
          "showsVerticalScrollIndicator", false)("persistentScrollbar", true)(
          "horizontal", true)("scrollEventThrottle", 16)("zoomScale", 2)(
          "contentInset", edgeInsets)(
          "contentOffset", dynamic::object("x", 5)("y", 6))(
          "scrollIndicatorInsets", edgeInsets)("snapToInterval", 50)(
          "snapToAlignment", "center")("disableIntervalMomentum", true)(
          "snapToOffsets", dynamic::array(10, 20))("snapToStart", false)(
          "snapToEnd", false)("contentInsetAdjustmentBehavior", "always")(
          "scrollToOverflowEnabled", true)("isInvertedVirtualizedList", true));

  EXPECT_ITERATOR_SETTER_PARITY(parity, alwaysBounceHorizontal);
  EXPECT_ITERATOR_SETTER_PARITY(parity, alwaysBounceVertical);
  EXPECT_ITERATOR_SETTER_PARITY(parity, bounces);
  EXPECT_ITERATOR_SETTER_PARITY(parity, bouncesZoom);
  EXPECT_ITERATOR_SETTER_PARITY(parity, canCancelContentTouches);
  EXPECT_ITERATOR_SETTER_PARITY(parity, centerContent);
  EXPECT_ITERATOR_SETTER_PARITY(parity, automaticallyAdjustContentInsets);
  EXPECT_ITERATOR_SETTER_PARITY(
      parity, automaticallyAdjustsScrollIndicatorInsets);
  EXPECT_ITERATOR_SETTER_PARITY(parity, automaticallyAdjustKeyboardInsets);
  EXPECT_ITERATOR_SETTER_PARITY(parity, decelerationRate);
  EXPECT_ITERATOR_SETTER_PARITY(parity, directionalLockEnabled);
  EXPECT_ITERATOR_SETTER_PARITY(parity, indicatorStyle);
  EXPECT_ITERATOR_SETTER_PARITY(parity, keyboardDismissMode);
  EXPECT_ITERATOR_SETTER_PARITY(parity, maintainVisibleContentPosition);
  EXPECT_ITERATOR_SETTER_PARITY(parity, maximumZoomScale);
  EXPECT_ITERATOR_SETTER_PARITY(parity, minimumZoomScale);
  EXPECT_ITERATOR_SETTER_PARITY(parity, scrollEnabled);
  EXPECT_ITERATOR_SETTER_PARITY(parity, endDraggingSensitivityMultiplier);
  EXPECT_ITERATOR_SETTER_PARITY(parity, pagingEnabled);
  EXPECT_ITERATOR_SETTER_PARITY(parity, pinchGestureEnabled);
  EXPECT_ITERATOR_SETTER_PARITY(parity, scrollsToTop);
  EXPECT_ITERATOR_SETTER_PARITY(parity, showsHorizontalScrollIndicator);
  EXPECT_ITERATOR_SETTER_PARITY(parity, showsVerticalScrollIndicator);
  EXPECT_ITERATOR_SETTER_PARITY(parity, persistentScrollbar);
  EXPECT_ITERATOR_SETTER_PARITY(parity, horizontal);
  EXPECT_ITERATOR_SETTER_PARITY(parity, scrollEventThrottle);
  EXPECT_ITERATOR_SETTER_PARITY(parity, zoomScale);
  EXPECT_ITERATOR_SETTER_PARITY(parity, contentInset);
  EXPECT_ITERATOR_SETTER_PARITY(parity, contentOffset);
  EXPECT_ITERATOR_SETTER_PARITY(parity, scrollIndicatorInsets);
  EXPECT_ITERATOR_SETTER_PARITY(parity, snapToInterval);
  EXPECT_ITERATOR_SETTER_PARITY(parity, snapToAlignment);
  EXPECT_ITERATOR_SETTER_PARITY(parity, disableIntervalMomentum);
  EXPECT_ITERATOR_SETTER_PARITY(parity, snapToOffsets);
  EXPECT_ITERATOR_SETTER_PARITY(parity, snapToStart);
  EXPECT_ITERATOR_SETTER_PARITY(parity, snapToEnd);
  EXPECT_ITERATOR_SETTER_PARITY(parity, contentInsetAdjustmentBehavior);
  EXPECT_ITERATOR_SETTER_PARITY(parity, scrollToOverflowEnabled);
  EXPECT_ITERATOR_SETTER_PARITY(parity, isInvertedVirtualizedList);
}

} // namespace facebook::react
