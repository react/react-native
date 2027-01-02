/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @generated SignedSource<<de8d6bd32eea924a014d855c72cd6117>>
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
public interface ReactNativeFeatureFlagsProvider {
  @DoNotStrip public fun commonTestFlag(): Boolean

  @DoNotStrip public fun cdpInteractionMetricsEnabled(): Boolean

  @DoNotStrip public fun deferModalDialogShowAndroid(): Boolean

  @DoNotStrip public fun deferPreparedLayoutReactTagsToMountAndroid(): Boolean

  @DoNotStrip public fun deferTextInputTruncationIOS(): Boolean

  @DoNotStrip public fun disableEarlyViewCommandExecution(): Boolean

  @DoNotStrip public fun disableIdleEventDispatchFrameCallbackRearmAndroid(): Boolean

  @DoNotStrip public fun disableIdleMountItemFrameCallbackRearmAndroid(): Boolean

  @DoNotStrip public fun disableMountItemReorderingAndroid(): Boolean

  @DoNotStrip public fun enableAccessibilityOrder(): Boolean

  @DoNotStrip public fun enableAccumulatedUpdatesInRawPropsAndroid(): Boolean

  @DoNotStrip public fun enableAliasedTextRoleInheritance(): Boolean

  @DoNotStrip public fun enableAnimatedTransformsInLayoutQueries(): Boolean

  @DoNotStrip public fun enableAsyncDiskCacheCheckInMultiSourceImageAndroid(): Boolean

  @DoNotStrip public fun enableBridgelessArchitecture(): Boolean

  @DoNotStrip public fun enableCppPropsIteratorSetter(): Boolean

  @DoNotStrip public fun enableCustomFocusSearchOnClippedElementsAndroid(): Boolean

  @DoNotStrip public fun enableDestroyShadowTreeRevisionAsync(): Boolean

  @DoNotStrip public fun enableDirectSubtreeMutations(): Boolean

  @DoNotStrip public fun enableDoubleMeasurementFixAndroid(): Boolean

  @DoNotStrip public fun enableEagerRootViewAttachment(): Boolean

  @DoNotStrip public fun enableExclusivePropsUpdateAndroid(): Boolean

  @DoNotStrip public fun enableFabricCommitBranching(): Boolean

  @DoNotStrip public fun enableFabricCommitBranchingMergeOnMainThread(): Boolean

  @DoNotStrip public fun enableFabricLogs(): Boolean

  @DoNotStrip public fun enableFlexItemPercentMinMaxAgainstContainerInStrictMode(): Boolean

  @DoNotStrip public fun enableFlexboxAutoMinSizeInStrictMode(): Boolean

  @DoNotStrip public fun enableFlushSync(): Boolean

  @DoNotStrip public fun enableFollowUpMountItemDispatchAndroid(): Boolean

  @DoNotStrip public fun enableIOSCompressedTextFrameAdjustment(): Boolean

  @DoNotStrip public fun enableIOSTextBaselineOffsetPerLine(): Boolean

  @DoNotStrip public fun enableIOSTextStorageWithoutNotifications(): Boolean

  @DoNotStrip public fun enableIOSViewClipToPaddingBox(): Boolean

  @DoNotStrip public fun enableIOSViewNativeUniformBorder(): Boolean

  @DoNotStrip public fun enableIdleTimerStopAndroid(): Boolean

  @DoNotStrip public fun enableImagePrefetchingAndroid(): Boolean

  @DoNotStrip public fun enableImagePrepareForDisplayIOS(): Boolean

  @DoNotStrip public fun enableImageTransparentTintColor(): Boolean

  @DoNotStrip public fun enableImmediateUpdateModeForContentOffsetChanges(): Boolean

  @DoNotStrip public fun enableImmediateUpdateModeForScrollContentView(): Boolean

  @DoNotStrip public fun enableImperativeEvents(): Boolean

  @DoNotStrip public fun enableImperativeFocus(): Boolean

  @DoNotStrip public fun enableInteractableResponderViews(): Boolean

  @DoNotStrip public fun enableInteractiveInlineButtons(): Boolean

  @DoNotStrip public fun enableInteropViewManagerClassLookUpOptimizationIOS(): Boolean

  @DoNotStrip public fun enableIntersectionObserverByDefault(): Boolean

  @DoNotStrip public fun enableKeyEvents(): Boolean

  @DoNotStrip public fun enableLayoutAnimationsOnAndroid(): Boolean

  @DoNotStrip public fun enableLayoutAnimationsOnIOS(): Boolean

  @DoNotStrip public fun enableModuleArgumentNSNullConversionIOS(): Boolean

  @DoNotStrip public fun enableMountingCoordinatorPullModelAndroid(): Boolean

  @DoNotStrip public fun enableMutationObserverByDefault(): Boolean

  @DoNotStrip public fun enableNativeCSSParsing(): Boolean

  @DoNotStrip public fun enableNetworkImageResizingAndroid(): Boolean

  @DoNotStrip public fun enablePercentHeightAgainstDefiniteOwnerInStrictMode(): Boolean

