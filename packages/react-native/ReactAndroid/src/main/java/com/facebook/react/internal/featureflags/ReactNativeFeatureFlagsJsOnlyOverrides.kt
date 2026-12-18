/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @generated SignedSource<<79ecb16ac0a001c2c27a6fc96757b013>>
 */

/**
 * IMPORTANT: Do NOT modify this file directly.
 *
 * To change the definition of the flags, edit
 *   packages/react-native/scripts/featureflags/ReactNativeFeatureFlags.config.js.
 *
 * To regenerate this code, run the following script from the repo root:
 *   yarn featureflags --update
 */

package com.facebook.react.internal.featureflags

import com.facebook.proguard.annotations.DoNotStrip

@DoNotStrip
public class ReactNativeFeatureFlagsJsOnlyOverrides {
  @DoNotStrip @JvmField public var jsOnlyTestFlag: Boolean? = null

  @DoNotStrip @JvmField public var animatedDeferStartOfTimingAnimations: Boolean? = null

  @DoNotStrip @JvmField public var animatedForceNativeDriver: Boolean? = null

  @DoNotStrip @JvmField public var animatedKeepListenersOnDetach: Boolean? = null

  @DoNotStrip @JvmField public var animatedShouldSyncValueBeforeStartCallback: Boolean? = null

  @DoNotStrip @JvmField public var deferFlatListFocusChangeRenderUpdate: Boolean? = null

  @DoNotStrip @JvmField public var delayPressInInScrollView: Boolean? = null

  @DoNotStrip @JvmField public var enableStableFabricTextIdentity: Boolean? = null

  @DoNotStrip @JvmField public var externalElementInspectionEnabled: Boolean? = null

  @DoNotStrip @JvmField public var fixCrossOrientationNestedListViewability: Boolean? = null

  @DoNotStrip @JvmField public var fixVirtualizeListCollapseWindowSize: Boolean? = null

  @DoNotStrip @JvmField public var isLayoutAnimationEnabled: Boolean? = null

  @DoNotStrip @JvmField public var shouldUseAnimatedObjectForTransform: Boolean? = null

  @DoNotStrip @JvmField public var shouldUseRemoveClippedSubviewsAsDefaultOnIOS: Boolean? = null

  @DoNotStrip @JvmField public var shouldUseSetNativePropsInFabric: Boolean? = null
}
