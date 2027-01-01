/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <react/cxxstableapi/FrameworksGuard.h>

#include <React/Graphics.h>

#ifdef RN_SERIALIZABLE_STATE
#include <folly/dynamic.h>
#endif

namespace facebook::react {

/*
 * State for <ScrollView> component.
 */
class ScrollViewState final {
 public:
  ScrollViewState(Point contentOffset, Rect contentBoundingRect, int scrollAwayPaddingTop);
  ScrollViewState() = default;

  Point contentOffset;
  Rect contentBoundingRect;
  int scrollAwayPaddingTop{0};
  int scrollAwayPaddingBottom{0};

  /*
   * View Culling has to be disabled when accessibility features are used.
   * View Culling removes views from view hierarchy and for example VoiceOver
   * wouldn't recognise there is a view outside of the viewport that it can
   * scroll to.
   */
  bool disableViewCulling{false};

  /*
   * Returns size of scrollable area.
   */
  Size getContentSize() const;

#ifdef RN_SERIALIZABLE_STATE
  // Android writes these keys in ReactScrollViewHelper.forceUpdateState and
  // reads every key `getDynamic` writes in loadFabricScrollState. The bottom
  // padding defaults to 0 for platform code that doesn't send it.
  ScrollViewState(const ScrollViewState &previousState, folly::dynamic data)
      : contentOffset({(Float)data["contentOffsetLeft"].getDouble(), (Float)data["contentOffsetTop"].getDouble()}),
        contentBoundingRect(previousState.contentBoundingRect),
        scrollAwayPaddingTop((Float)data["scrollAwayPaddingTop"].getDouble()),
        scrollAwayPaddingBottom(static_cast<int>(data.getDefault("scrollAwayPaddingBottom", 0.0).asDouble()))
  {
    contentBoundingRect.size.height =
        static_cast<Float>(data.getDefault("contentSizeHeight", getContentSize().height).asDouble());
  };

  folly::dynamic getDynamic() const
  {
    return folly::dynamic::object("contentOffsetLeft", contentOffset.x)("contentOffsetTop", contentOffset.y)(
        "contentSizeHeight", getContentSize().height)("scrollAwayPaddingTop", scrollAwayPaddingTop)(
        "scrollAwayPaddingBottom", scrollAwayPaddingBottom);
  };
#endif
};

} // namespace facebook::react
