/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @generated SignedSource<<beb3cc4dd77f362ee02ffaf40f1aa47e>>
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
import com.facebook.soloader.SoLoader

@DoNotStrip
public object ReactNativeFeatureFlagsCxxInterop {
  init {
    SoLoader.loadLibrary("react_featureflagsjni")
  }

  @DoNotStrip @JvmStatic public external fun commonTestFlag(): Boolean

  @DoNotStrip @JvmStatic public external fun cdpInteractionMetricsEnabled(): Boolean

  @DoNotStrip @JvmStatic public external fun deferModalDialogShowAndroid(): Boolean

  @DoNotStrip @JvmStatic public external fun deferPreparedLayoutReactTagsToMountAndroid(): Boolean

  @DoNotStrip @JvmStatic public external fun deferTextInputTruncationIOS(): Boolean

  @DoNotStrip @JvmStatic public external fun disableEarlyViewCommandExecution(): Boolean

  @DoNotStrip @JvmStatic public external fun disableIdleEventDispatchFrameCallbackRearmAndroid(): Boolean

  @DoNotStrip @JvmStatic public external fun disableIdleMountItemFrameCallbackRearmAndroid(): Boolean

  @DoNotStrip @JvmStatic public external fun disableMountItemReorderingAndroid(): Boolean

  @DoNotStrip @JvmStatic public external fun enableAccessibilityOrder(): Boolean

  @DoNotStrip @JvmStatic public external fun enableAccumulatedUpdatesInRawPropsAndroid(): Boolean

  @DoNotStrip @JvmStatic public external fun enableAliasedTextRoleInheritance(): Boolean

  @DoNotStrip @JvmStatic public external fun enableAnimatedTransformsInLayoutQueries(): Boolean

  @DoNotStrip @JvmStatic public external fun enableAsyncDiskCacheCheckInMultiSourceImageAndroid(): Boolean

  @DoNotStrip @JvmStatic public external fun enableBridgelessArchitecture(): Boolean

  @DoNotStrip @JvmStatic public external fun enableCppPropsIteratorSetter(): Boolean

  @DoNotStrip @JvmStatic public external fun enableCustomFocusSearchOnClippedElementsAndroid(): Boolean

  @DoNotStrip @JvmStatic public external fun enableDestroyShadowTreeRevisionAsync(): Boolean

  @DoNotStrip @JvmStatic public external fun enableDirectSubtreeMutations(): Boolean

  @DoNotStrip @JvmStatic public external fun enableDoubleMeasurementFixAndroid(): Boolean

  @DoNotStrip @JvmStatic public external fun enableEagerRootViewAttachment(): Boolean

  @DoNotStrip @JvmStatic public external fun enableExclusivePropsUpdateAndroid(): Boolean

  @DoNotStrip @JvmStatic public external fun enableFabricCommitBranching(): Boolean

  @DoNotStrip @JvmStatic public external fun enableFabricCommitBranchingMergeOnMainThread(): Boolean

  @DoNotStrip @JvmStatic public external fun enableFabricLogs(): Boolean

  @DoNotStrip @JvmStatic public external fun enableFlexItemPercentMinMaxAgainstContainerInStrictMode(): Boolean

  @DoNotStrip @JvmStatic public external fun enableFlexboxAutoMinSizeInStrictMode(): Boolean

  @DoNotStrip @JvmStatic public external fun enableFlushSync(): Boolean

  @DoNotStrip @JvmStatic public external fun enableFollowUpMountItemDispatchAndroid(): Boolean

  @DoNotStrip @JvmStatic public external fun enableIOSCompressedTextFrameAdjustment(): Boolean

  @DoNotStrip @JvmStatic public external fun enableIOSTextBaselineOffsetPerLine(): Boolean

  @DoNotStrip @JvmStatic public external fun enableIOSTextStorageWithoutNotifications(): Boolean

  @DoNotStrip @JvmStatic public external fun enableIOSViewClipToPaddingBox(): Boolean

  @DoNotStrip @JvmStatic public external fun enableIOSViewNativeUniformBorder(): Boolean

  @DoNotStrip @JvmStatic public external fun enableIdleTimerStopAndroid(): Boolean

  @DoNotStrip @JvmStatic public external fun enableImagePrefetchingAndroid(): Boolean

