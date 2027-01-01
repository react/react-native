/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 */

package com.facebook.react.uimanager

import android.view.View

/**
 * Applies opacity and transform from the shared animation backend through typed setters (see
 * [BaseViewManager.applyAnimatedProps]), for the view managers whose handling of those props is
 * known to match the props path.
 */
internal object AnimatedPropsApplier {

  /** Applies the props to a view of a manager that `SurfaceMountingManager` covers. */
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
}
