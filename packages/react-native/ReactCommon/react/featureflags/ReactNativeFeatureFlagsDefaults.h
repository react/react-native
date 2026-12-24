/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @generated SignedSource<<4c0a74e78f0a8388d07137de767bb4b9>>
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

#include <react/featureflags/ReactNativeFeatureFlagsProvider.h>

namespace facebook::react {

class ReactNativeFeatureFlagsDefaults : public ReactNativeFeatureFlagsProvider {
 public:
  ReactNativeFeatureFlagsDefaults() = default;

  bool commonTestFlag() override {
    return false;
  }

  bool cdpInteractionMetricsEnabled() override {
    return false;
  }

  bool deferModalDialogShowAndroid() override {
    return false;
  }

  bool deferPreparedLayoutReactTagsToMountAndroid() override {
    return false;
  }

  bool deferTextInputTruncationIOS() override {
    return false;
  }

  bool disableEarlyViewCommandExecution() override {
    return false;
  }

  bool disableIdleEventDispatchFrameCallbackRearmAndroid() override {
    return false;
  }

  bool disableIdleMountItemFrameCallbackRearmAndroid() override {
    return false;
  }

  bool disableMountItemReorderingAndroid() override {
    return false;
  }

  bool enableAccessibilityOrder() override {
    return false;
  }

  bool enableAccumulatedUpdatesInRawPropsAndroid() override {
    return false;
  }

  bool enableAliasedTextRoleInheritance() override {
    return false;
  }

  bool enableAnimatedTransformsInLayoutQueries() override {
    return false;
  }

  bool enableAsyncDiskCacheCheckInMultiSourceImageAndroid() override {
    return true;
  }

  bool enableBridgelessArchitecture() override {
    return true;
  }

  bool enableCppPropsIteratorSetter() override {
    return false;
  }

  bool enableCustomFocusSearchOnClippedElementsAndroid() override {
    return true;
  }

  bool enableDestroyShadowTreeRevisionAsync() override {
    return false;
  }

  bool enableDirectSubtreeMutations() override {
    return false;
  }

  bool enableDoubleMeasurementFixAndroid() override {
    return false;
  }

  bool enableEagerRootViewAttachment() override {
    return false;
  }

  bool enableExclusivePropsUpdateAndroid() override {
    return false;
  }

  bool enableFabricCommitBranching() override {
    return false;
  }

  bool enableFabricCommitBranchingMergeOnMainThread() override {
    return false;
  }

  bool enableFabricLogs() override {
    return false;
  }

  bool enableFlexItemPercentMinMaxAgainstContainerInStrictMode() override {
    return false;
  }

  bool enableFlexboxAutoMinSizeInStrictMode() override {
    return false;
  }

  bool enableFlushSync() override {
    return false;
  }

  bool enableFollowUpMountItemDispatchAndroid() override {
    return false;
  }

  bool enableIOSCompressedTextFrameAdjustment() override {
    return false;
  }

  bool enableIOSTextBaselineOffsetPerLine() override {
    return false;
  }

  bool enableIOSTextStorageWithoutNotifications() override {
    return true;
  }

  bool enableIOSViewClipToPaddingBox() override {
    return false;
  }

  bool enableIOSViewNativeUniformBorder() override {
    return false;
  }

  bool enableIdleTimerStopAndroid() override {
    return false;
  }

  bool enableImagePrefetchingAndroid() override {
    return false;
  }

  bool enableImagePrepareForDisplayIOS() override {
    return true;
  }

  bool enableImageTransparentTintColor() override {
    return false;
  }

  bool enableImmediateUpdateModeForContentOffsetChanges() override {
    return false;
  }

  bool enableImmediateUpdateModeForScrollContentView() override {
    return false;
  }

  bool enableImperativeEvents() override {
    return true;
  }

  bool enableImperativeFocus() override {
    return false;
  }

  bool enableInteractableResponderViews() override {
    return false;
  }

  bool enableInteractiveInlineButtons() override {
    return false;
  }

  bool enableInteropViewManagerClassLookUpOptimizationIOS() override {
    return false;
  }

  bool enableIntersectionObserverByDefault() override {
    return false;
  }

  bool enableKeyEvents() override {
    return false;
  }

  bool enableLayoutAnimationsOnAndroid() override {
    return false;
  }

  bool enableLayoutAnimationsOnIOS() override {
    return true;
  }

  bool enableModuleArgumentNSNullConversionIOS() override {
    return false;
  }

  bool enableMountingCoordinatorPullModelAndroid() override {
    return false;
  }

  bool enableMutationObserverByDefault() override {
    return false;
  }

  bool enableNativeCSSParsing() override {
    return false;
  }

  bool enableNetworkImageResizingAndroid() override {
    return false;
  }