  @DoNotStrip public fun enablePreallocatedPropsDiffOnInsertAndroid(): Boolean

  @DoNotStrip public fun enablePreparedTextAccessibilityCharacterLocations(): Boolean

  @DoNotStrip public fun enablePreparedTextLayout(): Boolean

  @DoNotStrip public fun enablePropsUpdateReconciliationAndroid(): Boolean

  @DoNotStrip public fun enableResizeObserverByDefault(): Boolean

  @DoNotStrip public fun enableSwiftUIBasedFilters(): Boolean

  @DoNotStrip public fun enableTimerSleepAndroid(): Boolean

  @DoNotStrip public fun enableViewCulling(): Boolean

  @DoNotStrip public fun enableViewRecycling(): Boolean

  @DoNotStrip public fun enableViewRecyclingForImage(): Boolean

  @DoNotStrip public fun enableViewRecyclingForScrollView(): Boolean

  @DoNotStrip public fun enableViewRecyclingForText(): Boolean

  @DoNotStrip public fun enableViewRecyclingForView(): Boolean

  @DoNotStrip public fun enableVirtualViewContainerStateExperimental(): Boolean

  @DoNotStrip public fun fixBorderlessRippleAndroid(): Boolean

  @DoNotStrip public fun fixMappingOfEventPrioritiesBetweenFabricAndReact(): Boolean

  @DoNotStrip public fun fixMultilineContentJumpAndroid(): Boolean

  @DoNotStrip public fun fixProgrammaticScrollMomentumEventsIOS(): Boolean

  @DoNotStrip public fun fixTextInlineViewLineHeight(): Boolean

  @DoNotStrip public fun fixTextLayoutOnPixelDensityChange(): Boolean

  @DoNotStrip public fun fixYogaFlexBasisFitContentInMainAxis(): Boolean

  @DoNotStrip public fun fuseboxAssertSingleHostState(): Boolean

  @DoNotStrip public fun fuseboxEnabledRelease(): Boolean

  @DoNotStrip public fun fuseboxFrameRecordingEnabled(): Boolean

  @DoNotStrip public fun fuseboxScreenshotCaptureEnabled(): Boolean

  @DoNotStrip public fun fuseboxWebSocketEventsEnabled(): Boolean

  @DoNotStrip public fun keepTimersRunningWhileHostPausedAndroid(): Boolean

  @DoNotStrip public fun optimizedAnimatedPropUpdates(): Boolean

  @DoNotStrip public fun overrideBySynchronousMountPropsAtMountingAndroid(): Boolean

  @DoNotStrip public fun perfIssuesEnabled(): Boolean

  @DoNotStrip public fun perfMonitorV2Enabled(): Boolean

  @DoNotStrip public fun preparedTextCacheSize(): Double

  @DoNotStrip public fun preventShadowTreeCommitExhaustion(): Boolean

  @DoNotStrip public fun redBoxV2Android(): Boolean

  @DoNotStrip public fun redBoxV2IOS(): Boolean

  @DoNotStrip public fun serializeModalPresentationIOS(): Boolean

  @DoNotStrip public fun shouldPressibilityUseW3CPointerEventsForHover(): Boolean

  @DoNotStrip public fun shouldTriggerResponderTransferOnScrollAndroid(): Boolean

  @DoNotStrip public fun skipActivityIdentityAssertionOnHostPause(): Boolean

  @DoNotStrip public fun skipIdenticalTextInputStateUpdatesAndroid(): Boolean

  @DoNotStrip public fun skipNativePropsForViewManagerWithDelegateAndroid(): Boolean

  @DoNotStrip public fun skipUnchangedChildrenInDifferentiator(): Boolean

  @DoNotStrip public fun skipUnhandledImageLoadEventsAndroid(): Boolean

  @DoNotStrip public fun syncAndroidClipBoundsWithOverflow(): Boolean

  @DoNotStrip public fun traceTurboModulePromiseRejectionsOnAndroid(): Boolean

  @DoNotStrip public fun updateRuntimeShadowNodeReferencesOnCommit(): Boolean

  @DoNotStrip public fun updateRuntimeShadowNodeReferencesOnCommitThread(): Boolean

  @DoNotStrip public fun useFabricInterop(): Boolean

  @DoNotStrip public fun useJavaPreparedLayoutCacheAndroid(): Boolean

  @DoNotStrip public fun useNativeViewConfigsInBridgelessMode(): Boolean

  @DoNotStrip public fun useNestedScrollViewAndroid(): Boolean

  @DoNotStrip public fun useSharedAnimatedBackend(): Boolean

  @DoNotStrip public fun useTraitHiddenOnAndroid(): Boolean

  @DoNotStrip public fun useTurboModuleInterop(): Boolean

  @DoNotStrip public fun useWindowDensityForDisplayMetricsAndroid(): Boolean

  @DoNotStrip public fun viewCullingOutsetRatio(): Double

  @DoNotStrip public fun viewTransitionEnabled(): Boolean

  @DoNotStrip public fun viewTransitionUseHardwareBitmapAndroid(): Boolean

  @DoNotStrip public fun virtualViewPrerenderRatio(): Double
}
