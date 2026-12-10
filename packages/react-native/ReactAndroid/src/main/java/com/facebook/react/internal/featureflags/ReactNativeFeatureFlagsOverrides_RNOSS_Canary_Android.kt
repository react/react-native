/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @generated SignedSource<<79ed63663ba9456eb4af2fe767d5cbdb>>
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

public open class ReactNativeFeatureFlagsOverrides_RNOSS_Canary_Android : ReactNativeFeatureFlagsDefaults() {
  // We could use JNI to get the defaults from C++,
  // but that is more expensive than just duplicating the defaults here.

  override fun enableAccessibilityOrder(): Boolean = true

  override fun enableFlushSync(): Boolean = true

  override fun enableImperativeEvents(): Boolean = true

  override fun enableIntersectionObserverByDefault(): Boolean = true

  override fun enableResizeObserverByDefault(): Boolean = true

  override fun enableSwiftUIBasedFilters(): Boolean = true

  override fun fixBorderlessRippleAndroid(): Boolean = true

  override fun fixProgrammaticScrollMomentumEventsIOS(): Boolean = true

  override fun fixTextInlineViewLineHeight(): Boolean = true

  override fun optimizedAnimatedPropUpdates(): Boolean = true

  override fun serializeModalPresentationIOS(): Boolean = true

  override fun useNativeViewConfigsInBridgelessMode(): Boolean = true

  override fun useSharedAnimatedBackend(): Boolean = true

  override fun useTurboModuleInterop(): Boolean = true
}
