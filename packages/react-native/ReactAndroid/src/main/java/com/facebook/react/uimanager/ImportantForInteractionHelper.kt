/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.uimanager

import android.view.View
import com.facebook.react.R
import com.facebook.react.internal.featureflags.ReactNativeFeatureFlags
import com.facebook.react.uimanager.style.Overflow

/**
 * Helper class for managing the important_for_interaction view tag. This tag determines how a view
 * participates in interaction handling.
 */
internal object ImportantForInteractionHelper {
  /** The view is important for interaction. */
  const val IMPORTANT_FOR_INTERACTION_YES: Int = 0x1

  /** The view is not important for interaction. */
  const val IMPORTANT_FOR_INTERACTION_NO: Int = 0x2

  /** Descendants of this view should be excluded from interaction handling. */
  const val IMPORTANT_FOR_INTERACTION_EXCLUDE_DESCENDANTS: Int = 0x4

  /** CSS pointer-events: auto heuristics. */
  const val IMPORTANT_FOR_INTERACTION_AUTO_CSSPOINTEREVENTSAUTO: Int = 0x8

  const val IMPORTANT_FOR_INTERACTION_DONT_CLIP_DESCENDANTS: Int = 0x10

  /** What the view draws doesn't hide the views behind it. */
  const val IMPORTANT_FOR_INTERACTION_TRANSPARENT_FOR_VISUALS: Int = 0x80

  /**
   * Sets the important_for_interaction tag on a view based on the given [PointerEvents] value.
   *
   * Note: The pointer events value alone does not determine if a view is important for interaction.
   * A view with pointerEvents=auto or pointerEvents=box-only can be important for interaction if
   * none of its ancestors is blocking pointer events with pointerEvents=none or box-none.
   *
   * @param view The view to set the tag on
   * @param pointerEvents The pointer events value to convert and set
   * @param overflow The overflow value; descendants are not clipped when it is [Overflow.VISIBLE]
   */
  @JvmStatic
  fun setImportantForInteraction(view: View, pointerEvents: PointerEvents, overflow: Overflow) {
    if (!ReactNativeFeatureFlags.syncAndroidClipBoundsWithOverflow()) return
    val value =
        when (pointerEvents) {
          PointerEvents.AUTO -> IMPORTANT_FOR_INTERACTION_AUTO_CSSPOINTEREVENTSAUTO
          PointerEvents.NONE ->
              IMPORTANT_FOR_INTERACTION_NO or IMPORTANT_FOR_INTERACTION_EXCLUDE_DESCENDANTS
          PointerEvents.BOX_ONLY ->
              IMPORTANT_FOR_INTERACTION_AUTO_CSSPOINTEREVENTSAUTO or
                  IMPORTANT_FOR_INTERACTION_EXCLUDE_DESCENDANTS
          PointerEvents.BOX_NONE -> IMPORTANT_FOR_INTERACTION_NO
        } or
            (if (overflow == Overflow.VISIBLE) IMPORTANT_FOR_INTERACTION_DONT_CLIP_DESCENDANTS
            else 0)
    view.setTag(R.id.important_for_interaction, value)
  }

  /**
   * Sets the important_for_interaction tag on an image view. An image that lets touches through is
   * also marked as visually transparent, so that it doesn't hide the view that gets those touches:
   * how much of its bounds an image fills isn't visible in the view tree.
   *
   * @param view The image view to set the tag on
   * @param pointerEvents The pointer events value to convert and set
   */
  @JvmStatic
  fun setImageImportantForInteraction(view: View, pointerEvents: PointerEvents) {
    if (!ReactNativeFeatureFlags.syncAndroidClipBoundsWithOverflow()) return
    setImportantForInteraction(view, pointerEvents, Overflow.HIDDEN)
    if (!PointerEvents.canBeTouchTarget(pointerEvents)) {
      val value = view.getTag(R.id.important_for_interaction) as Int
      view.setTag(
          R.id.important_for_interaction,
          value or IMPORTANT_FOR_INTERACTION_TRANSPARENT_FOR_VISUALS,
      )
    }
  }

  /**
   * Tags a view that doesn't implement [ReactPointerEventsView] as pointerEvents=auto, which is how
   * [TouchTargetHelper] hit-tests it, unless the view's own props already set the tag.
   *
   * The mounting layer calls this once for each view it creates, rather than the view managers on
   * every prop update: it reads a feature flag, and view managers outside React Native are unit
   * tested without feature flags set up.
   *
   * @param view The view to set the tag on
   */
  @JvmStatic
  fun setDefaultImportantForInteraction(view: View) {
    if (!ReactNativeFeatureFlags.syncAndroidClipBoundsWithOverflow()) return
    if (view is ReactPointerEventsView || view.getTag(R.id.important_for_interaction) != null) {
      return
    }
    view.setTag(R.id.important_for_interaction, IMPORTANT_FOR_INTERACTION_AUTO_CSSPOINTEREVENTSAUTO)
  }
}
