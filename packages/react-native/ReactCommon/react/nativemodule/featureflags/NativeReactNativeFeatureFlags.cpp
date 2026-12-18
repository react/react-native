/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @generated SignedSource<<382fd84f5b1e5b7e2a96e6a641ddafec>>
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

#include "NativeReactNativeFeatureFlags.h"
#include <react/featureflags/ReactNativeFeatureFlags.h>

#ifdef RN_DISABLE_OSS_PLUGIN_HEADER
#include "Plugins.h"
#endif

std::shared_ptr<facebook::react::TurboModule>
NativeReactNativeFeatureFlagsModuleProvider(
    std::shared_ptr<facebook::react::CallInvoker> jsInvoker) {
  return std::make_shared<facebook::react::NativeReactNativeFeatureFlags>(
      std::move(jsInvoker));
}

namespace facebook::react {

NativeReactNativeFeatureFlags::NativeReactNativeFeatureFlags(
    std::shared_ptr<CallInvoker> jsInvoker)
    : NativeReactNativeFeatureFlagsCxxSpec(std::move(jsInvoker)) {}

bool NativeReactNativeFeatureFlags::commonTestFlag(
    jsi::Runtime& /*runtime*/) {
  return ReactNativeFeatureFlags::commonTestFlag();
}

bool NativeReactNativeFeatureFlags::commonTestFlagWithoutNativeImplementation(
    jsi::Runtime& /*runtime*/) {
  // This flag is configured with `skipNativeAPI: true`.
  // TODO(T204838867): Implement support for optional methods in C++ TM codegen and remove the method definition altogether.
  return false;
}

bool NativeReactNativeFeatureFlags::cdpInteractionMetricsEnabled(
    jsi::Runtime& /*runtime*/) {
  return ReactNativeFeatureFlags::cdpInteractionMetricsEnabled();
}

bool NativeReactNativeFeatureFlags::cxxNativeAnimatedEnabled(
    jsi::Runtime& /*runtime*/) {
  return ReactNativeFeatureFlags::cxxNativeAnimatedEnabled();
}

bool NativeReactNativeFeatureFlags::deferPreparedLayoutReactTagsToMountAndroid(
    jsi::Runtime& /*runtime*/) {
  return ReactNativeFeatureFlags::deferPreparedLayoutReactTagsToMountAndroid();
}

bool NativeReactNativeFeatureFlags::deferTextInputTruncationIOS(
    jsi::Runtime& /*runtime*/) {
  return ReactNativeFeatureFlags::deferTextInputTruncationIOS();
}

bool NativeReactNativeFeatureFlags::disableEarlyViewCommandExecution(
    jsi::Runtime& /*runtime*/) {
  return ReactNativeFeatureFlags::disableEarlyViewCommandExecution();
}

bool NativeReactNativeFeatureFlags::disableIdleEventDispatchFrameCallbackRearmAndroid(
    jsi::Runtime& /*runtime*/) {
  return ReactNativeFeatureFlags::disableIdleEventDispatchFrameCallbackRearmAndroid();
}

bool NativeReactNativeFeatureFlags::disableIdleMountItemFrameCallbackRearmAndroid(
    jsi::Runtime& /*runtime*/) {
  return ReactNativeFeatureFlags::disableIdleMountItemFrameCallbackRearmAndroid();
}

bool NativeReactNativeFeatureFlags::disableMountItemReorderingAndroid(
    jsi::Runtime& /*runtime*/) {
  return ReactNativeFeatureFlags::disableMountItemReorderingAndroid();
}

bool NativeReactNativeFeatureFlags::enableAccessibilityOrder(
    jsi::Runtime& /*runtime*/) {
  return ReactNativeFeatureFlags::enableAccessibilityOrder();
}

bool NativeReactNativeFeatureFlags::enableAccumulatedUpdatesInRawPropsAndroid(
    jsi::Runtime& /*runtime*/) {
  return ReactNativeFeatureFlags::enableAccumulatedUpdatesInRawPropsAndroid();
}

bool NativeReactNativeFeatureFlags::enableAliasedTextRoleInheritance(
    jsi::Runtime& /*runtime*/) {
  return ReactNativeFeatureFlags::enableAliasedTextRoleInheritance();
}

bool NativeReactNativeFeatureFlags::enableAsyncDiskCacheCheckInMultiSourceImageAndroid(
    jsi::Runtime& /*runtime*/) {
  return ReactNativeFeatureFlags::enableAsyncDiskCacheCheckInMultiSourceImageAndroid();
}

bool NativeReactNativeFeatureFlags::enableBridgelessArchitecture(
    jsi::Runtime& /*runtime*/) {
  return ReactNativeFeatureFlags::enableBridgelessArchitecture();
}

bool NativeReactNativeFeatureFlags::enableCppPropsIteratorSetter(
    jsi::Runtime& /*runtime*/) {
  return ReactNativeFeatureFlags::enableCppPropsIteratorSetter();
}

bool NativeReactNativeFeatureFlags::enableCustomFocusSearchOnClippedElementsAndroid(
    jsi::Runtime& /*runtime*/) {
  return ReactNativeFeatureFlags::enableCustomFocusSearchOnClippedElementsAndroid();
}

bool NativeReactNativeFeatureFlags::enableDestroyShadowTreeRevisionAsync(
    jsi::Runtime& /*runtime*/) {
  return ReactNativeFeatureFlags::enableDestroyShadowTreeRevisionAsync();
}

bool NativeReactNativeFeatureFlags::enableDirectSubtreeMutations(
    jsi::Runtime& /*runtime*/) {
  return ReactNativeFeatureFlags::enableDirectSubtreeMutations();
}

bool NativeReactNativeFeatureFlags::enableDoubleMeasurementFixAndroid(
    jsi::Runtime& /*runtime*/) {
  return ReactNativeFeatureFlags::enableDoubleMeasurementFixAndroid();
}

bool NativeReactNativeFeatureFlags::enableEagerRootViewAttachment(
    jsi::Runtime& /*runtime*/) {
  return ReactNativeFeatureFlags::enableEagerRootViewAttachment();
}

bool NativeReactNativeFeatureFlags::enableExclusivePropsUpdateAndroid(
    jsi::Runtime& /*runtime*/) {
  return ReactNativeFeatureFlags::enableExclusivePropsUpdateAndroid();
}

bool NativeReactNativeFeatureFlags::enableFabricCommitBranching(
    jsi::Runtime& /*runtime*/) {
  return ReactNativeFeatureFlags::enableFabricCommitBranching();
}

bool NativeReactNativeFeatureFlags::enableFabricCommitBranchingMergeOnMainThread(
    jsi::Runtime& /*runtime*/) {
  return ReactNativeFeatureFlags::enableFabricCommitBranchingMergeOnMainThread();
}

bool NativeReactNativeFeatureFlags::enableFabricLogs(
    jsi::Runtime& /*runtime*/) {
  return ReactNativeFeatureFlags::enableFabricLogs();
}

bool NativeReactNativeFeatureFlags::enableFlexItemPercentMinMaxAgainstContainerInStrictMode(
    jsi::Runtime& /*runtime*/) {
  return ReactNativeFeatureFlags::enableFlexItemPercentMinMaxAgainstContainerInStrictMode();
}

bool NativeReactNativeFeatureFlags::enableFlexboxAutoMinSizeInStrictMode(
    jsi::Runtime& /*runtime*/) {
  return ReactNativeFeatureFlags::enableFlexboxAutoMinSizeInStrictMode();
}

bool NativeReactNativeFeatureFlags::enableFlushSync(
    jsi::Runtime& /*runtime*/) {
  return ReactNativeFeatureFlags::enableFlushSync();
}

bool NativeReactNativeFeatureFlags::enableFollowUpMountItemDispatchAndroid(
    jsi::Runtime& /*runtime*/) {
  return ReactNativeFeatureFlags::enableFollowUpMountItemDispatchAndroid();
}

bool NativeReactNativeFeatureFlags::enableIOSCompressedTextFrameAdjustment(
    jsi::Runtime& /*runtime*/) {
  return ReactNativeFeatureFlags::enableIOSCompressedTextFrameAdjustment();
}

bool NativeReactNativeFeatureFlags::enableIOSTextBaselineOffsetPerLine(
    jsi::Runtime& /*runtime*/) {
  return ReactNativeFeatureFlags::enableIOSTextBaselineOffsetPerLine();
}

bool NativeReactNativeFeatureFlags::enableIOSTextStorageWithoutNotifications(
    jsi::Runtime& /*runtime*/) {
  return ReactNativeFeatureFlags::enableIOSTextStorageWithoutNotifications();
}

bool NativeReactNativeFeatureFlags::enableIOSViewClipToPaddingBox(
    jsi::Runtime& /*runtime*/) {
  return ReactNativeFeatureFlags::enableIOSViewClipToPaddingBox();
}

bool NativeReactNativeFeatureFlags::enableImagePrefetchingAndroid(
    jsi::Runtime& /*runtime*/) {
  return ReactNativeFeatureFlags::enableImagePrefetchingAndroid();
}

bool NativeReactNativeFeatureFlags::enableImagePrepareForDisplayIOS(
    jsi::Runtime& /*runtime*/) {
  return ReactNativeFeatureFlags::enableImagePrepareForDisplayIOS();
}

bool NativeReactNativeFeatureFlags::enableImageTransparentTintColor(
    jsi::Runtime& /*runtime*/) {
  return ReactNativeFeatureFlags::enableImageTransparentTintColor();
}

bool NativeReactNativeFeatureFlags::enableImmediateUpdateModeForContentOffsetChanges(
    jsi::Runtime& /*runtime*/) {
  return ReactNativeFeatureFlags::enableImmediateUpdateModeForContentOffsetChanges();
}

bool NativeReactNativeFeatureFlags::enableImmediateUpdateModeForScrollContentView(
    jsi::Runtime& /*runtime*/) {
  return ReactNativeFeatureFlags::enableImmediateUpdateModeForScrollContentView();
}

bool NativeReactNativeFeatureFlags::enableImperativeEvents(
    jsi::Runtime& /*runtime*/) {
  return ReactNativeFeatureFlags::enableImperativeEvents();
}

bool NativeReactNativeFeatureFlags::enableImperativeFocus(
    jsi::Runtime& /*runtime*/) {
  return ReactNativeFeatureFlags::enableImperativeFocus();
}

bool NativeReactNativeFeatureFlags::enableInteractableResponderViews(
    jsi::Runtime& /*runtime*/) {
  return ReactNativeFeatureFlags::enableInteractableResponderViews();
}

bool NativeReactNativeFeatureFlags::enableInteractiveInlineButtons(
    jsi::Runtime& /*runtime*/) {
  return ReactNativeFeatureFlags::enableInteractiveInlineButtons();
}

bool NativeReactNativeFeatureFlags::enableInteropViewManagerClassLookUpOptimizationIOS(
    jsi::Runtime& /*runtime*/) {
  return ReactNativeFeatureFlags::enableInteropViewManagerClassLookUpOptimizationIOS();
}

bool NativeReactNativeFeatureFlags::enableIntersectionObserverByDefault(
    jsi::Runtime& /*runtime*/) {
  return ReactNativeFeatureFlags::enableIntersectionObserverByDefault();
}

bool NativeReactNativeFeatureFlags::enableKeyEvents(
    jsi::Runtime& /*runtime*/) {
  return ReactNativeFeatureFlags::enableKeyEvents();
}

bool NativeReactNativeFeatureFlags::enableLayoutAnimationsOnAndroid(
    jsi::Runtime& /*runtime*/) {
  return ReactNativeFeatureFlags::enableLayoutAnimationsOnAndroid();
}

bool NativeReactNativeFeatureFlags::enableLayoutAnimationsOnIOS(
    jsi::Runtime& /*runtime*/) {
  return ReactNativeFeatureFlags::enableLayoutAnimationsOnIOS();
}

bool NativeReactNativeFeatureFlags::enableModuleArgumentNSNullConversionIOS(
    jsi::Runtime& /*runtime*/) {
  return ReactNativeFeatureFlags::enableModuleArgumentNSNullConversionIOS();
}

bool NativeReactNativeFeatureFlags::enableMountingCoordinatorPullModelAndroid(
    jsi::Runtime& /*runtime*/) {
  return ReactNativeFeatureFlags::enableMountingCoordinatorPullModelAndroid();
}

bool NativeReactNativeFeatureFlags::enableMutationObserverByDefault(
    jsi::Runtime& /*runtime*/) {
  return ReactNativeFeatureFlags::enableMutationObserverByDefault();
}

bool NativeReactNativeFeatureFlags::enableNativeCSSParsing(
    jsi::Runtime& /*runtime*/) {
  return ReactNativeFeatureFlags::enableNativeCSSParsing();
}

bool NativeReactNativeFeatureFlags::enablePercentHeightAgainstDefiniteOwnerInStrictMode(
    jsi::Runtime& /*runtime*/) {
  return ReactNativeFeatureFlags::enablePercentHeightAgainstDefiniteOwnerInStrictMode();
}

bool NativeReactNativeFeatureFlags::enablePreallocatedPropsDiffOnInsertAndroid(
    jsi::Runtime& /*runtime*/) {
  return ReactNativeFeatureFlags::enablePreallocatedPropsDiffOnInsertAndroid();
}

bool NativeReactNativeFeatureFlags::enablePreparedTextAccessibilityCharacterLocations(
    jsi::Runtime& /*runtime*/) {
  return ReactNativeFeatureFlags::enablePreparedTextAccessibilityCharacterLocations();
}

bool NativeReactNativeFeatureFlags::enablePreparedTextLayout(
    jsi::Runtime& /*runtime*/) {
  return ReactNativeFeatureFlags::enablePreparedTextLayout();
}

bool NativeReactNativeFeatureFlags::enablePropsUpdateReconciliationAndroid(
    jsi::Runtime& /*runtime*/) {
  return ReactNativeFeatureFlags::enablePropsUpdateReconciliationAndroid();
}

bool NativeReactNativeFeatureFlags::enableResizeObserverByDefault(
    jsi::Runtime& /*runtime*/) {
  return ReactNativeFeatureFlags::enableResizeObserverByDefault();
}

bool NativeReactNativeFeatureFlags::enableSwiftUIBasedFilters(
    jsi::Runtime& /*runtime*/) {
  return ReactNativeFeatureFlags::enableSwiftUIBasedFilters();
}

bool NativeReactNativeFeatureFlags::enableViewCulling(
    jsi::Runtime& /*runtime*/) {
  return ReactNativeFeatureFlags::enableViewCulling();
}

bool NativeReactNativeFeatureFlags::enableViewRecycling(
    jsi::Runtime& /*runtime*/) {
  return ReactNativeFeatureFlags::enableViewRecycling();
}

bool NativeReactNativeFeatureFlags::enableViewRecyclingForImage(
    jsi::Runtime& /*runtime*/) {
  return ReactNativeFeatureFlags::enableViewRecyclingForImage();
}

bool NativeReactNativeFeatureFlags::enableViewRecyclingForScrollView(
    jsi::Runtime& /*runtime*/) {
  return ReactNativeFeatureFlags::enableViewRecyclingForScrollView();
}

bool NativeReactNativeFeatureFlags::enableViewRecyclingForText(
    jsi::Runtime& /*runtime*/) {
  return ReactNativeFeatureFlags::enableViewRecyclingForText();
}

bool NativeReactNativeFeatureFlags::enableViewRecyclingForView(
    jsi::Runtime& /*runtime*/) {
  return ReactNativeFeatureFlags::enableViewRecyclingForView();
}

bool NativeReactNativeFeatureFlags::enableVirtualViewContainerStateExperimental(
    jsi::Runtime& /*runtime*/) {
  return ReactNativeFeatureFlags::enableVirtualViewContainerStateExperimental();
}

bool NativeReactNativeFeatureFlags::fixBorderlessRippleAndroid(
    jsi::Runtime& /*runtime*/) {
  return ReactNativeFeatureFlags::fixBorderlessRippleAndroid();
}

bool NativeReactNativeFeatureFlags::fixMappingOfEventPrioritiesBetweenFabricAndReact(
    jsi::Runtime& /*runtime*/) {
  return ReactNativeFeatureFlags::fixMappingOfEventPrioritiesBetweenFabricAndReact();
}

bool NativeReactNativeFeatureFlags::fixMultilineContentJumpAndroid(
    jsi::Runtime& /*runtime*/) {
  return ReactNativeFeatureFlags::fixMultilineContentJumpAndroid();
}

bool NativeReactNativeFeatureFlags::fixProgrammaticScrollMomentumEventsIOS(
    jsi::Runtime& /*runtime*/) {
  return ReactNativeFeatureFlags::fixProgrammaticScrollMomentumEventsIOS();
}

bool NativeReactNativeFeatureFlags::fixTextInlineViewLineHeight(
    jsi::Runtime& /*runtime*/) {
  return ReactNativeFeatureFlags::fixTextInlineViewLineHeight();
}

bool NativeReactNativeFeatureFlags::fixTextLayoutOnPixelDensityChange(
    jsi::Runtime& /*runtime*/) {
  return ReactNativeFeatureFlags::fixTextLayoutOnPixelDensityChange();
}

bool NativeReactNativeFeatureFlags::fixYogaFlexBasisFitContentInMainAxis(
    jsi::Runtime& /*runtime*/) {
  return ReactNativeFeatureFlags::fixYogaFlexBasisFitContentInMainAxis();
}

bool NativeReactNativeFeatureFlags::fuseboxAssertSingleHostState(
    jsi::Runtime& /*runtime*/) {
  return ReactNativeFeatureFlags::fuseboxAssertSingleHostState();
}

bool NativeReactNativeFeatureFlags::fuseboxEnabledRelease(
    jsi::Runtime& /*runtime*/) {
  return ReactNativeFeatureFlags::fuseboxEnabledRelease();
}

bool NativeReactNativeFeatureFlags::fuseboxFrameRecordingEnabled(
    jsi::Runtime& /*runtime*/) {
  return ReactNativeFeatureFlags::fuseboxFrameRecordingEnabled();
}

bool NativeReactNativeFeatureFlags::fuseboxScreenshotCaptureEnabled(
    jsi::Runtime& /*runtime*/) {
  return ReactNativeFeatureFlags::fuseboxScreenshotCaptureEnabled();
}

bool NativeReactNativeFeatureFlags::fuseboxWebSocketEventsEnabled(
    jsi::Runtime& /*runtime*/) {
  return ReactNativeFeatureFlags::fuseboxWebSocketEventsEnabled();
}

bool NativeReactNativeFeatureFlags::keepTimersRunningWhileHostPausedAndroid(
    jsi::Runtime& /*runtime*/) {
  return ReactNativeFeatureFlags::keepTimersRunningWhileHostPausedAndroid();
}

bool NativeReactNativeFeatureFlags::optimizedAnimatedPropUpdates(
    jsi::Runtime& /*runtime*/) {
  return ReactNativeFeatureFlags::optimizedAnimatedPropUpdates();
}

bool NativeReactNativeFeatureFlags::overrideBySynchronousMountPropsAtMountingAndroid(
    jsi::Runtime& /*runtime*/) {
  return ReactNativeFeatureFlags::overrideBySynchronousMountPropsAtMountingAndroid();
}

bool NativeReactNativeFeatureFlags::perfIssuesEnabled(
    jsi::Runtime& /*runtime*/) {
  return ReactNativeFeatureFlags::perfIssuesEnabled();
}

bool NativeReactNativeFeatureFlags::perfMonitorV2Enabled(
    jsi::Runtime& /*runtime*/) {
  return ReactNativeFeatureFlags::perfMonitorV2Enabled();
}

double NativeReactNativeFeatureFlags::preparedTextCacheSize(
    jsi::Runtime& /*runtime*/) {
  return ReactNativeFeatureFlags::preparedTextCacheSize();
}

bool NativeReactNativeFeatureFlags::preventShadowTreeCommitExhaustion(
    jsi::Runtime& /*runtime*/) {
  return ReactNativeFeatureFlags::preventShadowTreeCommitExhaustion();
}

bool NativeReactNativeFeatureFlags::redBoxV2Android(
    jsi::Runtime& /*runtime*/) {
  return ReactNativeFeatureFlags::redBoxV2Android();
}

bool NativeReactNativeFeatureFlags::redBoxV2IOS(
    jsi::Runtime& /*runtime*/) {
  return ReactNativeFeatureFlags::redBoxV2IOS();
}

bool NativeReactNativeFeatureFlags::shouldPressibilityUseW3CPointerEventsForHover(
    jsi::Runtime& /*runtime*/) {
  return ReactNativeFeatureFlags::shouldPressibilityUseW3CPointerEventsForHover();
}

bool NativeReactNativeFeatureFlags::shouldTriggerResponderTransferOnScrollAndroid(
    jsi::Runtime& /*runtime*/) {
  return ReactNativeFeatureFlags::shouldTriggerResponderTransferOnScrollAndroid();
}

bool NativeReactNativeFeatureFlags::skipActivityIdentityAssertionOnHostPause(
    jsi::Runtime& /*runtime*/) {
  return ReactNativeFeatureFlags::skipActivityIdentityAssertionOnHostPause();
}

bool NativeReactNativeFeatureFlags::skipNativePropsForViewManagerWithDelegateAndroid(
    jsi::Runtime& /*runtime*/) {
  return ReactNativeFeatureFlags::skipNativePropsForViewManagerWithDelegateAndroid();
}

bool NativeReactNativeFeatureFlags::skipUnchangedChildrenInDifferentiator(
    jsi::Runtime& /*runtime*/) {
  return ReactNativeFeatureFlags::skipUnchangedChildrenInDifferentiator();
}

bool NativeReactNativeFeatureFlags::skipUnhandledImageLoadEventsAndroid(
    jsi::Runtime& /*runtime*/) {
  return ReactNativeFeatureFlags::skipUnhandledImageLoadEventsAndroid();
}

bool NativeReactNativeFeatureFlags::syncAndroidClipBoundsWithOverflow(
    jsi::Runtime& /*runtime*/) {
  return ReactNativeFeatureFlags::syncAndroidClipBoundsWithOverflow();
}

bool NativeReactNativeFeatureFlags::traceTurboModulePromiseRejectionsOnAndroid(
    jsi::Runtime& /*runtime*/) {
  return ReactNativeFeatureFlags::traceTurboModulePromiseRejectionsOnAndroid();
}

bool NativeReactNativeFeatureFlags::updateRuntimeShadowNodeReferencesOnCommit(
    jsi::Runtime& /*runtime*/) {
  return ReactNativeFeatureFlags::updateRuntimeShadowNodeReferencesOnCommit();
}

bool NativeReactNativeFeatureFlags::updateRuntimeShadowNodeReferencesOnCommitThread(
    jsi::Runtime& /*runtime*/) {
  return ReactNativeFeatureFlags::updateRuntimeShadowNodeReferencesOnCommitThread();
}

bool NativeReactNativeFeatureFlags::useFabricInterop(
    jsi::Runtime& /*runtime*/) {
  return ReactNativeFeatureFlags::useFabricInterop();
}

bool NativeReactNativeFeatureFlags::useJavaPreparedLayoutCacheAndroid(
    jsi::Runtime& /*runtime*/) {
  return ReactNativeFeatureFlags::useJavaPreparedLayoutCacheAndroid();
}

bool NativeReactNativeFeatureFlags::useNativeViewConfigsInBridgelessMode(
    jsi::Runtime& /*runtime*/) {
  return ReactNativeFeatureFlags::useNativeViewConfigsInBridgelessMode();
}

bool NativeReactNativeFeatureFlags::useNestedScrollViewAndroid(
    jsi::Runtime& /*runtime*/) {
  return ReactNativeFeatureFlags::useNestedScrollViewAndroid();
}

bool NativeReactNativeFeatureFlags::useSharedAnimatedBackend(
    jsi::Runtime& /*runtime*/) {
  return ReactNativeFeatureFlags::useSharedAnimatedBackend();
}

bool NativeReactNativeFeatureFlags::useTraitHiddenOnAndroid(
    jsi::Runtime& /*runtime*/) {
  return ReactNativeFeatureFlags::useTraitHiddenOnAndroid();
}

bool NativeReactNativeFeatureFlags::useTurboModuleInterop(
    jsi::Runtime& /*runtime*/) {
  return ReactNativeFeatureFlags::useTurboModuleInterop();
}

bool NativeReactNativeFeatureFlags::useWindowDensityForDisplayMetricsAndroid(
    jsi::Runtime& /*runtime*/) {
  return ReactNativeFeatureFlags::useWindowDensityForDisplayMetricsAndroid();
}

double NativeReactNativeFeatureFlags::viewCullingOutsetRatio(
    jsi::Runtime& /*runtime*/) {
  return ReactNativeFeatureFlags::viewCullingOutsetRatio();
}

bool NativeReactNativeFeatureFlags::viewTransitionEnabled(
    jsi::Runtime& /*runtime*/) {
  return ReactNativeFeatureFlags::viewTransitionEnabled();
}

bool NativeReactNativeFeatureFlags::viewTransitionUseHardwareBitmapAndroid(
    jsi::Runtime& /*runtime*/) {
  return ReactNativeFeatureFlags::viewTransitionUseHardwareBitmapAndroid();
}

double NativeReactNativeFeatureFlags::virtualViewPrerenderRatio(
    jsi::Runtime& /*runtime*/) {
  return ReactNativeFeatureFlags::virtualViewPrerenderRatio();
}

jsi::Object NativeReactNativeFeatureFlags::jsOnlyFlagOverrides(
    jsi::Runtime& runtime) {
  auto overrides = ReactNativeFeatureFlags::jsOnlyFlagOverrides();
  jsi::Object result(runtime);
  if (overrides.jsOnlyTestFlag.has_value()) {
    result.setProperty(
        runtime, "jsOnlyTestFlag", bridging::toJs(runtime, *overrides.jsOnlyTestFlag));
  }
  if (overrides.animatedDeferStartOfTimingAnimations.has_value()) {
    result.setProperty(
        runtime, "animatedDeferStartOfTimingAnimations", bridging::toJs(runtime, *overrides.animatedDeferStartOfTimingAnimations));
  }
  if (overrides.animatedForceNativeDriver.has_value()) {
    result.setProperty(
        runtime, "animatedForceNativeDriver", bridging::toJs(runtime, *overrides.animatedForceNativeDriver));
  }
  if (overrides.animatedKeepListenersOnDetach.has_value()) {
    result.setProperty(
        runtime, "animatedKeepListenersOnDetach", bridging::toJs(runtime, *overrides.animatedKeepListenersOnDetach));
  }
  if (overrides.animatedShouldSyncValueBeforeStartCallback.has_value()) {
    result.setProperty(
        runtime, "animatedShouldSyncValueBeforeStartCallback", bridging::toJs(runtime, *overrides.animatedShouldSyncValueBeforeStartCallback));
  }
  if (overrides.deferFlatListFocusChangeRenderUpdate.has_value()) {
    result.setProperty(
        runtime, "deferFlatListFocusChangeRenderUpdate", bridging::toJs(runtime, *overrides.deferFlatListFocusChangeRenderUpdate));
  }
  if (overrides.delayPressInInScrollView.has_value()) {
    result.setProperty(
        runtime, "delayPressInInScrollView", bridging::toJs(runtime, *overrides.delayPressInInScrollView));
  }
  if (overrides.enableStableFabricTextIdentity.has_value()) {
    result.setProperty(
        runtime, "enableStableFabricTextIdentity", bridging::toJs(runtime, *overrides.enableStableFabricTextIdentity));
  }
  if (overrides.externalElementInspectionEnabled.has_value()) {
    result.setProperty(
        runtime, "externalElementInspectionEnabled", bridging::toJs(runtime, *overrides.externalElementInspectionEnabled));
  }
  if (overrides.fixCrossOrientationNestedListViewability.has_value()) {
    result.setProperty(
        runtime, "fixCrossOrientationNestedListViewability", bridging::toJs(runtime, *overrides.fixCrossOrientationNestedListViewability));
  }
  if (overrides.fixVirtualizeListCollapseWindowSize.has_value()) {
    result.setProperty(
        runtime, "fixVirtualizeListCollapseWindowSize", bridging::toJs(runtime, *overrides.fixVirtualizeListCollapseWindowSize));
  }
  if (overrides.isLayoutAnimationEnabled.has_value()) {
    result.setProperty(
        runtime, "isLayoutAnimationEnabled", bridging::toJs(runtime, *overrides.isLayoutAnimationEnabled));
  }
  if (overrides.shouldUseAnimatedObjectForTransform.has_value()) {
    result.setProperty(
        runtime, "shouldUseAnimatedObjectForTransform", bridging::toJs(runtime, *overrides.shouldUseAnimatedObjectForTransform));
  }
  if (overrides.shouldUseRemoveClippedSubviewsAsDefaultOnIOS.has_value()) {
    result.setProperty(
        runtime, "shouldUseRemoveClippedSubviewsAsDefaultOnIOS", bridging::toJs(runtime, *overrides.shouldUseRemoveClippedSubviewsAsDefaultOnIOS));
  }
  if (overrides.shouldUseSetNativePropsInFabric.has_value()) {
    result.setProperty(
        runtime, "shouldUseSetNativePropsInFabric", bridging::toJs(runtime, *overrides.shouldUseSetNativePropsInFabric));
  }
  return result;
}

} // namespace facebook::react