  @DoNotStrip @JvmStatic public external fun enableImagePrepareForDisplayIOS(): Boolean

  @DoNotStrip @JvmStatic public external fun enableImageTransparentTintColor(): Boolean

  @DoNotStrip @JvmStatic public external fun enableImmediateUpdateModeForContentOffsetChanges(): Boolean

  @DoNotStrip @JvmStatic public external fun enableImmediateUpdateModeForScrollContentView(): Boolean

  @DoNotStrip @JvmStatic public external fun enableImperativeEvents(): Boolean

  @DoNotStrip @JvmStatic public external fun enableImperativeFocus(): Boolean

  @DoNotStrip @JvmStatic public external fun enableInteractableResponderViews(): Boolean

  @DoNotStrip @JvmStatic public external fun enableInteractiveInlineButtons(): Boolean

  @DoNotStrip @JvmStatic public external fun enableInteropViewManagerClassLookUpOptimizationIOS(): Boolean

  @DoNotStrip @JvmStatic public external fun enableIntersectionObserverByDefault(): Boolean

  @DoNotStrip @JvmStatic public external fun enableKeyEvents(): Boolean

  @DoNotStrip @JvmStatic public external fun enableLayoutAnimationsOnAndroid(): Boolean

  @DoNotStrip @JvmStatic public external fun enableLayoutAnimationsOnIOS(): Boolean

  @DoNotStrip @JvmStatic public external fun enableModuleArgumentNSNullConversionIOS(): Boolean

  @DoNotStrip @JvmStatic public external fun enableMountingCoordinatorPullModelAndroid(): Boolean

  @DoNotStrip @JvmStatic public external fun enableMutationObserverByDefault(): Boolean

  @DoNotStrip @JvmStatic public external fun enableNativeCSSParsing(): Boolean

  @DoNotStrip @JvmStatic public external fun enableNetworkImageResizingAndroid(): Boolean

  @DoNotStrip @JvmStatic public external fun enablePercentHeightAgainstDefiniteOwnerInStrictMode(): Boolean

  @DoNotStrip @JvmStatic public external fun enablePreallocatedPropsDiffOnInsertAndroid(): Boolean

  @DoNotStrip @JvmStatic public external fun enablePreparedTextAccessibilityCharacterLocations(): Boolean

  @DoNotStrip @JvmStatic public external fun enablePreparedTextLayout(): Boolean

  @DoNotStrip @JvmStatic public external fun enablePropsUpdateReconciliationAndroid(): Boolean

  @DoNotStrip @JvmStatic public external fun enableResizeObserverByDefault(): Boolean

  @DoNotStrip @JvmStatic public external fun enableSwiftUIBasedFilters(): Boolean

  @DoNotStrip @JvmStatic public external fun enableTimerSleepAndroid(): Boolean

  @DoNotStrip @JvmStatic public external fun enableViewCulling(): Boolean

  @DoNotStrip @JvmStatic public external fun enableViewRecycling(): Boolean

  @DoNotStrip @JvmStatic public external fun enableViewRecyclingForImage(): Boolean

  @DoNotStrip @JvmStatic public external fun enableViewRecyclingForScrollView(): Boolean

  @DoNotStrip @JvmStatic public external fun enableViewRecyclingForText(): Boolean

  @DoNotStrip @JvmStatic public external fun enableViewRecyclingForView(): Boolean

  @DoNotStrip @JvmStatic public external fun enableVirtualViewContainerStateExperimental(): Boolean

  @DoNotStrip @JvmStatic public external fun fixBorderlessRippleAndroid(): Boolean

  @DoNotStrip @JvmStatic public external fun fixMappingOfEventPrioritiesBetweenFabricAndReact(): Boolean

  @DoNotStrip @JvmStatic public external fun fixMultilineContentJumpAndroid(): Boolean

  @DoNotStrip @JvmStatic public external fun fixProgrammaticScrollMomentumEventsIOS(): Boolean

  @DoNotStrip @JvmStatic public external fun fixTextInlineViewLineHeight(): Boolean

  @DoNotStrip @JvmStatic public external fun fixTextLayoutOnPixelDensityChange(): Boolean

  @DoNotStrip @JvmStatic public external fun fixYogaFlexBasisFitContentInMainAxis(): Boolean

  @DoNotStrip @JvmStatic public external fun fuseboxAssertSingleHostState(): Boolean

