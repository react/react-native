/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @generated SignedSource<<db470a27bc8a5daafb1ba1ac4a00ccd9>>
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

#pragma once

#include <react/cxxstableapi/PrivateGuard.h>

namespace facebook::react {

class ReactNativeFeatureFlagsProvider {
 public:
  virtual ~ReactNativeFeatureFlagsProvider() = default;

  virtual bool commonTestFlag() = 0;
  virtual bool cdpInteractionMetricsEnabled() = 0;
  virtual bool deferModalDialogShowAndroid() = 0;
  virtual bool deferPreparedLayoutReactTagsToMountAndroid() = 0;
  virtual bool deferTextInputTruncationIOS() = 0;
  virtual bool disableEarlyViewCommandExecution() = 0;
  virtual bool disableIdleEventDispatchFrameCallbackRearmAndroid() = 0;
  virtual bool disableIdleMountItemFrameCallbackRearmAndroid() = 0;
  virtual bool disableMountItemReorderingAndroid() = 0;
  virtual bool enableAccessibilityOrder() = 0;
  virtual bool enableAccumulatedUpdatesInRawPropsAndroid() = 0;
  virtual bool enableAliasedTextRoleInheritance() = 0;
  virtual bool enableAnimatedTransformsInLayoutQueries() = 0;
  virtual bool enableAsyncDiskCacheCheckInMultiSourceImageAndroid() = 0;
  virtual bool enableBridgelessArchitecture() = 0;
  virtual bool enableCppPropsIteratorSetter() = 0;
  virtual bool enableCustomFocusSearchOnClippedElementsAndroid() = 0;
  virtual bool enableDestroyShadowTreeRevisionAsync() = 0;
  virtual bool enableDirectSubtreeMutations() = 0;
  virtual bool enableDoubleMeasurementFixAndroid() = 0;
  virtual bool enableEagerRootViewAttachment() = 0;
  virtual bool enableExclusivePropsUpdateAndroid() = 0;
  virtual bool enableFabricCommitBranching() = 0;
  virtual bool enableFabricCommitBranchingMergeOnMainThread() = 0;
  virtual bool enableFabricLogs() = 0;
  virtual bool enableFlexItemPercentMinMaxAgainstContainerInStrictMode() = 0;
  virtual bool enableFlexboxAutoMinSizeInStrictMode() = 0;
  virtual bool enableFlushSync() = 0;
  virtual bool enableFollowUpMountItemDispatchAndroid() = 0;
  virtual bool enableIOSCompressedTextFrameAdjustment() = 0;
  virtual bool enableIOSTextBaselineOffsetPerLine() = 0;
  virtual bool enableIOSTextStorageWithoutNotifications() = 0;
  virtual bool enableIOSViewClipToPaddingBox() = 0;
  virtual bool enableIOSViewNativeUniformBorder() = 0;
  virtual bool enableIdleTimerStopAndroid() = 0;
  virtual bool enableImagePrefetchingAndroid() = 0;
  virtual bool enableImagePrepareForDisplayIOS() = 0;
  virtual bool enableImageTransparentTintColor() = 0;
  virtual bool enableImmediateUpdateModeForContentOffsetChanges() = 0;
  virtual bool enableImmediateUpdateModeForScrollContentView() = 0;
  virtual bool enableImperativeEvents() = 0;
  virtual bool enableImperativeFocus() = 0;
  virtual bool enableInteractableResponderViews() = 0;
  virtual bool enableInteractiveInlineButtons() = 0;
  virtual bool enableInteropViewManagerClassLookUpOptimizationIOS() = 0;
  virtual bool enableIntersectionObserverByDefault() = 0;
  virtual bool enableKeyEvents() = 0;
  virtual bool enableLayoutAnimationsOnAndroid() = 0;
  virtual bool enableLayoutAnimationsOnIOS() = 0;
  virtual bool enableModuleArgumentNSNullConversionIOS() = 0;
  virtual bool enableMountingCoordinatorPullModelAndroid() = 0;
  virtual bool enableMutationObserverByDefault() = 0;
  virtual bool enableNativeCSSParsing() = 0;
  virtual bool enableNetworkImageResizingAndroid() = 0;
  virtual bool enablePercentHeightAgainstDefiniteOwnerInStrictMode() = 0;
  virtual bool enablePreallocatedPropsDiffOnInsertAndroid() = 0;
  virtual bool enablePreparedTextAccessibilityCharacterLocations() = 0;
  virtual bool enablePreparedTextLayout() = 0;
  virtual bool enablePropsUpdateReconciliationAndroid() = 0;
  virtual bool enableResizeObserverByDefault() = 0;
  virtual bool enableSwiftUIBasedFilters() = 0;
  virtual bool enableTimerSleepAndroid() = 0;
  virtual bool enableViewCulling() = 0;
  virtual bool enableViewRecycling() = 0;
  virtual bool enableViewRecyclingForImage() = 0;
  virtual bool enableViewRecyclingForScrollView() = 0;
  virtual bool enableViewRecyclingForText() = 0;
  virtual bool enableViewRecyclingForView() = 0;
  virtual bool enableVirtualViewContainerStateExperimental() = 0;
  virtual bool fixBorderlessRippleAndroid() = 0;
  virtual bool fixMappingOfEventPrioritiesBetweenFabricAndReact() = 0;
  virtual bool fixMultilineContentJumpAndroid() = 0;
  virtual bool fixProgrammaticScrollMomentumEventsIOS() = 0;
  virtual bool fixTextInlineViewLineHeight() = 0;
  virtual bool fixTextLayoutOnPixelDensityChange() = 0;
  virtual bool fixYogaFlexBasisFitContentInMainAxis() = 0;
  virtual bool fuseboxAssertSingleHostState() = 0;
  virtual bool fuseboxEnabledRelease() = 0;
  virtual bool fuseboxFrameRecordingEnabled() = 0;
  virtual bool fuseboxScreenshotCaptureEnabled() = 0;
  virtual bool fuseboxWebSocketEventsEnabled() = 0;
  virtual bool keepTimersRunningWhileHostPausedAndroid() = 0;
  virtual bool optimizedAnimatedPropUpdates() = 0;
  virtual bool overrideBySynchronousMountPropsAtMountingAndroid() = 0;
  virtual bool perfIssuesEnabled() = 0;
  virtual bool perfMonitorV2Enabled() = 0;
  virtual double preparedTextCacheSize() = 0;
  virtual bool preventShadowTreeCommitExhaustion() = 0;
  virtual bool redBoxV2Android() = 0;
  virtual bool redBoxV2IOS() = 0;
  virtual bool serializeModalPresentationIOS() = 0;
  virtual bool shouldPressibilityUseW3CPointerEventsForHover() = 0;
  virtual bool shouldTriggerResponderTransferOnScrollAndroid() = 0;
  virtual bool skipActivityIdentityAssertionOnHostPause() = 0;
  virtual bool skipIdenticalTextInputStateUpdatesAndroid() = 0;
  virtual bool skipNativePropsForViewManagerWithDelegateAndroid() = 0;
  virtual bool skipUnchangedChildrenInDifferentiator() = 0;
  virtual bool skipUnhandledImageLoadEventsAndroid() = 0;
  virtual bool syncAndroidClipBoundsWithOverflow() = 0;
  virtual bool traceTurboModulePromiseRejectionsOnAndroid() = 0;
  virtual bool updateRuntimeShadowNodeReferencesOnCommit() = 0;
  virtual bool updateRuntimeShadowNodeReferencesOnCommitThread() = 0;
  virtual bool useFabricInterop() = 0;
  virtual bool useJavaPreparedLayoutCacheAndroid() = 0;
  virtual bool useNativeViewConfigsInBridgelessMode() = 0;
  virtual bool useNestedScrollViewAndroid() = 0;
  virtual bool useSharedAnimatedBackend() = 0;
  virtual bool useTraitHiddenOnAndroid() = 0;
  virtual bool useTurboModuleInterop() = 0;
  virtual bool useWindowDensityForDisplayMetricsAndroid() = 0;
  virtual double viewCullingOutsetRatio() = 0;
  virtual bool viewTransitionEnabled() = 0;
  virtual bool viewTransitionUseHardwareBitmapAndroid() = 0;
  virtual double virtualViewPrerenderRatio() = 0;
};

} // namespace facebook::react
