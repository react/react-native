/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @generated SignedSource<<e70541898ed034a19ed5ef250e74a8ea>>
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
#include <array>
#include <atomic>
#include <memory>
#include <optional>
#include <string>

namespace facebook::react {

class ReactNativeFeatureFlagsAccessor {
 public:
  ReactNativeFeatureFlagsAccessor();

  bool commonTestFlag();
  bool cdpInteractionMetricsEnabled();
  bool deferModalDialogShowAndroid();
  bool deferPreparedLayoutReactTagsToMountAndroid();
  bool deferTextInputTruncationIOS();
  bool disableEarlyViewCommandExecution();
  bool disableIdleEventDispatchFrameCallbackRearmAndroid();
  bool disableIdleMountItemFrameCallbackRearmAndroid();
  bool disableMountItemReorderingAndroid();
  bool enableAccessibilityOrder();
  bool enableAccumulatedUpdatesInRawPropsAndroid();
  bool enableAliasedTextRoleInheritance();
  bool enableAnimatedTransformsInLayoutQueries();
  bool enableAsyncDiskCacheCheckInMultiSourceImageAndroid();
  bool enableBridgelessArchitecture();
  bool enableCppPropsIteratorSetter();
  bool enableCustomFocusSearchOnClippedElementsAndroid();
  bool enableDestroyShadowTreeRevisionAsync();
  bool enableDirectSubtreeMutations();
  bool enableDoubleMeasurementFixAndroid();
  bool enableEagerRootViewAttachment();
  bool enableExclusivePropsUpdateAndroid();
  bool enableFabricCommitBranching();
  bool enableFabricCommitBranchingMergeOnMainThread();
  bool enableFabricLogs();
  bool enableFlexItemPercentMinMaxAgainstContainerInStrictMode();
  bool enableFlexboxAutoMinSizeInStrictMode();
  bool enableFlushSync();
  bool enableFollowUpMountItemDispatchAndroid();
  bool enableIOSCompressedTextFrameAdjustment();
  bool enableIOSTextBaselineOffsetPerLine();
  bool enableIOSTextStorageWithoutNotifications();
  bool enableIOSViewClipToPaddingBox();
  bool enableIOSViewNativeUniformBorder();
  bool enableIdleTimerStopAndroid();
  bool enableImagePrefetchingAndroid();
  bool enableImagePrepareForDisplayIOS();
  bool enableImageTransparentTintColor();
  bool enableImmediateUpdateModeForContentOffsetChanges();
  bool enableImmediateUpdateModeForScrollContentView();
  bool enableImperativeEvents();
  bool enableImperativeFocus();
  bool enableInteractableResponderViews();
  bool enableInteractiveInlineButtons();
  bool enableInteropViewManagerClassLookUpOptimizationIOS();
  bool enableIntersectionObserverByDefault();
  bool enableKeyEvents();
  bool enableLayoutAnimationsOnAndroid();
  bool enableLayoutAnimationsOnIOS();
  bool enableModuleArgumentNSNullConversionIOS();
  bool enableMountingCoordinatorPullModelAndroid();
  bool enableMutationObserverByDefault();
  bool enableNativeCSSParsing();
  bool enableNetworkImageResizingAndroid();
  bool enablePercentHeightAgainstDefiniteOwnerInStrictMode();
  bool enablePreallocatedPropsDiffOnInsertAndroid();
  bool enablePreparedTextAccessibilityCharacterLocations();
  bool enablePreparedTextLayout();
  bool enablePropsUpdateReconciliationAndroid();
  bool enableResizeObserverByDefault();
  bool enableSwiftUIBasedFilters();
  bool enableTimerSleepAndroid();
  bool enableViewCulling();
  bool enableViewRecycling();
  bool enableViewRecyclingForImage();
  bool enableViewRecyclingForScrollView();
  bool enableViewRecyclingForText();
  bool enableViewRecyclingForView();
  bool enableVirtualViewContainerStateExperimental();
  bool fixBorderlessRippleAndroid();
  bool fixMappingOfEventPrioritiesBetweenFabricAndReact();
  bool fixMultilineContentJumpAndroid();
  bool fixProgrammaticScrollMomentumEventsIOS();
  bool fixTextInlineViewLineHeight();
  bool fixTextLayoutOnPixelDensityChange();
  bool fixYogaFlexBasisFitContentInMainAxis();
  bool fuseboxAssertSingleHostState();
  bool fuseboxEnabledRelease();
  bool fuseboxFrameRecordingEnabled();
  bool fuseboxScreenshotCaptureEnabled();
  bool fuseboxWebSocketEventsEnabled();
  bool keepTimersRunningWhileHostPausedAndroid();
  bool optimizedAnimatedPropUpdates();
  bool overrideBySynchronousMountPropsAtMountingAndroid();
  bool perfIssuesEnabled();
  bool perfMonitorV2Enabled();
  double preparedTextCacheSize();
  bool preventShadowTreeCommitExhaustion();
  bool redBoxV2Android();
  bool redBoxV2IOS();
  bool serializeModalPresentationIOS();
  bool shouldPressibilityUseW3CPointerEventsForHover();
  bool shouldTriggerResponderTransferOnScrollAndroid();
  bool skipActivityIdentityAssertionOnHostPause();
  bool skipIdenticalTextInputStateUpdatesAndroid();
  bool skipNativePropsForViewManagerWithDelegateAndroid();
  bool skipUnchangedChildrenInDifferentiator();
  bool skipUnhandledImageLoadEventsAndroid();
  bool syncAndroidClipBoundsWithOverflow();
  bool traceTurboModulePromiseRejectionsOnAndroid();
  bool updateRuntimeShadowNodeReferencesOnCommit();
  bool updateRuntimeShadowNodeReferencesOnCommitThread();
  bool useFabricInterop();
  bool useJavaPreparedLayoutCacheAndroid();
  bool useNativeViewConfigsInBridgelessMode();
  bool useNestedScrollViewAndroid();
  bool useSharedAnimatedBackend();
  bool useTraitHiddenOnAndroid();
  bool useTurboModuleInterop();
  bool useWindowDensityForDisplayMetricsAndroid();
  double viewCullingOutsetRatio();
  bool viewTransitionEnabled();
  bool viewTransitionUseHardwareBitmapAndroid();
  double virtualViewPrerenderRatio();

