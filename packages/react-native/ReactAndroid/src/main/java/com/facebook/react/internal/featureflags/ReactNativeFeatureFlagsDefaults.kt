/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @generated SignedSource<<d0a838be897e9d891ad2440f586c3148>>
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

public open class ReactNativeFeatureFlagsDefaults : ReactNativeFeatureFlagsProvider {
  // We could use JNI to get the defaults from C++,
  // but that is more expensive than just duplicating the defaults here.

  override fun commonTestFlag(): Boolean = false

  override fun cdpInteractionMetricsEnabled(): Boolean = false

  override fun deferModalDialogShowAndroid(): Boolean = false

  override fun deferPreparedLayoutReactTagsToMountAndroid(): Boolean = false

  override fun deferTextInputTruncationIOS(): Boolean = false

  override fun disableEarlyViewCommandExecution(): Boolean = false

  override fun disableIdleEventDispatchFrameCallbackRearmAndroid(): Boolean = false

  override fun disableIdleMountItemFrameCallbackRearmAndroid(): Boolean = false

  override fun disableMountItemReorderingAndroid(): Boolean = false

  override fun enableAccessibilityOrder(): Boolean = false

  override fun enableAccumulatedUpdatesInRawPropsAndroid(): Boolean = false

  override fun enableAliasedTextRoleInheritance(): Boolean = false

  override fun enableAnimatedTransformsInLayoutQueries(): Boolean = false

  override fun enableAsyncDiskCacheCheckInMultiSourceImageAndroid(): Boolean = true

  override fun enableBridgelessArchitecture(): Boolean = true

  override fun enableCppPropsIteratorSetter(): Boolean = false

  override fun enableCustomFocusSearchOnClippedElementsAndroid(): Boolean = true

  override fun enableDestroyShadowTreeRevisionAsync(): Boolean = false

  override fun enableDirectSubtreeMutations(): Boolean = false

  override fun enableDoubleMeasurementFixAndroid(): Boolean = false

  override fun enableEagerRootViewAttachment(): Boolean = false

  override fun enableExclusivePropsUpdateAndroid(): Boolean = false

  override fun enableFabricCommitBranching(): Boolean = false

  override fun enableFabricCommitBranchingMergeOnMainThread(): Boolean = false

  override fun enableFabricLogs(): Boolean = false

  override fun enableFlexItemPercentMinMaxAgainstContainerInStrictMode(): Boolean = false

  override fun enableFlexboxAutoMinSizeInStrictMode(): Boolean = false

  override fun enableFlushSync(): Boolean = false

  override fun enableFollowUpMountItemDispatchAndroid(): Boolean = false

  override fun enableIOSCompressedTextFrameAdjustment(): Boolean = false

  override fun enableIOSTextBaselineOffsetPerLine(): Boolean = false

  override fun enableIOSTextStorageWithoutNotifications(): Boolean = true

  override fun enableIOSViewClipToPaddingBox(): Boolean = false

  override fun enableIOSViewNativeUniformBorder(): Boolean = false

  override fun enableIdleTimerStopAndroid(): Boolean = false

  override fun enableImagePrefetchingAndroid(): Boolean = false

  override fun enableImagePrepareForDisplayIOS(): Boolean = true

  override fun enableImageTransparentTintColor(): Boolean = false

  override fun enableImmediateUpdateModeForContentOffsetChanges(): Boolean = false

  override fun enableImmediateUpdateModeForScrollContentView(): Boolean = false

  override fun enableImperativeEvents(): Boolean = true

  override fun enableImperativeFocus(): Boolean = false

  override fun enableInteractableResponderViews(): Boolean = false

  override fun enableInteractiveInlineButtons(): Boolean = false

  override fun enableInteropViewManagerClassLookUpOptimizationIOS(): Boolean = false

  override fun enableIntersectionObserverByDefault(): Boolean = false

  override fun enableKeyEvents(): Boolean = false

  override fun enableLayoutAnimationsOnAndroid(): Boolean = false

  override fun enableLayoutAnimationsOnIOS(): Boolean = true

  override fun enableModuleArgumentNSNullConversionIOS(): Boolean = false

  override fun enableMountingCoordinatorPullModelAndroid(): Boolean = false

  override fun enableMutationObserverByDefault(): Boolean = false

  override fun enableNativeCSSParsing(): Boolean = false

  override fun enableNetworkImageResizingAndroid(): Boolean = false

