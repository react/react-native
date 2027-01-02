/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @generated SignedSource<<00b255f3ee987ce549d0333e544e06ea>>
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

#include <folly/dynamic.h>
#include <react/featureflags/ReactNativeFeatureFlagsDefaults.h>

namespace facebook::react {

/**
 * This class is a ReactNativeFeatureFlags provider that takes the values for
 * feature flags from a folly::dynamic object (e.g. from a JSON object), if
 * they are defined. For the flags not defined in the object, it falls back to
 * the default values defined in ReactNativeFeatureFlagsDefaults.
 *
 * The API is strict about typing. It ignores null values from the
 * folly::dynamic object, but if the key is defined, the value must have the
 * correct type or otherwise throws an exception.
 */
class ReactNativeFeatureFlagsDynamicProvider : public ReactNativeFeatureFlagsDefaults {
 private:
  folly::dynamic values_;

 public:
  ReactNativeFeatureFlagsDynamicProvider(folly::dynamic values): values_(std::move(values)) {
    if (!values_.isObject()) {
      throw std::invalid_argument("ReactNativeFeatureFlagsDynamicProvider: values must be an object");
    }
  }

  bool commonTestFlag() override {
    auto value = values_["commonTestFlag"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return ReactNativeFeatureFlagsDefaults::commonTestFlag();
  }

  bool cdpInteractionMetricsEnabled() override {
    auto value = values_["cdpInteractionMetricsEnabled"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return ReactNativeFeatureFlagsDefaults::cdpInteractionMetricsEnabled();
  }

  bool deferModalDialogShowAndroid() override {
    auto value = values_["deferModalDialogShowAndroid"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return ReactNativeFeatureFlagsDefaults::deferModalDialogShowAndroid();
  }

  bool deferPreparedLayoutReactTagsToMountAndroid() override {
    auto value = values_["deferPreparedLayoutReactTagsToMountAndroid"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return ReactNativeFeatureFlagsDefaults::deferPreparedLayoutReactTagsToMountAndroid();
  }

  bool deferTextInputTruncationIOS() override {
    auto value = values_["deferTextInputTruncationIOS"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return ReactNativeFeatureFlagsDefaults::deferTextInputTruncationIOS();
  }

  bool disableEarlyViewCommandExecution() override {
    auto value = values_["disableEarlyViewCommandExecution"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return ReactNativeFeatureFlagsDefaults::disableEarlyViewCommandExecution();
  }

  bool disableIdleEventDispatchFrameCallbackRearmAndroid() override {
    auto value = values_["disableIdleEventDispatchFrameCallbackRearmAndroid"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return ReactNativeFeatureFlagsDefaults::disableIdleEventDispatchFrameCallbackRearmAndroid();
  }

  bool disableIdleMountItemFrameCallbackRearmAndroid() override {
    auto value = values_["disableIdleMountItemFrameCallbackRearmAndroid"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return ReactNativeFeatureFlagsDefaults::disableIdleMountItemFrameCallbackRearmAndroid();
  }

  bool disableMountItemReorderingAndroid() override {
    auto value = values_["disableMountItemReorderingAndroid"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return ReactNativeFeatureFlagsDefaults::disableMountItemReorderingAndroid();
  }

  bool enableAccessibilityOrder() override {
    auto value = values_["enableAccessibilityOrder"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return ReactNativeFeatureFlagsDefaults::enableAccessibilityOrder();
  }

  bool enableAccumulatedUpdatesInRawPropsAndroid() override {
    auto value = values_["enableAccumulatedUpdatesInRawPropsAndroid"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return ReactNativeFeatureFlagsDefaults::enableAccumulatedUpdatesInRawPropsAndroid();
  }

  bool enableAliasedTextRoleInheritance() override {
    auto value = values_["enableAliasedTextRoleInheritance"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return ReactNativeFeatureFlagsDefaults::enableAliasedTextRoleInheritance();
  }

  bool enableAnimatedTransformsInLayoutQueries() override {
    auto value = values_["enableAnimatedTransformsInLayoutQueries"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return ReactNativeFeatureFlagsDefaults::enableAnimatedTransformsInLayoutQueries();
  }

  bool enableAsyncDiskCacheCheckInMultiSourceImageAndroid() override {
    auto value = values_["enableAsyncDiskCacheCheckInMultiSourceImageAndroid"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return ReactNativeFeatureFlagsDefaults::enableAsyncDiskCacheCheckInMultiSourceImageAndroid();
  }

  bool enableBridgelessArchitecture() override {
    auto value = values_["enableBridgelessArchitecture"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return ReactNativeFeatureFlagsDefaults::enableBridgelessArchitecture();
  }

  bool enableCppPropsIteratorSetter() override {
    auto value = values_["enableCppPropsIteratorSetter"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return ReactNativeFeatureFlagsDefaults::enableCppPropsIteratorSetter();
  }

  bool enableCustomFocusSearchOnClippedElementsAndroid() override {
    auto value = values_["enableCustomFocusSearchOnClippedElementsAndroid"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return ReactNativeFeatureFlagsDefaults::enableCustomFocusSearchOnClippedElementsAndroid();
  }

  bool enableDestroyShadowTreeRevisionAsync() override {
    auto value = values_["enableDestroyShadowTreeRevisionAsync"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return ReactNativeFeatureFlagsDefaults::enableDestroyShadowTreeRevisionAsync();
  }

  bool enableDirectSubtreeMutations() override {
    auto value = values_["enableDirectSubtreeMutations"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return ReactNativeFeatureFlagsDefaults::enableDirectSubtreeMutations();
  }

  bool enableDoubleMeasurementFixAndroid() override {
    auto value = values_["enableDoubleMeasurementFixAndroid"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return ReactNativeFeatureFlagsDefaults::enableDoubleMeasurementFixAndroid();
  }

  bool enableEagerRootViewAttachment() override {
    auto value = values_["enableEagerRootViewAttachment"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return ReactNativeFeatureFlagsDefaults::enableEagerRootViewAttachment();
  }

  bool enableExclusivePropsUpdateAndroid() override {
    auto value = values_["enableExclusivePropsUpdateAndroid"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return ReactNativeFeatureFlagsDefaults::enableExclusivePropsUpdateAndroid();
  }

  bool enableFabricCommitBranching() override {
    auto value = values_["enableFabricCommitBranching"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return ReactNativeFeatureFlagsDefaults::enableFabricCommitBranching();
  }

  bool enableFabricCommitBranchingMergeOnMainThread() override {
    auto value = values_["enableFabricCommitBranchingMergeOnMainThread"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return ReactNativeFeatureFlagsDefaults::enableFabricCommitBranchingMergeOnMainThread();
  }

  bool enableFabricLogs() override {
    auto value = values_["enableFabricLogs"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return ReactNativeFeatureFlagsDefaults::enableFabricLogs();
  }

  bool enableFlexItemPercentMinMaxAgainstContainerInStrictMode() override {
    auto value = values_["enableFlexItemPercentMinMaxAgainstContainerInStrictMode"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return ReactNativeFeatureFlagsDefaults::enableFlexItemPercentMinMaxAgainstContainerInStrictMode();
  }

  bool enableFlexboxAutoMinSizeInStrictMode() override {
    auto value = values_["enableFlexboxAutoMinSizeInStrictMode"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return ReactNativeFeatureFlagsDefaults::enableFlexboxAutoMinSizeInStrictMode();
  }

  bool enableFlushSync() override {
    auto value = values_["enableFlushSync"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return ReactNativeFeatureFlagsDefaults::enableFlushSync();
  }

  bool enableFollowUpMountItemDispatchAndroid() override {
    auto value = values_["enableFollowUpMountItemDispatchAndroid"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return ReactNativeFeatureFlagsDefaults::enableFollowUpMountItemDispatchAndroid();
  }

  bool enableIOSCompressedTextFrameAdjustment() override {
    auto value = values_["enableIOSCompressedTextFrameAdjustment"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return ReactNativeFeatureFlagsDefaults::enableIOSCompressedTextFrameAdjustment();
  }

  bool enableIOSTextBaselineOffsetPerLine() override {
    auto value = values_["enableIOSTextBaselineOffsetPerLine"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return ReactNativeFeatureFlagsDefaults::enableIOSTextBaselineOffsetPerLine();
  }

  bool enableIOSTextStorageWithoutNotifications() override {
    auto value = values_["enableIOSTextStorageWithoutNotifications"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return ReactNativeFeatureFlagsDefaults::enableIOSTextStorageWithoutNotifications();
  }

  bool enableIOSViewClipToPaddingBox() override {
    auto value = values_["enableIOSViewClipToPaddingBox"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return ReactNativeFeatureFlagsDefaults::enableIOSViewClipToPaddingBox();
  }

  bool enableIOSViewNativeUniformBorder() override {
    auto value = values_["enableIOSViewNativeUniformBorder"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return ReactNativeFeatureFlagsDefaults::enableIOSViewNativeUniformBorder();
  }

  bool enableIdleTimerStopAndroid() override {
    auto value = values_["enableIdleTimerStopAndroid"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return ReactNativeFeatureFlagsDefaults::enableIdleTimerStopAndroid();
  }

  bool enableImagePrefetchingAndroid() override {
    auto value = values_["enableImagePrefetchingAndroid"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return ReactNativeFeatureFlagsDefaults::enableImagePrefetchingAndroid();
  }

  bool enableImagePrepareForDisplayIOS() override {
    auto value = values_["enableImagePrepareForDisplayIOS"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return ReactNativeFeatureFlagsDefaults::enableImagePrepareForDisplayIOS();
  }

  bool enableImageTransparentTintColor() override {
    auto value = values_["enableImageTransparentTintColor"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return ReactNativeFeatureFlagsDefaults::enableImageTransparentTintColor();
  }

  bool enableImmediateUpdateModeForContentOffsetChanges() override {
    auto value = values_["enableImmediateUpdateModeForContentOffsetChanges"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return ReactNativeFeatureFlagsDefaults::enableImmediateUpdateModeForContentOffsetChanges();
  }

  bool enableImmediateUpdateModeForScrollContentView() override {
    auto value = values_["enableImmediateUpdateModeForScrollContentView"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return ReactNativeFeatureFlagsDefaults::enableImmediateUpdateModeForScrollContentView();
  }

  bool enableImperativeEvents() override {
    auto value = values_["enableImperativeEvents"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return ReactNativeFeatureFlagsDefaults::enableImperativeEvents();
  }

  bool enableImperativeFocus() override {
    auto value = values_["enableImperativeFocus"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return ReactNativeFeatureFlagsDefaults::enableImperativeFocus();
  }

  bool enableInteractableResponderViews() override {
    auto value = values_["enableInteractableResponderViews"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return ReactNativeFeatureFlagsDefaults::enableInteractableResponderViews();
  }

  bool enableInteractiveInlineButtons() override {
    auto value = values_["enableInteractiveInlineButtons"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return ReactNativeFeatureFlagsDefaults::enableInteractiveInlineButtons();
  }

  bool enableInteropViewManagerClassLookUpOptimizationIOS() override {
    auto value = values_["enableInteropViewManagerClassLookUpOptimizationIOS"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return ReactNativeFeatureFlagsDefaults::enableInteropViewManagerClassLookUpOptimizationIOS();
  }

  bool enableIntersectionObserverByDefault() override {
    auto value = values_["enableIntersectionObserverByDefault"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return ReactNativeFeatureFlagsDefaults::enableIntersectionObserverByDefault();
  }

  bool enableKeyEvents() override {
    auto value = values_["enableKeyEvents"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return ReactNativeFeatureFlagsDefaults::enableKeyEvents();
  }

  bool enableLayoutAnimationsOnAndroid() override {
    auto value = values_["enableLayoutAnimationsOnAndroid"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return ReactNativeFeatureFlagsDefaults::enableLayoutAnimationsOnAndroid();
  }

  bool enableLayoutAnimationsOnIOS() override {
    auto value = values_["enableLayoutAnimationsOnIOS"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return ReactNativeFeatureFlagsDefaults::enableLayoutAnimationsOnIOS();
  }

  bool enableModuleArgumentNSNullConversionIOS() override {
    auto value = values_["enableModuleArgumentNSNullConversionIOS"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return ReactNativeFeatureFlagsDefaults::enableModuleArgumentNSNullConversionIOS();
  }

  bool enableMountingCoordinatorPullModelAndroid() override {
    auto value = values_["enableMountingCoordinatorPullModelAndroid"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return ReactNativeFeatureFlagsDefaults::enableMountingCoordinatorPullModelAndroid();
  }

  bool enableMutationObserverByDefault() override {
    auto value = values_["enableMutationObserverByDefault"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return ReactNativeFeatureFlagsDefaults::enableMutationObserverByDefault();
  }

  bool enableNativeCSSParsing() override {
    auto value = values_["enableNativeCSSParsing"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return ReactNativeFeatureFlagsDefaults::enableNativeCSSParsing();
  }

  bool enableNetworkImageResizingAndroid() override {
    auto value = values_["enableNetworkImageResizingAndroid"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return ReactNativeFeatureFlagsDefaults::enableNetworkImageResizingAndroid();
  }

  bool enablePercentHeightAgainstDefiniteOwnerInStrictMode() override {
    auto value = values_["enablePercentHeightAgainstDefiniteOwnerInStrictMode"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return ReactNativeFeatureFlagsDefaults::enablePercentHeightAgainstDefiniteOwnerInStrictMode();
  }

  bool enablePreallocatedPropsDiffOnInsertAndroid() override {
    auto value = values_["enablePreallocatedPropsDiffOnInsertAndroid"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return ReactNativeFeatureFlagsDefaults::enablePreallocatedPropsDiffOnInsertAndroid();
  }

  bool enablePreparedTextAccessibilityCharacterLocations() override {
    auto value = values_["enablePreparedTextAccessibilityCharacterLocations"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return ReactNativeFeatureFlagsDefaults::enablePreparedTextAccessibilityCharacterLocations();
  }

  bool enablePreparedTextLayout() override {
    auto value = values_["enablePreparedTextLayout"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return ReactNativeFeatureFlagsDefaults::enablePreparedTextLayout();
  }

  bool enablePropsUpdateReconciliationAndroid() override {
    auto value = values_["enablePropsUpdateReconciliationAndroid"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return ReactNativeFeatureFlagsDefaults::enablePropsUpdateReconciliationAndroid();
  }

  bool enableResizeObserverByDefault() override {
    auto value = values_["enableResizeObserverByDefault"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return ReactNativeFeatureFlagsDefaults::enableResizeObserverByDefault();
  }

  bool enableSwiftUIBasedFilters() override {
    auto value = values_["enableSwiftUIBasedFilters"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return ReactNativeFeatureFlagsDefaults::enableSwiftUIBasedFilters();
  }

  bool enableTimerSleepAndroid() override {
    auto value = values_["enableTimerSleepAndroid"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return ReactNativeFeatureFlagsDefaults::enableTimerSleepAndroid();
  }

  bool enableViewCulling() override {
    auto value = values_["enableViewCulling"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return ReactNativeFeatureFlagsDefaults::enableViewCulling();
  }

  bool enableViewRecycling() override {
    auto value = values_["enableViewRecycling"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return ReactNativeFeatureFlagsDefaults::enableViewRecycling();
  }

  bool enableViewRecyclingForImage() override {
    auto value = values_["enableViewRecyclingForImage"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return ReactNativeFeatureFlagsDefaults::enableViewRecyclingForImage();
  }

  bool enableViewRecyclingForScrollView() override {
    auto value = values_["enableViewRecyclingForScrollView"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return ReactNativeFeatureFlagsDefaults::enableViewRecyclingForScrollView();
  }

  bool enableViewRecyclingForText() override {
    auto value = values_["enableViewRecyclingForText"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return ReactNativeFeatureFlagsDefaults::enableViewRecyclingForText();
  }

  bool enableViewRecyclingForView() override {
    auto value = values_["enableViewRecyclingForView"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return ReactNativeFeatureFlagsDefaults::enableViewRecyclingForView();
  }

  bool enableVirtualViewContainerStateExperimental() override {
    auto value = values_["enableVirtualViewContainerStateExperimental"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return ReactNativeFeatureFlagsDefaults::enableVirtualViewContainerStateExperimental();
  }

  bool fixBorderlessRippleAndroid() override {
    auto value = values_["fixBorderlessRippleAndroid"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return ReactNativeFeatureFlagsDefaults::fixBorderlessRippleAndroid();
  }

  bool fixMappingOfEventPrioritiesBetweenFabricAndReact() override {
    auto value = values_["fixMappingOfEventPrioritiesBetweenFabricAndReact"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return ReactNativeFeatureFlagsDefaults::fixMappingOfEventPrioritiesBetweenFabricAndReact();
  }

  bool fixMultilineContentJumpAndroid() override {
    auto value = values_["fixMultilineContentJumpAndroid"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return ReactNativeFeatureFlagsDefaults::fixMultilineContentJumpAndroid();
  }

  bool fixProgrammaticScrollMomentumEventsIOS() override {
    auto value = values_["fixProgrammaticScrollMomentumEventsIOS"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return ReactNativeFeatureFlagsDefaults::fixProgrammaticScrollMomentumEventsIOS();
  }

  bool fixTextInlineViewLineHeight() override {
    auto value = values_["fixTextInlineViewLineHeight"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return ReactNativeFeatureFlagsDefaults::fixTextInlineViewLineHeight();
  }

  bool fixTextLayoutOnPixelDensityChange() override {
    auto value = values_["fixTextLayoutOnPixelDensityChange"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return ReactNativeFeatureFlagsDefaults::fixTextLayoutOnPixelDensityChange();
  }

  bool fixYogaFlexBasisFitContentInMainAxis() override {
    auto value = values_["fixYogaFlexBasisFitContentInMainAxis"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return ReactNativeFeatureFlagsDefaults::fixYogaFlexBasisFitContentInMainAxis();
  }

  bool fuseboxAssertSingleHostState() override {
    auto value = values_["fuseboxAssertSingleHostState"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return ReactNativeFeatureFlagsDefaults::fuseboxAssertSingleHostState();
  }

  bool fuseboxEnabledRelease() override {
    auto value = values_["fuseboxEnabledRelease"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return ReactNativeFeatureFlagsDefaults::fuseboxEnabledRelease();
  }

  bool fuseboxFrameRecordingEnabled() override {
    auto value = values_["fuseboxFrameRecordingEnabled"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return ReactNativeFeatureFlagsDefaults::fuseboxFrameRecordingEnabled();
  }

  bool fuseboxScreenshotCaptureEnabled() override {
    auto value = values_["fuseboxScreenshotCaptureEnabled"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return ReactNativeFeatureFlagsDefaults::fuseboxScreenshotCaptureEnabled();
  }

  bool fuseboxWebSocketEventsEnabled() override {
    auto value = values_["fuseboxWebSocketEventsEnabled"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return ReactNativeFeatureFlagsDefaults::fuseboxWebSocketEventsEnabled();
  }

  bool keepTimersRunningWhileHostPausedAndroid() override {
    auto value = values_["keepTimersRunningWhileHostPausedAndroid"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return ReactNativeFeatureFlagsDefaults::keepTimersRunningWhileHostPausedAndroid();
  }

  bool optimizedAnimatedPropUpdates() override {
    auto value = values_["optimizedAnimatedPropUpdates"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return ReactNativeFeatureFlagsDefaults::optimizedAnimatedPropUpdates();
  }

  bool overrideBySynchronousMountPropsAtMountingAndroid() override {
    auto value = values_["overrideBySynchronousMountPropsAtMountingAndroid"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return ReactNativeFeatureFlagsDefaults::overrideBySynchronousMountPropsAtMountingAndroid();
  }

  bool perfIssuesEnabled() override {
    auto value = values_["perfIssuesEnabled"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return ReactNativeFeatureFlagsDefaults::perfIssuesEnabled();
  }

  bool perfMonitorV2Enabled() override {
    auto value = values_["perfMonitorV2Enabled"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return ReactNativeFeatureFlagsDefaults::perfMonitorV2Enabled();
  }

  double preparedTextCacheSize() override {
    auto value = values_["preparedTextCacheSize"];
    if (!value.isNull()) {
      return value.isInt() ? static_cast<double>(value.getInt()) : value.getDouble();
    }

    return ReactNativeFeatureFlagsDefaults::preparedTextCacheSize();
  }

  bool preventShadowTreeCommitExhaustion() override {
    auto value = values_["preventShadowTreeCommitExhaustion"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return ReactNativeFeatureFlagsDefaults::preventShadowTreeCommitExhaustion();
  }

  bool redBoxV2Android() override {
    auto value = values_["redBoxV2Android"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return ReactNativeFeatureFlagsDefaults::redBoxV2Android();
  }

  bool redBoxV2IOS() override {
    auto value = values_["redBoxV2IOS"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return ReactNativeFeatureFlagsDefaults::redBoxV2IOS();
  }

  bool serializeModalPresentationIOS() override {
    auto value = values_["serializeModalPresentationIOS"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return ReactNativeFeatureFlagsDefaults::serializeModalPresentationIOS();
  }

  bool shouldPressibilityUseW3CPointerEventsForHover() override {
    auto value = values_["shouldPressibilityUseW3CPointerEventsForHover"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return ReactNativeFeatureFlagsDefaults::shouldPressibilityUseW3CPointerEventsForHover();
  }

  bool shouldTriggerResponderTransferOnScrollAndroid() override {
    auto value = values_["shouldTriggerResponderTransferOnScrollAndroid"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return ReactNativeFeatureFlagsDefaults::shouldTriggerResponderTransferOnScrollAndroid();
  }

  bool skipActivityIdentityAssertionOnHostPause() override {
    auto value = values_["skipActivityIdentityAssertionOnHostPause"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return ReactNativeFeatureFlagsDefaults::skipActivityIdentityAssertionOnHostPause();
  }

  bool skipIdenticalTextInputStateUpdatesAndroid() override {
    auto value = values_["skipIdenticalTextInputStateUpdatesAndroid"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return ReactNativeFeatureFlagsDefaults::skipIdenticalTextInputStateUpdatesAndroid();
  }

  bool skipNativePropsForViewManagerWithDelegateAndroid() override {
    auto value = values_["skipNativePropsForViewManagerWithDelegateAndroid"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return ReactNativeFeatureFlagsDefaults::skipNativePropsForViewManagerWithDelegateAndroid();
  }

  bool skipUnchangedChildrenInDifferentiator() override {
    auto value = values_["skipUnchangedChildrenInDifferentiator"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return ReactNativeFeatureFlagsDefaults::skipUnchangedChildrenInDifferentiator();
  }

  bool skipUnhandledImageLoadEventsAndroid() override {
    auto value = values_["skipUnhandledImageLoadEventsAndroid"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return ReactNativeFeatureFlagsDefaults::skipUnhandledImageLoadEventsAndroid();
  }

  bool syncAndroidClipBoundsWithOverflow() override {
    auto value = values_["syncAndroidClipBoundsWithOverflow"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return ReactNativeFeatureFlagsDefaults::syncAndroidClipBoundsWithOverflow();
  }

  bool traceTurboModulePromiseRejectionsOnAndroid() override {
    auto value = values_["traceTurboModulePromiseRejectionsOnAndroid"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return ReactNativeFeatureFlagsDefaults::traceTurboModulePromiseRejectionsOnAndroid();
  }

  bool updateRuntimeShadowNodeReferencesOnCommit() override {
    auto value = values_["updateRuntimeShadowNodeReferencesOnCommit"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return ReactNativeFeatureFlagsDefaults::updateRuntimeShadowNodeReferencesOnCommit();
  }

  bool updateRuntimeShadowNodeReferencesOnCommitThread() override {
    auto value = values_["updateRuntimeShadowNodeReferencesOnCommitThread"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return ReactNativeFeatureFlagsDefaults::updateRuntimeShadowNodeReferencesOnCommitThread();
  }

  bool useFabricInterop() override {
    auto value = values_["useFabricInterop"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return ReactNativeFeatureFlagsDefaults::useFabricInterop();
  }

  bool useJavaPreparedLayoutCacheAndroid() override {
    auto value = values_["useJavaPreparedLayoutCacheAndroid"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return ReactNativeFeatureFlagsDefaults::useJavaPreparedLayoutCacheAndroid();
  }

  bool useNativeViewConfigsInBridgelessMode() override {
    auto value = values_["useNativeViewConfigsInBridgelessMode"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return ReactNativeFeatureFlagsDefaults::useNativeViewConfigsInBridgelessMode();
  }

  bool useNestedScrollViewAndroid() override {
    auto value = values_["useNestedScrollViewAndroid"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return ReactNativeFeatureFlagsDefaults::useNestedScrollViewAndroid();
  }

  bool useSharedAnimatedBackend() override {
    auto value = values_["useSharedAnimatedBackend"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return ReactNativeFeatureFlagsDefaults::useSharedAnimatedBackend();
  }

  bool useTraitHiddenOnAndroid() override {
    auto value = values_["useTraitHiddenOnAndroid"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return ReactNativeFeatureFlagsDefaults::useTraitHiddenOnAndroid();
  }

  bool useTurboModuleInterop() override {
    auto value = values_["useTurboModuleInterop"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return ReactNativeFeatureFlagsDefaults::useTurboModuleInterop();
  }

  bool useWindowDensityForDisplayMetricsAndroid() override {
    auto value = values_["useWindowDensityForDisplayMetricsAndroid"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return ReactNativeFeatureFlagsDefaults::useWindowDensityForDisplayMetricsAndroid();
  }

  double viewCullingOutsetRatio() override {
    auto value = values_["viewCullingOutsetRatio"];
    if (!value.isNull()) {
      return value.isInt() ? static_cast<double>(value.getInt()) : value.getDouble();
    }

    return ReactNativeFeatureFlagsDefaults::viewCullingOutsetRatio();
  }

  bool viewTransitionEnabled() override {
    auto value = values_["viewTransitionEnabled"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return ReactNativeFeatureFlagsDefaults::viewTransitionEnabled();
  }

  bool viewTransitionUseHardwareBitmapAndroid() override {
    auto value = values_["viewTransitionUseHardwareBitmapAndroid"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return ReactNativeFeatureFlagsDefaults::viewTransitionUseHardwareBitmapAndroid();
  }

  double virtualViewPrerenderRatio() override {
    auto value = values_["virtualViewPrerenderRatio"];
    if (!value.isNull()) {
      return value.isInt() ? static_cast<double>(value.getInt()) : value.getDouble();
    }

    return ReactNativeFeatureFlagsDefaults::virtualViewPrerenderRatio();
  }
};

} // namespace facebook::react