  @DoNotStrip @JvmStatic public external fun fuseboxEnabledRelease(): Boolean

  @DoNotStrip @JvmStatic public external fun fuseboxFrameRecordingEnabled(): Boolean

  @DoNotStrip @JvmStatic public external fun fuseboxScreenshotCaptureEnabled(): Boolean

  @DoNotStrip @JvmStatic public external fun fuseboxWebSocketEventsEnabled(): Boolean

  @DoNotStrip @JvmStatic public external fun keepTimersRunningWhileHostPausedAndroid(): Boolean

  @DoNotStrip @JvmStatic public external fun optimizedAnimatedPropUpdates(): Boolean

  @DoNotStrip @JvmStatic public external fun overrideBySynchronousMountPropsAtMountingAndroid(): Boolean

  @DoNotStrip @JvmStatic public external fun perfIssuesEnabled(): Boolean

  @DoNotStrip @JvmStatic public external fun perfMonitorV2Enabled(): Boolean

  @DoNotStrip @JvmStatic public external fun preparedTextCacheSize(): Double

  @DoNotStrip @JvmStatic public external fun preventShadowTreeCommitExhaustion(): Boolean

  @DoNotStrip @JvmStatic public external fun redBoxV2Android(): Boolean

  @DoNotStrip @JvmStatic public external fun redBoxV2IOS(): Boolean

  @DoNotStrip @JvmStatic public external fun serializeModalPresentationIOS(): Boolean

  @DoNotStrip @JvmStatic public external fun shouldPressibilityUseW3CPointerEventsForHover(): Boolean

  @DoNotStrip @JvmStatic public external fun shouldTriggerResponderTransferOnScrollAndroid(): Boolean

  @DoNotStrip @JvmStatic public external fun skipActivityIdentityAssertionOnHostPause(): Boolean

  @DoNotStrip @JvmStatic public external fun skipIdenticalTextInputStateUpdatesAndroid(): Boolean

  @DoNotStrip @JvmStatic public external fun skipNativePropsForViewManagerWithDelegateAndroid(): Boolean

  @DoNotStrip @JvmStatic public external fun skipUnchangedChildrenInDifferentiator(): Boolean

  @DoNotStrip @JvmStatic public external fun skipUnhandledImageLoadEventsAndroid(): Boolean

  @DoNotStrip @JvmStatic public external fun syncAndroidClipBoundsWithOverflow(): Boolean

  @DoNotStrip @JvmStatic public external fun traceTurboModulePromiseRejectionsOnAndroid(): Boolean

  @DoNotStrip @JvmStatic public external fun updateRuntimeShadowNodeReferencesOnCommit(): Boolean

  @DoNotStrip @JvmStatic public external fun updateRuntimeShadowNodeReferencesOnCommitThread(): Boolean

  @DoNotStrip @JvmStatic public external fun useFabricInterop(): Boolean

  @DoNotStrip @JvmStatic public external fun useJavaPreparedLayoutCacheAndroid(): Boolean

  @DoNotStrip @JvmStatic public external fun useNativeViewConfigsInBridgelessMode(): Boolean

  @DoNotStrip @JvmStatic public external fun useNestedScrollViewAndroid(): Boolean

  @DoNotStrip @JvmStatic public external fun useSharedAnimatedBackend(): Boolean

  @DoNotStrip @JvmStatic public external fun useTraitHiddenOnAndroid(): Boolean

  @DoNotStrip @JvmStatic public external fun useTurboModuleInterop(): Boolean

  @DoNotStrip @JvmStatic public external fun useWindowDensityForDisplayMetricsAndroid(): Boolean

  @DoNotStrip @JvmStatic public external fun viewCullingOutsetRatio(): Double

  @DoNotStrip @JvmStatic public external fun viewTransitionEnabled(): Boolean

  @DoNotStrip @JvmStatic public external fun viewTransitionUseHardwareBitmapAndroid(): Boolean

  @DoNotStrip @JvmStatic public external fun virtualViewPrerenderRatio(): Double

  @DoNotStrip @JvmStatic public external fun override(provider: Any)

  @DoNotStrip @JvmStatic public external fun dangerouslyReset()

  @DoNotStrip @JvmStatic public external fun dangerouslyForceOverride(provider: Any): String?
}