  void override(std::unique_ptr<ReactNativeFeatureFlagsProvider> provider);
  std::optional<std::string> getAccessedFeatureFlagNames() const;

 private:
  void markFlagAsAccessed(int position, const char* flagName);
  void ensureFlagsNotAccessed();

  std::unique_ptr<ReactNativeFeatureFlagsProvider> currentProvider_;
  bool wasOverridden_;

  std::array<std::atomic<const char*>, 114> accessedFeatureFlags_;

  std::atomic<std::optional<bool>> commonTestFlag_;
  std::atomic<std::optional<bool>> cdpInteractionMetricsEnabled_;
  std::atomic<std::optional<bool>> deferModalDialogShowAndroid_;
  std::atomic<std::optional<bool>> deferPreparedLayoutReactTagsToMountAndroid_;
  std::atomic<std::optional<bool>> deferTextInputTruncationIOS_;
  std::atomic<std::optional<bool>> disableEarlyViewCommandExecution_;
  std::atomic<std::optional<bool>> disableIdleEventDispatchFrameCallbackRearmAndroid_;
  std::atomic<std::optional<bool>> disableIdleMountItemFrameCallbackRearmAndroid_;
  std::atomic<std::optional<bool>> disableMountItemReorderingAndroid_;
  std::atomic<std::optional<bool>> enableAccessibilityOrder_;
  std::atomic<std::optional<bool>> enableAccumulatedUpdatesInRawPropsAndroid_;
  std::atomic<std::optional<bool>> enableAliasedTextRoleInheritance_;
  std::atomic<std::optional<bool>> enableAnimatedTransformsInLayoutQueries_;
  std::atomic<std::optional<bool>> enableAsyncDiskCacheCheckInMultiSourceImageAndroid_;
  std::atomic<std::optional<bool>> enableBridgelessArchitecture_;
  std::atomic<std::optional<bool>> enableCppPropsIteratorSetter_;
  std::atomic<std::optional<bool>> enableCustomFocusSearchOnClippedElementsAndroid_;
  std::atomic<std::optional<bool>> enableDestroyShadowTreeRevisionAsync_;
  std::atomic<std::optional<bool>> enableDirectSubtreeMutations_;
  std::atomic<std::optional<bool>> enableDoubleMeasurementFixAndroid_;
  std::atomic<std::optional<bool>> enableEagerRootViewAttachment_;
  std::atomic<std::optional<bool>> enableExclusivePropsUpdateAndroid_;
  std::atomic<std::optional<bool>> enableFabricCommitBranching_;
  std::atomic<std::optional<bool>> enableFabricCommitBranchingMergeOnMainThread_;
  std::atomic<std::optional<bool>> enableFabricLogs_;
  std::atomic<std::optional<bool>> enableFlexItemPercentMinMaxAgainstContainerInStrictMode_;
  std::atomic<std::optional<bool>> enableFlexboxAutoMinSizeInStrictMode_;
  std::atomic<std::optional<bool>> enableFlushSync_;
  std::atomic<std::optional<bool>> enableFollowUpMountItemDispatchAndroid_;
  std::atomic<std::optional<bool>> enableIOSCompressedTextFrameAdjustment_;
  std::atomic<std::optional<bool>> enableIOSTextBaselineOffsetPerLine_;
  std::atomic<std::optional<bool>> enableIOSTextStorageWithoutNotifications_;
  std::atomic<std::optional<bool>> enableIOSViewClipToPaddingBox_;
  std::atomic<std::optional<bool>> enableIOSViewNativeUniformBorder_;
  std::atomic<std::optional<bool>> enableIdleTimerStopAndroid_;
  std::atomic<std::optional<bool>> enableImagePrefetchingAndroid_;
  std::atomic<std::optional<bool>> enableImagePrepareForDisplayIOS_;
  std::atomic<std::optional<bool>> enableImageTransparentTintColor_;
  std::atomic<std::optional<bool>> enableImmediateUpdateModeForContentOffsetChanges_;
  std::atomic<std::optional<bool>> enableImmediateUpdateModeForScrollContentView_;
  std::atomic<std::optional<bool>> enableImperativeEvents_;
  std::atomic<std::optional<bool>> enableImperativeFocus_;
  std::atomic<std::optional<bool>> enableInteractableResponderViews_;
  std::atomic<std::optional<bool>> enableInteractiveInlineButtons_;
  std::atomic<std::optional<bool>> enableInteropViewManagerClassLookUpOptimizationIOS_;
  std::atomic<std::optional<bool>> enableIntersectionObserverByDefault_;
  std::atomic<std::optional<bool>> enableKeyEvents_;
  std::atomic<std::optional<bool>> enableLayoutAnimationsOnAndroid_;
  std::atomic<std::optional<bool>> enableLayoutAnimationsOnIOS_;
  std::atomic<std::optional<bool>> enableModuleArgumentNSNullConversionIOS_;
  std::atomic<std::optional<bool>> enableMountingCoordinatorPullModelAndroid_;
  std::atomic<std::optional<bool>> enableMutationObserverByDefault_;
  std::atomic<std::optional<bool>> enableNativeCSSParsing_;
  std::atomic<std::optional<bool>> enableNetworkImageResizingAndroid_;
  std::atomic<std::optional<bool>> enablePercentHeightAgainstDefiniteOwnerInStrictMode_;
  std::atomic<std::optional<bool>> enablePreallocatedPropsDiffOnInsertAndroid_;
  std::atomic<std::optional<bool>> enablePreparedTextAccessibilityCharacterLocations_;
  std::atomic<std::optional<bool>> enablePreparedTextLayout_;
  std::atomic<std::optional<bool>> enablePropsUpdateReconciliationAndroid_;
  std::atomic<std::optional<bool>> enableResizeObserverByDefault_;
  std::atomic<std::optional<bool>> enableSwiftUIBasedFilters_;
  std::atomic<std::optional<bool>> enableTimerSleepAndroid_;
  std::atomic<std::optional<bool>> enableViewCulling_;
  std::atomic<std::optional<bool>> enableViewRecycling_;
  std::atomic<std::optional<bool>> enableViewRecyclingForImage_;
  std::atomic<std::optional<bool>> enableViewRecyclingForScrollView_;
  std::atomic<std::optional<bool>> enableViewRecyclingForText_;
  std::atomic<std::optional<bool>> enableViewRecyclingForView_;
  std::atomic<std::optional<bool>> enableVirtualViewContainerStateExperimental_;
  std::atomic<std::optional<bool>> fixBorderlessRippleAndroid_;
  std::atomic<std::optional<bool>> fixMappingOfEventPrioritiesBetweenFabricAndReact_;
  std::atomic<std::optional<bool>> fixMultilineContentJumpAndroid_;
  std::atomic<std::optional<bool>> fixProgrammaticScrollMomentumEventsIOS_;
  std::atomic<std::optional<bool>> fixTextInlineViewLineHeight_;
  std::atomic<std::optional<bool>> fixTextLayoutOnPixelDensityChange_;
  std::atomic<std::optional<bool>> fixYogaFlexBasisFitContentInMainAxis_;
  std::atomic<std::optional<bool>> fuseboxAssertSingleHostState_;
  std::atomic<std::optional<bool>> fuseboxEnabledRelease_;
  std::atomic<std::optional<bool>> fuseboxFrameRecordingEnabled_;
  std::atomic<std::optional<bool>> fuseboxScreenshotCaptureEnabled_;
  std::atomic<std::optional<bool>> fuseboxWebSocketEventsEnabled_;
  std::atomic<std::optional<bool>> keepTimersRunningWhileHostPausedAndroid_;
  std::atomic<std::optional<bool>> optimizedAnimatedPropUpdates_;
  std::atomic<std::optional<bool>> overrideBySynchronousMountPropsAtMountingAndroid_;
  std::atomic<std::optional<bool>> perfIssuesEnabled_;
  std::atomic<std::optional<bool>> perfMonitorV2Enabled_;
  std::atomic<std::optional<double>> preparedTextCacheSize_;
  std::atomic<std::optional<bool>> preventShadowTreeCommitExhaustion_;
  std::atomic<std::optional<bool>> redBoxV2Android_;
  std::atomic<std::optional<bool>> redBoxV2IOS_;
  std::atomic<std::optional<bool>> serializeModalPresentationIOS_;
  std::atomic<std::optional<bool>> shouldPressibilityUseW3CPointerEventsForHover_;
  std::atomic<std::optional<bool>> shouldTriggerResponderTransferOnScrollAndroid_;
  std::atomic<std::optional<bool>> skipActivityIdentityAssertionOnHostPause_;
  std::atomic<std::optional<bool>> skipIdenticalTextInputStateUpdatesAndroid_;
  std::atomic<std::optional<bool>> skipNativePropsForViewManagerWithDelegateAndroid_;
  std::atomic<std::optional<bool>> skipUnchangedChildrenInDifferentiator_;
  std::atomic<std::optional<bool>> skipUnhandledImageLoadEventsAndroid_;
  std::atomic<std::optional<bool>> syncAndroidClipBoundsWithOverflow_;
  std::atomic<std::optional<bool>> traceTurboModulePromiseRejectionsOnAndroid_;
  std::atomic<std::optional<bool>> updateRuntimeShadowNodeReferencesOnCommit_;
  std::atomic<std::optional<bool>> updateRuntimeShadowNodeReferencesOnCommitThread_;
  std::atomic<std::optional<bool>> useFabricInterop_;
  std::atomic<std::optional<bool>> useJavaPreparedLayoutCacheAndroid_;
  std::atomic<std::optional<bool>> useNativeViewConfigsInBridgelessMode_;
  std::atomic<std::optional<bool>> useNestedScrollViewAndroid_;
  std::atomic<std::optional<bool>> useSharedAnimatedBackend_;
  std::atomic<std::optional<bool>> useTraitHiddenOnAndroid_;
  std::atomic<std::optional<bool>> useTurboModuleInterop_;
  std::atomic<std::optional<bool>> useWindowDensityForDisplayMetricsAndroid_;
  std::atomic<std::optional<double>> viewCullingOutsetRatio_;
  std::atomic<std::optional<bool>> viewTransitionEnabled_;
  std::atomic<std::optional<bool>> viewTransitionUseHardwareBitmapAndroid_;
  std::atomic<std::optional<double>> virtualViewPrerenderRatio_;
};

} // namespace facebook::react