  override fun enablePercentHeightAgainstDefiniteOwnerInStrictMode(): Boolean = false

  override fun enablePreallocatedPropsDiffOnInsertAndroid(): Boolean = false

  override fun enablePreparedTextAccessibilityCharacterLocations(): Boolean = false

  override fun enablePreparedTextLayout(): Boolean = true

  override fun enablePropsUpdateReconciliationAndroid(): Boolean = false

  override fun enableResizeObserverByDefault(): Boolean = false

  override fun enableSwiftUIBasedFilters(): Boolean = true

  override fun enableTimerSleepAndroid(): Boolean = false

  override fun enableViewCulling(): Boolean = false

  override fun enableViewRecycling(): Boolean = false

  override fun enableViewRecyclingForImage(): Boolean = true

  override fun enableViewRecyclingForScrollView(): Boolean = false

  override fun enableViewRecyclingForText(): Boolean = true

  override fun enableViewRecyclingForView(): Boolean = true

  override fun enableVirtualViewContainerStateExperimental(): Boolean = false

  override fun fixBorderlessRippleAndroid(): Boolean = false

  override fun fixMappingOfEventPrioritiesBetweenFabricAndReact(): Boolean = false

  override fun fixMultilineContentJumpAndroid(): Boolean = false

  override fun fixProgrammaticScrollMomentumEventsIOS(): Boolean = false

  override fun fixTextInlineViewLineHeight(): Boolean = false

  override fun fixTextLayoutOnPixelDensityChange(): Boolean = false

  override fun fixYogaFlexBasisFitContentInMainAxis(): Boolean = false

  override fun fuseboxAssertSingleHostState(): Boolean = true

  override fun fuseboxEnabledRelease(): Boolean = false

  override fun fuseboxFrameRecordingEnabled(): Boolean = true

  override fun fuseboxScreenshotCaptureEnabled(): Boolean = true

  override fun fuseboxWebSocketEventsEnabled(): Boolean = true

  override fun keepTimersRunningWhileHostPausedAndroid(): Boolean = false

  override fun optimizedAnimatedPropUpdates(): Boolean = false

  override fun overrideBySynchronousMountPropsAtMountingAndroid(): Boolean = true

  override fun perfIssuesEnabled(): Boolean = false

  override fun perfMonitorV2Enabled(): Boolean = false

  override fun preparedTextCacheSize(): Double = 1000.0

  override fun preventShadowTreeCommitExhaustion(): Boolean = false

  override fun redBoxV2Android(): Boolean = false

  override fun redBoxV2IOS(): Boolean = false

  override fun serializeModalPresentationIOS(): Boolean = false

  override fun shouldPressibilityUseW3CPointerEventsForHover(): Boolean = false

  override fun shouldTriggerResponderTransferOnScrollAndroid(): Boolean = false

  override fun skipActivityIdentityAssertionOnHostPause(): Boolean = false

  override fun skipIdenticalTextInputStateUpdatesAndroid(): Boolean = false

  override fun skipNativePropsForViewManagerWithDelegateAndroid(): Boolean = false

  override fun skipUnchangedChildrenInDifferentiator(): Boolean = false

  override fun skipUnhandledImageLoadEventsAndroid(): Boolean = false

  override fun syncAndroidClipBoundsWithOverflow(): Boolean = false

  override fun traceTurboModulePromiseRejectionsOnAndroid(): Boolean = false

  override fun updateRuntimeShadowNodeReferencesOnCommit(): Boolean = false

  override fun updateRuntimeShadowNodeReferencesOnCommitThread(): Boolean = false

  override fun useFabricInterop(): Boolean = true

  override fun useJavaPreparedLayoutCacheAndroid(): Boolean = false

  override fun useNativeViewConfigsInBridgelessMode(): Boolean = false

  override fun useNestedScrollViewAndroid(): Boolean = false

  override fun useSharedAnimatedBackend(): Boolean = false

  override fun useTraitHiddenOnAndroid(): Boolean = false

  override fun useTurboModuleInterop(): Boolean = false

  override fun useWindowDensityForDisplayMetricsAndroid(): Boolean = false

  override fun viewCullingOutsetRatio(): Double = 0.0

  override fun viewTransitionEnabled(): Boolean = false

  override fun viewTransitionUseHardwareBitmapAndroid(): Boolean = false

  override fun virtualViewPrerenderRatio(): Double = 5.0
}