  bool enablePercentHeightAgainstDefiniteOwnerInStrictMode() override {
    return false;
  }

  bool enablePreallocatedPropsDiffOnInsertAndroid() override {
    return false;
  }

  bool enablePreparedTextAccessibilityCharacterLocations() override {
    return false;
  }

  bool enablePreparedTextLayout() override {
    return true;
  }

  bool enablePropsUpdateReconciliationAndroid() override {
    return false;
  }

  bool enableResizeObserverByDefault() override {
    return false;
  }

  bool enableSwiftUIBasedFilters() override {
    return true;
  }

  bool enableTimerSleepAndroid() override {
    return false;
  }

  bool enableViewCulling() override {
    return false;
  }

  bool enableViewRecycling() override {
    return false;
  }

  bool enableViewRecyclingForImage() override {
    return true;
  }

  bool enableViewRecyclingForScrollView() override {
    return false;
  }

  bool enableViewRecyclingForText() override {
    return true;
  }

  bool enableViewRecyclingForView() override {
    return true;
  }

  bool enableVirtualViewContainerStateExperimental() override {
    return false;
  }

  bool fixBorderlessRippleAndroid() override {
    return false;
  }

  bool fixMappingOfEventPrioritiesBetweenFabricAndReact() override {
    return false;
  }

  bool fixMultilineContentJumpAndroid() override {
    return false;
  }

  bool fixProgrammaticScrollMomentumEventsIOS() override {
    return false;
  }

  bool fixTextInlineViewLineHeight() override {
    return false;
  }

  bool fixTextLayoutOnPixelDensityChange() override {
    return false;
  }

  bool fixYogaFlexBasisFitContentInMainAxis() override {
    return false;
  }

  bool fuseboxAssertSingleHostState() override {
    return true;
  }

  bool fuseboxEnabledRelease() override {
    return false;
  }

  bool fuseboxFrameRecordingEnabled() override {
    return true;
  }

  bool fuseboxScreenshotCaptureEnabled() override {
    return true;
  }

  bool fuseboxWebSocketEventsEnabled() override {
    return true;
  }

  bool keepTimersRunningWhileHostPausedAndroid() override {
    return false;
  }

  bool optimizedAnimatedPropUpdates() override {
    return false;
  }

  bool overrideBySynchronousMountPropsAtMountingAndroid() override {
    return true;
  }

  bool perfIssuesEnabled() override {
    return false;
  }

  bool perfMonitorV2Enabled() override {
    return false;
  }

  double preparedTextCacheSize() override {
    return 1000.0;
  }

  bool preventShadowTreeCommitExhaustion() override {
    return false;
  }

  bool redBoxV2Android() override {
    return false;
  }

  bool redBoxV2IOS() override {
    return false;
  }

  bool serializeModalPresentationIOS() override {
    return false;
  }

  bool shouldPressibilityUseW3CPointerEventsForHover() override {
    return false;
  }

  bool shouldTriggerResponderTransferOnScrollAndroid() override {
    return false;
  }

  bool skipActivityIdentityAssertionOnHostPause() override {
    return false;
  }

  bool skipIdenticalTextInputStateUpdatesAndroid() override {
    return false;
  }

  bool skipNativePropsForViewManagerWithDelegateAndroid() override {
    return false;
  }

  bool skipUnchangedChildrenInDifferentiator() override {
    return false;
  }

  bool skipUnhandledImageLoadEventsAndroid() override {
    return false;
  }

  bool syncAndroidClipBoundsWithOverflow() override {
    return false;
  }

  bool traceTurboModulePromiseRejectionsOnAndroid() override {
    return false;
  }

  bool updateRuntimeShadowNodeReferencesOnCommit() override {
    return false;
  }

  bool updateRuntimeShadowNodeReferencesOnCommitThread() override {
    return false;
  }

  bool useFabricInterop() override {
    return true;
  }

  bool useJavaPreparedLayoutCacheAndroid() override {
    return false;
  }

  bool useNativeViewConfigsInBridgelessMode() override {
    return false;
  }

  bool useNestedScrollViewAndroid() override {
    return false;
  }

  bool useSharedAnimatedBackend() override {
    return false;
  }

  bool useTraitHiddenOnAndroid() override {
    return false;
  }

  bool useTurboModuleInterop() override {
    return false;
  }

  bool useWindowDensityForDisplayMetricsAndroid() override {
    return false;
  }

  double viewCullingOutsetRatio() override {
    return 0.0;
  }

  bool viewTransitionEnabled() override {
    return false;
  }

  bool viewTransitionUseHardwareBitmapAndroid() override {
    return false;
  }

  double virtualViewPrerenderRatio() override {
    return 5.0;
  }
};

} // namespace facebook::react
