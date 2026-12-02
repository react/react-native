/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.uimanager

import android.view.View
import com.facebook.react.views.view.ReactViewGroup
import com.facebook.react.views.view.ReactViewManager

/**
 * Applies opacity and transform from the shared animation backend through typed setters (see
 * [BaseViewManager.applyAnimatedProps]), for the view managers whose handling of those props is
 * known to match the props path.
 */
internal object AnimatedPropsApplier {

  /**
   * Whether [apply] covers views of this manager: only the core `View` manager, not its subclasses.
   * Before adding a manager, check that:
   * - its `updateState` doesn't read props, since the typed path leaves `ViewState.currentProps` as
   *   the last committed props instead of replacing them with the animated subset;
   * - any extra work in its `setOpacity` or `setTransformProperty` overrides also happens here,
   *   like [onTransformApplied] does for `View`.
   */
  fun supports(viewManager: ViewManager<*, *>): Boolean =
      viewManager.javaClass == ReactViewManager::class.java

  /** Applies the props to a view of a manager that [supports] covers. */
  fun apply(
      viewManager: ViewManager<*, *>,
      view: View,
      hasOpacity: Boolean,
      opacity: Double,
      transform: AnimatedTransform?,
  ) {
    @Suppress("UNCHECKED_CAST")
    (viewManager as BaseViewManager<View, *>).applyAnimatedProps(
        view,
        hasOpacity,
        opacity,
        transform,
    )
  }

  /** Mirrors `ReactViewManager.setTransformProperty`, which updates backface-dependent opacity. */
  @JvmStatic
  fun onTransformApplied(view: View) {
    (view as? ReactViewGroup)?.setBackfaceVisibilityDependantOpacity()
  }
}
