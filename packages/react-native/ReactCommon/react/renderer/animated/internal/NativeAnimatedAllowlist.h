/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

#pragma once

#include <react/cxxstableapi/PrivateGuard.h>

#include <string>
#include <unordered_set>

namespace facebook::react {

inline const std::unordered_set<std::string> &getDirectManipulationAllowlist()
{
  /**
   * Direct manipulation eligible styles allowed by the NativeAnimated JS
   * implementation. Keep in sync with
   * packages/react-native/Libraries/Animated/NativeAnimatedAllowlist.js
   */
  static const std::unordered_set<std::string> DIRECT_MANIPULATION_STYLES{
      /* SUPPORTED_COLOR_STYLES */
      "backgroundColor",
      "borderBottomColor",
      "borderColor",
      "borderEndColor",
      "borderLeftColor",
      "borderRightColor",
      "borderStartColor",
      "borderTopColor",
      "color",
      "tintColor",

      /* SUPPORTED STYLES */
      "borderBottomEndRadius",
      "borderBottomLeftRadius",
      "borderBottomRightRadius",
      "borderBottomStartRadius",
      "borderEndEndRadius",
      "borderEndStartRadius",
      "borderRadius",
      "borderTopEndRadius",
      "borderTopLeftRadius",
      "borderTopRightRadius",
      "borderTopStartRadius",
      "borderStartEndRadius",
      "borderStartStartRadius",
      "elevation",
      "opacity",
      "filter",
      "transform",
      "zIndex",
      /* ios styles */
      "shadowOpacity",
      "shadowRadius",
      /* legacy android transform properties */
      "scaleX",
      "scaleY",
      "translateX",
      "translateY",
  };
  return DIRECT_MANIPULATION_STYLES;
}

/**
 * Props a mounted view cannot apply on its own, because the platform view
 * derives them from ShadowNode state rather than from mountable props.
 *
 * `color` is the case this exists for: on both platforms the text a
 * `<Text>` paints comes from the attributed string its `ParagraphShadowNode`
 * builds and publishes as component state (an `NSAttributedString` drawn by
 * `RCTParagraphComponentView`, a `Spannable` applied by
 * `ReactTextViewManager.updateState`). Neither view manager exposes a `color`
 * prop setter, so a direct-manipulation write of `color` paints nothing; only
 * a commit re-runs the shadow node and regenerates that state.
 *
 * Unlike `getDirectManipulationAllowlist()`, which mirrors the JS list of
 * styles the native driver can animate at all, this answers a different
 * question: whether the value can reach the screen without a commit.
 */
inline const std::unordered_set<std::string> &getCommitOnlyProps()
{
  static const std::unordered_set<std::string> COMMIT_ONLY_PROPS{
      "color",
  };
  return COMMIT_ONLY_PROPS;
}
} // namespace facebook::react
