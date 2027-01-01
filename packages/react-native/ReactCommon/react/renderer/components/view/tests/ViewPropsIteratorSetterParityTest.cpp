/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <gtest/gtest.h>

#include <react/renderer/components/view/ViewProps.h>
#include <react/test_utils/PropsIteratorSetterParity.h>

namespace facebook::react {

using folly::dynamic;

TEST(ViewPropsIteratorSetterParityTest, setsAndClearsViewProps) {
  const auto parity = buildIteratorSetterParity<ViewProps>(dynamic::object(
      "opacity", 0.5)("backgroundColor", 0xFF00FF00)("shadowColor", 0xFF0000FF)(
      "shadowOpacity", 0.25)("shadowRadius", 4)(
      "transform", dynamic::array(dynamic::object("rotate", "45deg")))(
      "backfaceVisibility", "hidden")("shouldRasterizeIOS", true)("zIndex", 3)(
      "pointerEvents", "box-none")(
      "hitSlop", dynamic::object("top", 1)("left", 2)("bottom", 3)("right", 4))(
      "collapsable", false)("removeClippedSubviews", true)(
      "outlineColor", 0xFFFF0000)("outlineWidth", 2)("borderTopLeftRadius", 6)(
      "borderColor", 0xFF00FFFF)("padding", 10)("width", 100)("height", 50)(
      "nativeID", "native")("testID", "test")("accessible", true)(
      "accessibilityLabel", "label")(
      "accessibilityCollection",
      dynamic::object("itemCount", 3)("rowCount", 3)("columnCount", 1)(
          "hierarchical", false))(
      "accessibilityCollectionItem",
      dynamic::object("itemIndex", 1)("rowIndex", 1)("rowSpan", 1)(
          "columnIndex", 0)("columnSpan", 1)("heading", false))(
      "onPointerUp", true)("focusable", true));

  EXPECT_ITERATOR_SETTER_PARITY(parity, opacity);
  EXPECT_ITERATOR_SETTER_PARITY(parity, backgroundColor);
  EXPECT_ITERATOR_SETTER_PARITY(parity, shadowColor);
  EXPECT_ITERATOR_SETTER_PARITY(parity, shadowOpacity);
  EXPECT_ITERATOR_SETTER_PARITY(parity, shadowRadius);
  EXPECT_ITERATOR_SETTER_PARITY(parity, transform);
  EXPECT_ITERATOR_SETTER_PARITY(parity, backfaceVisibility);
  EXPECT_ITERATOR_SETTER_PARITY(parity, shouldRasterize);
  EXPECT_ITERATOR_SETTER_PARITY(parity, zIndex);
  EXPECT_ITERATOR_SETTER_PARITY(parity, pointerEvents);
  EXPECT_ITERATOR_SETTER_PARITY(parity, hitSlop);
  EXPECT_ITERATOR_SETTER_PARITY(parity, collapsable);
  EXPECT_ITERATOR_SETTER_PARITY(parity, removeClippedSubviews);
  EXPECT_ITERATOR_SETTER_PARITY(parity, outlineColor);
  EXPECT_ITERATOR_SETTER_PARITY(parity, outlineWidth);
  EXPECT_ITERATOR_SETTER_PARITY(parity, borderRadii);
  EXPECT_ITERATOR_SETTER_PARITY(parity, borderColors);
  EXPECT_ITERATOR_SETTER_PARITY(parity, yogaStyle);
  EXPECT_ITERATOR_SETTER_PARITY(parity, nativeId);
  EXPECT_ITERATOR_SETTER_PARITY(parity, testId);
  EXPECT_ITERATOR_SETTER_PARITY(parity, accessible);
  EXPECT_ITERATOR_SETTER_PARITY(parity, accessibilityLabel);
  EXPECT_ITERATOR_SETTER_PARITY(parity, accessibilityCollection);
  EXPECT_ITERATOR_SETTER_PARITY(parity, accessibilityCollectionItem);
  EXPECT_ITERATOR_SETTER_PARITY(parity, events);
  EXPECT_ITERATOR_SETTER_PARITY(parity, focusable);
}

TEST(ViewPropsIteratorSetterParityTest, keepsPropsAnUpdateOmits) {
  const auto source =
      buildClassicAndIteratorProps(
          ViewProps{}, dynamic::object("opacity", 0.5)("nativeID", "initial"))
          .first;
  const auto [updatedClassic, updatedIterator] = buildClassicAndIteratorProps(
      source, dynamic::object("nativeID", "updated"));

  EXPECT_EQ(updatedIterator.opacity, 0.5);
  EXPECT_EQ(updatedIterator.opacity, updatedClassic.opacity);
  EXPECT_EQ(updatedIterator.nativeId, "updated");
  EXPECT_EQ(updatedIterator.nativeId, updatedClassic.nativeId);
}

} // namespace facebook::react
