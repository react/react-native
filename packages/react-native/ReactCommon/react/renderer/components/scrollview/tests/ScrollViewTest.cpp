/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#include <react/renderer/components/scrollview/ScrollEvent.h>
#include <react/renderer/components/scrollview/ScrollViewState.h>

#include <gtest/gtest.h>
#include <hermes/hermes.h>
#include <jsi/jsi.h>

namespace facebook::react {

TEST(ScrollViewStateTest, defaultConstructor) {
  ScrollViewState state;

  EXPECT_EQ(state.contentOffset.x, 0);
  EXPECT_EQ(state.contentOffset.y, 0);
  EXPECT_EQ(state.scrollAwayPaddingTop, 0);
  EXPECT_EQ(state.scrollAwayPaddingBottom, 0);
  EXPECT_FALSE(state.disableViewCulling);
}

TEST(ScrollViewStateTest, parameterizedConstructor) {
  Point contentOffset{.x = 10.0f, .y = 20.0f};
  Rect contentBoundingRect{
      .origin = {.x = 0.0f, .y = 0.0f},
      .size = {.width = 100.0f, .height = 200.0f}};
  int scrollAwayPaddingTop = 5;

  ScrollViewState state(
      contentOffset, contentBoundingRect, scrollAwayPaddingTop);

  EXPECT_EQ(state.contentOffset.x, 10.0f);
  EXPECT_EQ(state.contentOffset.y, 20.0f);
  EXPECT_EQ(state.scrollAwayPaddingTop, 5);
  EXPECT_FALSE(state.disableViewCulling);
}

TEST(ScrollViewStateTest, getContentSize) {
  Point contentOffset{.x = 0.0f, .y = 0.0f};
  Rect contentBoundingRect{
      .origin = {.x = 0.0f, .y = 0.0f},
      .size = {.width = 150.0f, .height = 300.0f}};
  int scrollAwayPaddingTop = 0;

  ScrollViewState state(
      contentOffset, contentBoundingRect, scrollAwayPaddingTop);

  Size contentSize = state.getContentSize();
  EXPECT_EQ(contentSize.width, 150.0f);
  EXPECT_EQ(contentSize.height, 300.0f);
}

TEST(ScrollViewStateTest, disableViewCulling) {
  ScrollViewState state;

  // Default should be false
  EXPECT_FALSE(state.disableViewCulling);

  // Can be set to true
  state.disableViewCulling = true;
  EXPECT_TRUE(state.disableViewCulling);
}

TEST(ScrollViewStateTest, contentOffsetWithNegativeValues) {
  Point contentOffset{.x = -10.0f, .y = -20.0f};
  Rect contentBoundingRect{
      .origin = {.x = 0.0f, .y = 0.0f},
      .size = {.width = 100.0f, .height = 200.0f}};
  int scrollAwayPaddingTop = 0;

  ScrollViewState state(
      contentOffset, contentBoundingRect, scrollAwayPaddingTop);

  EXPECT_EQ(state.contentOffset.x, -10.0f);
  EXPECT_EQ(state.contentOffset.y, -20.0f);
}

TEST(ScrollViewStateTest, zeroSizeContentBoundingRect) {
  Point contentOffset{.x = 0.0f, .y = 0.0f};
  Rect contentBoundingRect{
      .origin = {.x = 0.0f, .y = 0.0f},
      .size = {.width = 0.0f, .height = 0.0f}};
  int scrollAwayPaddingTop = 0;

  ScrollViewState state(
      contentOffset, contentBoundingRect, scrollAwayPaddingTop);

  Size contentSize = state.getContentSize();
  EXPECT_EQ(contentSize.width, 0.0f);
  EXPECT_EQ(contentSize.height, 0.0f);
}

#ifdef RN_SERIALIZABLE_STATE
TEST(ScrollViewStateTest, serializesScrollAwayPadding) {
  ScrollViewState state;
  state.scrollAwayPaddingTop = 12;
  state.scrollAwayPaddingBottom = 34;

  auto data = state.getDynamic();

  EXPECT_EQ(data["scrollAwayPaddingTop"].asDouble(), 12);
  EXPECT_EQ(data["scrollAwayPaddingBottom"].asDouble(), 34);
}

TEST(ScrollViewStateTest, keepsScrollAwayPaddingBottomFromPlatform) {
  folly::dynamic data = folly::dynamic::object("contentOffsetLeft", 0.0)(
      "contentOffsetTop", 50.0)("scrollAwayPaddingTop", 12.0)(
      "scrollAwayPaddingBottom", 34.0);

  ScrollViewState state(ScrollViewState{}, data);

  EXPECT_EQ(state.scrollAwayPaddingTop, 12);
  EXPECT_EQ(state.scrollAwayPaddingBottom, 34);
  EXPECT_EQ(state.getDynamic()["scrollAwayPaddingBottom"].asDouble(), 34);
}

TEST(ScrollViewStateTest, defaultsMissingScrollAwayPaddingBottom) {
  folly::dynamic data = folly::dynamic::object("contentOffsetLeft", 0.0)(
      "contentOffsetTop", 0.0)("scrollAwayPaddingTop", 0.0);

  ScrollViewState state(ScrollViewState{}, data);

  EXPECT_EQ(state.scrollAwayPaddingBottom, 0);
}
#endif

TEST(ScrollEventPayloadTest, publishesPropertiesOnDistinctRuntimes) {
  ScrollEndDragEvent event{};
  event.contentOffset = {10, 20};
  event.contentInset = {1, 2, 3, 4};
  event.contentSize = {300, 900};
  event.containerSize = {300, 600};
  event.zoomScale = 1.5;
  event.targetContentOffset = {12, 24};
  event.velocity = {0.5, -1.25};

  auto firstRuntime = hermes::makeHermesRuntime();
  auto secondRuntime = hermes::makeHermesRuntime();
  for (auto* runtime :
       {firstRuntime.get(), secondRuntime.get(), firstRuntime.get()}) {
    auto object = event.asJSIValue(*runtime).asObject(*runtime);
    auto offset =
        object.getProperty(*runtime, "contentOffset").asObject(*runtime);
    EXPECT_EQ(offset.getProperty(*runtime, "x").asNumber(), 10);
    EXPECT_EQ(offset.getProperty(*runtime, "y").asNumber(), 20);
    auto target =
        object.getProperty(*runtime, "targetContentOffset").asObject(*runtime);
    EXPECT_EQ(target.getProperty(*runtime, "y").asNumber(), 24);
    auto velocity = object.getProperty(*runtime, "velocity").asObject(*runtime);
    EXPECT_EQ(velocity.getProperty(*runtime, "x").asNumber(), 0.5);
    EXPECT_EQ(object.getProperty(*runtime, "zoomScale").asNumber(), 1.5);
  }
}

} // namespace facebook::react
