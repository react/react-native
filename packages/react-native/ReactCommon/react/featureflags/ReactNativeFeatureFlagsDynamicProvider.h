/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @generated SignedSource<<c74b8680330821d685f26842a08b7645>>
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
#include <react/featureflags/ReactNativeFeatureFlagsProvider.h>

#include <memory>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace facebook::react {

/**
 * This class is a ReactNativeFeatureFlags provider that takes the values for
 * feature flags from a folly::dynamic object (e.g. from a JSON object), if
 * they are defined. For the flags not defined in the object, it falls back to
 * the base provider, which is ReactNativeFeatureFlagsDefaults unless given.
 *
 * The API is strict about typing. It ignores null values from the
 * folly::dynamic object, but if the key is defined, the value must have the
 * correct type or otherwise throws an exception.
 */
class ReactNativeFeatureFlagsDynamicProvider : public ReactNativeFeatureFlagsProvider {
 private:
  folly::dynamic values_;
  std::unique_ptr<ReactNativeFeatureFlagsProvider> base_;

  static const std::unordered_map<std::string, folly::dynamic::Type>& flagTypes() {
    static const std::unordered_map<std::string, folly::dynamic::Type> flagTypes = {
        {"commonTestFlag", folly::dynamic::BOOL},
        {"cdpInteractionMetricsEnabled", folly::dynamic::BOOL},
        {"cxxNativeAnimatedEnabled", folly::dynamic::BOOL},
        {"deferPreparedLayoutReactTagsToMountAndroid", folly::dynamic::BOOL},
        {"deferTextInputTruncationIOS", folly::dynamic::BOOL},
        {"disableEarlyViewCommandExecution", folly::dynamic::BOOL},
        {"disableIdleEventDispatchFrameCallbackRearmAndroid", folly::dynamic::BOOL},
        {"disableIdleMountItemFrameCallbackRearmAndroid", folly::dynamic::BOOL},
        {"disableMountItemReorderingAndroid", folly::dynamic::BOOL},
        {"enableAccessibilityOrder", folly::dynamic::BOOL},
        {"enableAccumulatedUpdatesInRawPropsAndroid", folly::dynamic::BOOL},
        {"enableAliasedTextRoleInheritance", folly::dynamic::BOOL},
        {"enableAsyncDiskCacheCheckInMultiSourceImageAndroid", folly::dynamic::BOOL},
        {"enableBridgelessArchitecture", folly::dynamic::BOOL},
        {"enableCppPropsIteratorSetter", folly::dynamic::BOOL},
        {"enableCustomFocusSearchOnClippedElementsAndroid", folly::dynamic::BOOL},
        {"enableDestroyShadowTreeRevisionAsync", folly::dynamic::BOOL},
        {"enableDirectSubtreeMutations", folly::dynamic::BOOL},
        {"enableDoubleMeasurementFixAndroid", folly::dynamic::BOOL},
        {"enableEagerRootViewAttachment", folly::dynamic::BOOL},
        {"enableExclusivePropsUpdateAndroid", folly::dynamic::BOOL},
        {"enableFabricCommitBranching", folly::dynamic::BOOL},
        {"enableFabricCommitBranchingMergeOnMainThread", folly::dynamic::BOOL},
        {"enableFabricLogs", folly::dynamic::BOOL},
        {"enableFlexboxAutoMinSizeInStrictMode", folly::dynamic::BOOL},
        {"enableFlushSync", folly::dynamic::BOOL},
        {"enableFollowUpMountItemDispatchAndroid", folly::dynamic::BOOL},
        {"enableIOSCompressedTextFrameAdjustment", folly::dynamic::BOOL},
        {"enableIOSTextBaselineOffsetPerLine", folly::dynamic::BOOL},
        {"enableIOSViewClipToPaddingBox", folly::dynamic::BOOL},
        {"enableImagePrefetchingAndroid", folly::dynamic::BOOL},
        {"enableImagePrepareForDisplayIOS", folly::dynamic::BOOL},
        {"enableImageTransparentTintColor", folly::dynamic::BOOL},
        {"enableImmediateUpdateModeForContentOffsetChanges", folly::dynamic::BOOL},
        {"enableImmediateUpdateModeForScrollContentView", folly::dynamic::BOOL},
        {"enableImperativeEvents", folly::dynamic::BOOL},
        {"enableImperativeFocus", folly::dynamic::BOOL},
        {"enableInteractableResponderViews", folly::dynamic::BOOL},
        {"enableInteractiveInlineButtons", folly::dynamic::BOOL},
        {"enableInteropViewManagerClassLookUpOptimizationIOS", folly::dynamic::BOOL},
        {"enableIntersectionObserverByDefault", folly::dynamic::BOOL},
        {"enableKeyEvents", folly::dynamic::BOOL},
        {"enableLayoutAnimationsOnAndroid", folly::dynamic::BOOL},
        {"enableLayoutAnimationsOnIOS", folly::dynamic::BOOL},
        {"enableModuleArgumentNSNullConversionIOS", folly::dynamic::BOOL},
        {"enableMountingCoordinatorPullModelAndroid", folly::dynamic::BOOL},
        {"enableMutationObserverByDefault", folly::dynamic::BOOL},
        {"enableNativeCSSParsing", folly::dynamic::BOOL},
        {"enablePreallocatedPropsDiffOnInsertAndroid", folly::dynamic::BOOL},
        {"enablePreparedTextLayout", folly::dynamic::BOOL},
        {"enablePropsUpdateReconciliationAndroid", folly::dynamic::BOOL},
        {"enableResizeObserverByDefault", folly::dynamic::BOOL},
        {"enableSwiftUIBasedFilters", folly::dynamic::BOOL},
        {"enableViewCulling", folly::dynamic::BOOL},
        {"enableViewRecycling", folly::dynamic::BOOL},
        {"enableViewRecyclingForImage", folly::dynamic::BOOL},
        {"enableViewRecyclingForScrollView", folly::dynamic::BOOL},
        {"enableViewRecyclingForText", folly::dynamic::BOOL},
        {"enableViewRecyclingForView", folly::dynamic::BOOL},
        {"enableVirtualViewContainerStateExperimental", folly::dynamic::BOOL},
        {"fixBorderlessRippleAndroid", folly::dynamic::BOOL},
        {"fixMappingOfEventPrioritiesBetweenFabricAndReact", folly::dynamic::BOOL},
        {"fixMultilineContentJumpAndroid", folly::dynamic::BOOL},
        {"fixProgrammaticScrollMomentumEventsIOS", folly::dynamic::BOOL},
        {"fixTextInlineViewLineHeight", folly::dynamic::BOOL},
        {"fixTextLayoutOnPixelDensityChange", folly::dynamic::BOOL},
        {"fixYogaFlexBasisFitContentInMainAxis", folly::dynamic::BOOL},
        {"fuseboxAssertSingleHostState", folly::dynamic::BOOL},
        {"fuseboxEnabledRelease", folly::dynamic::BOOL},
        {"fuseboxFrameRecordingEnabled", folly::dynamic::BOOL},
        {"fuseboxScreenshotCaptureEnabled", folly::dynamic::BOOL},
        {"fuseboxWebSocketEventsEnabled", folly::dynamic::BOOL},
        {"keepTimersRunningWhileHostPausedAndroid", folly::dynamic::BOOL},
        {"optimizedAnimatedPropUpdates", folly::dynamic::BOOL},
        {"overrideBySynchronousMountPropsAtMountingAndroid", folly::dynamic::BOOL},
        {"perfIssuesEnabled", folly::dynamic::BOOL},
        {"perfMonitorV2Enabled", folly::dynamic::BOOL},
        {"preparedTextCacheSize", folly::dynamic::DOUBLE},
        {"preventShadowTreeCommitExhaustion", folly::dynamic::BOOL},
        {"redBoxV2Android", folly::dynamic::BOOL},
        {"redBoxV2IOS", folly::dynamic::BOOL},
        {"shouldPressibilityUseW3CPointerEventsForHover", folly::dynamic::BOOL},
        {"shouldTriggerResponderTransferOnScrollAndroid", folly::dynamic::BOOL},
        {"skipActivityIdentityAssertionOnHostPause", folly::dynamic::BOOL},
        {"skipNativePropsForViewManagerWithDelegateAndroid", folly::dynamic::BOOL},
        {"skipUnchangedChildrenInDifferentiator", folly::dynamic::BOOL},
        {"skipUnhandledImageLoadEventsAndroid", folly::dynamic::BOOL},
        {"syncAndroidClipBoundsWithOverflow", folly::dynamic::BOOL},
        {"traceTurboModulePromiseRejectionsOnAndroid", folly::dynamic::BOOL},
        {"updateRuntimeShadowNodeReferencesOnCommit", folly::dynamic::BOOL},
        {"updateRuntimeShadowNodeReferencesOnCommitThread", folly::dynamic::BOOL},
        {"useFabricInterop", folly::dynamic::BOOL},
        {"useNativeViewConfigsInBridgelessMode", folly::dynamic::BOOL},
        {"useNestedScrollViewAndroid", folly::dynamic::BOOL},
        {"useSharedAnimatedBackend", folly::dynamic::BOOL},
        {"useTraitHiddenOnAndroid", folly::dynamic::BOOL},
        {"useTurboModuleInterop", folly::dynamic::BOOL},
        {"useWindowDensityForDisplayMetricsAndroid", folly::dynamic::BOOL},
        {"viewCullingOutsetRatio", folly::dynamic::DOUBLE},
        {"viewTransitionEnabled", folly::dynamic::BOOL},
        {"viewTransitionUseHardwareBitmapAndroid", folly::dynamic::BOOL},
        {"virtualViewPrerenderRatio", folly::dynamic::DOUBLE},
    };
    return flagTypes;
  }

  static const std::unordered_map<std::string, folly::dynamic::Type>& jsOnlyFlagTypes() {
    static const std::unordered_map<std::string, folly::dynamic::Type> jsOnlyFlagTypes = {
        {"jsOnlyTestFlag", folly::dynamic::BOOL},
        {"animatedDeferStartOfTimingAnimations", folly::dynamic::BOOL},
        {"animatedForceNativeDriver", folly::dynamic::BOOL},
        {"animatedKeepListenersOnDetach", folly::dynamic::BOOL},
        {"animatedShouldSyncValueBeforeStartCallback", folly::dynamic::BOOL},
        {"deferFlatListFocusChangeRenderUpdate", folly::dynamic::BOOL},
        {"delayPressInInScrollView", folly::dynamic::BOOL},
        {"enableStableFabricTextIdentity", folly::dynamic::BOOL},
        {"externalElementInspectionEnabled", folly::dynamic::BOOL},
        {"fixCrossOrientationNestedListViewability", folly::dynamic::BOOL},
        {"fixVirtualizeListCollapseWindowSize", folly::dynamic::BOOL},
        {"isLayoutAnimationEnabled", folly::dynamic::BOOL},
        {"shouldUseAnimatedObjectForTransform", folly::dynamic::BOOL},
        {"shouldUseRemoveClippedSubviewsAsDefaultOnIOS", folly::dynamic::BOOL},
        {"shouldUseSetNativePropsInFabric", folly::dynamic::BOOL},
    };
    return jsOnlyFlagTypes;
  }

  static std::optional<folly::dynamic::Type> typeOfFlag(const std::string& flagName) {
    if (auto flagType = flagTypes().find(flagName); flagType != flagTypes().end()) {
      return flagType->second;
    }
    if (auto flagType = jsOnlyFlagTypes().find(flagName); flagType != jsOnlyFlagTypes().end()) {
      return flagType->second;
    }
    return std::nullopt;
  }

 public:
  ReactNativeFeatureFlagsDynamicProvider(
      folly::dynamic values,
      std::unique_ptr<ReactNativeFeatureFlagsProvider> base = std::make_unique<ReactNativeFeatureFlagsDefaults>())
      : values_(std::move(values)), base_(std::move(base)) {
    if (!values_.isObject()) {
      throw std::invalid_argument("ReactNativeFeatureFlagsDynamicProvider: values must be an object");
    }
  }

  std::vector<std::string> getUnknownFlagNames() const {
    std::vector<std::string> unknownFlagNames;
    for (const auto& key : values_.keys()) {
      if (!typeOfFlag(key.asString()).has_value()) {
        unknownFlagNames.push_back(key.asString());
      }
    }
    return unknownFlagNames;
  }

  std::vector<std::string> getMistypedFlagNames() const {
    std::vector<std::string> mistypedFlagNames;
    for (const auto& [key, value] : values_.items()) {
      auto flagType = typeOfFlag(key.asString());
      if (!flagType.has_value() || value.isNull()) {
        continue;
      }
      bool isWholeNumberForNumberFlag = *flagType == folly::dynamic::DOUBLE && value.isInt();
      if (value.type() != *flagType && !isWholeNumberForNumberFlag) {
        mistypedFlagNames.push_back(key.asString());
      }
    }
    return mistypedFlagNames;
  }

  ReactNativeFeatureFlagsJsOnlyOverrides jsOnlyFlagOverrides() override {
    auto overrides = base_->jsOnlyFlagOverrides();
    for (const auto& [flagName, flagType] : jsOnlyFlagTypes()) {
      auto value = values_.get_ptr(flagName);
      if (value == nullptr || value->isNull()) {
        continue;
      }
      switch (flagType) {
        case folly::dynamic::BOOL:
          overrides[flagName] = value->getBool();
          break;
        case folly::dynamic::DOUBLE:
          overrides[flagName] = value->isInt() ? static_cast<double>(value->getInt()) : value->getDouble();
          break;
        default:
          overrides[flagName] = value->getString();
      }
    }
    return overrides;
  }

  bool commonTestFlag() override {
    auto value = values_["commonTestFlag"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return base_->commonTestFlag();
  }

  bool cdpInteractionMetricsEnabled() override {
    auto value = values_["cdpInteractionMetricsEnabled"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return base_->cdpInteractionMetricsEnabled();
  }

  bool cxxNativeAnimatedEnabled() override {
    auto value = values_["cxxNativeAnimatedEnabled"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return base_->cxxNativeAnimatedEnabled();
  }

  bool deferPreparedLayoutReactTagsToMountAndroid() override {
    auto value = values_["deferPreparedLayoutReactTagsToMountAndroid"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return base_->deferPreparedLayoutReactTagsToMountAndroid();
  }

  bool deferTextInputTruncationIOS() override {
    auto value = values_["deferTextInputTruncationIOS"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return base_->deferTextInputTruncationIOS();
  }

  bool disableEarlyViewCommandExecution() override {
    auto value = values_["disableEarlyViewCommandExecution"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return base_->disableEarlyViewCommandExecution();
  }

  bool disableIdleEventDispatchFrameCallbackRearmAndroid() override {
    auto value = values_["disableIdleEventDispatchFrameCallbackRearmAndroid"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return base_->disableIdleEventDispatchFrameCallbackRearmAndroid();
  }

  bool disableIdleMountItemFrameCallbackRearmAndroid() override {
    auto value = values_["disableIdleMountItemFrameCallbackRearmAndroid"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return base_->disableIdleMountItemFrameCallbackRearmAndroid();
  }

  bool disableMountItemReorderingAndroid() override {
    auto value = values_["disableMountItemReorderingAndroid"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return base_->disableMountItemReorderingAndroid();
  }

  bool enableAccessibilityOrder() override {
    auto value = values_["enableAccessibilityOrder"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return base_->enableAccessibilityOrder();
  }

  bool enableAccumulatedUpdatesInRawPropsAndroid() override {
    auto value = values_["enableAccumulatedUpdatesInRawPropsAndroid"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return base_->enableAccumulatedUpdatesInRawPropsAndroid();
  }

  bool enableAliasedTextRoleInheritance() override {
    auto value = values_["enableAliasedTextRoleInheritance"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return base_->enableAliasedTextRoleInheritance();
  }

  bool enableAsyncDiskCacheCheckInMultiSourceImageAndroid() override {
    auto value = values_["enableAsyncDiskCacheCheckInMultiSourceImageAndroid"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return base_->enableAsyncDiskCacheCheckInMultiSourceImageAndroid();
  }

  bool enableBridgelessArchitecture() override {
    auto value = values_["enableBridgelessArchitecture"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return base_->enableBridgelessArchitecture();
  }

  bool enableCppPropsIteratorSetter() override {
    auto value = values_["enableCppPropsIteratorSetter"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return base_->enableCppPropsIteratorSetter();
  }

  bool enableCustomFocusSearchOnClippedElementsAndroid() override {
    auto value = values_["enableCustomFocusSearchOnClippedElementsAndroid"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return base_->enableCustomFocusSearchOnClippedElementsAndroid();
  }

  bool enableDestroyShadowTreeRevisionAsync() override {
    auto value = values_["enableDestroyShadowTreeRevisionAsync"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return base_->enableDestroyShadowTreeRevisionAsync();
  }

  bool enableDirectSubtreeMutations() override {
    auto value = values_["enableDirectSubtreeMutations"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return base_->enableDirectSubtreeMutations();
  }

  bool enableDoubleMeasurementFixAndroid() override {
    auto value = values_["enableDoubleMeasurementFixAndroid"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return base_->enableDoubleMeasurementFixAndroid();
  }

  bool enableEagerRootViewAttachment() override {
    auto value = values_["enableEagerRootViewAttachment"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return base_->enableEagerRootViewAttachment();
  }

  bool enableExclusivePropsUpdateAndroid() override {
    auto value = values_["enableExclusivePropsUpdateAndroid"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return base_->enableExclusivePropsUpdateAndroid();
  }

  bool enableFabricCommitBranching() override {
    auto value = values_["enableFabricCommitBranching"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return base_->enableFabricCommitBranching();
  }

  bool enableFabricCommitBranchingMergeOnMainThread() override {
    auto value = values_["enableFabricCommitBranchingMergeOnMainThread"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return base_->enableFabricCommitBranchingMergeOnMainThread();
  }

  bool enableFabricLogs() override {
    auto value = values_["enableFabricLogs"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return base_->enableFabricLogs();
  }

  bool enableFlexboxAutoMinSizeInStrictMode() override {
    auto value = values_["enableFlexboxAutoMinSizeInStrictMode"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return base_->enableFlexboxAutoMinSizeInStrictMode();
  }

  bool enableFlushSync() override {
    auto value = values_["enableFlushSync"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return base_->enableFlushSync();
  }

  bool enableFollowUpMountItemDispatchAndroid() override {
    auto value = values_["enableFollowUpMountItemDispatchAndroid"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return base_->enableFollowUpMountItemDispatchAndroid();
  }

  bool enableIOSCompressedTextFrameAdjustment() override {
    auto value = values_["enableIOSCompressedTextFrameAdjustment"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return base_->enableIOSCompressedTextFrameAdjustment();
  }

  bool enableIOSTextBaselineOffsetPerLine() override {
    auto value = values_["enableIOSTextBaselineOffsetPerLine"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return base_->enableIOSTextBaselineOffsetPerLine();
  }

  bool enableIOSViewClipToPaddingBox() override {
    auto value = values_["enableIOSViewClipToPaddingBox"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return base_->enableIOSViewClipToPaddingBox();
  }

  bool enableImagePrefetchingAndroid() override {
    auto value = values_["enableImagePrefetchingAndroid"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return base_->enableImagePrefetchingAndroid();
  }

  bool enableImagePrepareForDisplayIOS() override {
    auto value = values_["enableImagePrepareForDisplayIOS"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return base_->enableImagePrepareForDisplayIOS();
  }

  bool enableImageTransparentTintColor() override {
    auto value = values_["enableImageTransparentTintColor"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return base_->enableImageTransparentTintColor();
  }

  bool enableImmediateUpdateModeForContentOffsetChanges() override {
    auto value = values_["enableImmediateUpdateModeForContentOffsetChanges"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return base_->enableImmediateUpdateModeForContentOffsetChanges();
  }

  bool enableImmediateUpdateModeForScrollContentView() override {
    auto value = values_["enableImmediateUpdateModeForScrollContentView"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return base_->enableImmediateUpdateModeForScrollContentView();
  }

  bool enableImperativeEvents() override {
    auto value = values_["enableImperativeEvents"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return base_->enableImperativeEvents();
  }

  bool enableImperativeFocus() override {
    auto value = values_["enableImperativeFocus"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return base_->enableImperativeFocus();
  }

  bool enableInteractableResponderViews() override {
    auto value = values_["enableInteractableResponderViews"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return base_->enableInteractableResponderViews();
  }

  bool enableInteractiveInlineButtons() override {
    auto value = values_["enableInteractiveInlineButtons"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return base_->enableInteractiveInlineButtons();
  }

  bool enableInteropViewManagerClassLookUpOptimizationIOS() override {
    auto value = values_["enableInteropViewManagerClassLookUpOptimizationIOS"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return base_->enableInteropViewManagerClassLookUpOptimizationIOS();
  }

  bool enableIntersectionObserverByDefault() override {
    auto value = values_["enableIntersectionObserverByDefault"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return base_->enableIntersectionObserverByDefault();
  }

  bool enableKeyEvents() override {
    auto value = values_["enableKeyEvents"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return base_->enableKeyEvents();
  }

  bool enableLayoutAnimationsOnAndroid() override {
    auto value = values_["enableLayoutAnimationsOnAndroid"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return base_->enableLayoutAnimationsOnAndroid();
  }

  bool enableLayoutAnimationsOnIOS() override {
    auto value = values_["enableLayoutAnimationsOnIOS"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return base_->enableLayoutAnimationsOnIOS();
  }

  bool enableModuleArgumentNSNullConversionIOS() override {
    auto value = values_["enableModuleArgumentNSNullConversionIOS"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return base_->enableModuleArgumentNSNullConversionIOS();
  }

  bool enableMountingCoordinatorPullModelAndroid() override {
    auto value = values_["enableMountingCoordinatorPullModelAndroid"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return base_->enableMountingCoordinatorPullModelAndroid();
  }

  bool enableMutationObserverByDefault() override {
    auto value = values_["enableMutationObserverByDefault"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return base_->enableMutationObserverByDefault();
  }

  bool enableNativeCSSParsing() override {
    auto value = values_["enableNativeCSSParsing"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return base_->enableNativeCSSParsing();
  }

  bool enablePreallocatedPropsDiffOnInsertAndroid() override {
    auto value = values_["enablePreallocatedPropsDiffOnInsertAndroid"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return base_->enablePreallocatedPropsDiffOnInsertAndroid();
  }

  bool enablePreparedTextLayout() override {
    auto value = values_["enablePreparedTextLayout"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return base_->enablePreparedTextLayout();
  }

  bool enablePropsUpdateReconciliationAndroid() override {
    auto value = values_["enablePropsUpdateReconciliationAndroid"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return base_->enablePropsUpdateReconciliationAndroid();
  }

  bool enableResizeObserverByDefault() override {
    auto value = values_["enableResizeObserverByDefault"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return base_->enableResizeObserverByDefault();
  }

  bool enableSwiftUIBasedFilters() override {
    auto value = values_["enableSwiftUIBasedFilters"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return base_->enableSwiftUIBasedFilters();
  }

  bool enableViewCulling() override {
    auto value = values_["enableViewCulling"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return base_->enableViewCulling();
  }

  bool enableViewRecycling() override {
    auto value = values_["enableViewRecycling"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return base_->enableViewRecycling();
  }

  bool enableViewRecyclingForImage() override {
    auto value = values_["enableViewRecyclingForImage"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return base_->enableViewRecyclingForImage();
  }

  bool enableViewRecyclingForScrollView() override {
    auto value = values_["enableViewRecyclingForScrollView"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return base_->enableViewRecyclingForScrollView();
  }

  bool enableViewRecyclingForText() override {
    auto value = values_["enableViewRecyclingForText"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return base_->enableViewRecyclingForText();
  }

  bool enableViewRecyclingForView() override {
    auto value = values_["enableViewRecyclingForView"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return base_->enableViewRecyclingForView();
  }

  bool enableVirtualViewContainerStateExperimental() override {
    auto value = values_["enableVirtualViewContainerStateExperimental"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return base_->enableVirtualViewContainerStateExperimental();
  }

  bool fixBorderlessRippleAndroid() override {
    auto value = values_["fixBorderlessRippleAndroid"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return base_->fixBorderlessRippleAndroid();
  }

  bool fixMappingOfEventPrioritiesBetweenFabricAndReact() override {
    auto value = values_["fixMappingOfEventPrioritiesBetweenFabricAndReact"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return base_->fixMappingOfEventPrioritiesBetweenFabricAndReact();
  }

  bool fixMultilineContentJumpAndroid() override {
    auto value = values_["fixMultilineContentJumpAndroid"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return base_->fixMultilineContentJumpAndroid();
  }

  bool fixProgrammaticScrollMomentumEventsIOS() override {
    auto value = values_["fixProgrammaticScrollMomentumEventsIOS"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return base_->fixProgrammaticScrollMomentumEventsIOS();
  }

  bool fixTextInlineViewLineHeight() override {
    auto value = values_["fixTextInlineViewLineHeight"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return base_->fixTextInlineViewLineHeight();
  }

  bool fixTextLayoutOnPixelDensityChange() override {
    auto value = values_["fixTextLayoutOnPixelDensityChange"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return base_->fixTextLayoutOnPixelDensityChange();
  }

  bool fixYogaFlexBasisFitContentInMainAxis() override {
    auto value = values_["fixYogaFlexBasisFitContentInMainAxis"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return base_->fixYogaFlexBasisFitContentInMainAxis();
  }

  bool fuseboxAssertSingleHostState() override {
    auto value = values_["fuseboxAssertSingleHostState"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return base_->fuseboxAssertSingleHostState();
  }

  bool fuseboxEnabledRelease() override {
    auto value = values_["fuseboxEnabledRelease"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return base_->fuseboxEnabledRelease();
  }

  bool fuseboxFrameRecordingEnabled() override {
    auto value = values_["fuseboxFrameRecordingEnabled"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return base_->fuseboxFrameRecordingEnabled();
  }

  bool fuseboxScreenshotCaptureEnabled() override {
    auto value = values_["fuseboxScreenshotCaptureEnabled"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return base_->fuseboxScreenshotCaptureEnabled();
  }

  bool fuseboxWebSocketEventsEnabled() override {
    auto value = values_["fuseboxWebSocketEventsEnabled"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return base_->fuseboxWebSocketEventsEnabled();
  }

  bool keepTimersRunningWhileHostPausedAndroid() override {
    auto value = values_["keepTimersRunningWhileHostPausedAndroid"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return base_->keepTimersRunningWhileHostPausedAndroid();
  }

  bool optimizedAnimatedPropUpdates() override {
    auto value = values_["optimizedAnimatedPropUpdates"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return base_->optimizedAnimatedPropUpdates();
  }

  bool overrideBySynchronousMountPropsAtMountingAndroid() override {
    auto value = values_["overrideBySynchronousMountPropsAtMountingAndroid"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return base_->overrideBySynchronousMountPropsAtMountingAndroid();
  }

  bool perfIssuesEnabled() override {
    auto value = values_["perfIssuesEnabled"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return base_->perfIssuesEnabled();
  }

  bool perfMonitorV2Enabled() override {
    auto value = values_["perfMonitorV2Enabled"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return base_->perfMonitorV2Enabled();
  }

  double preparedTextCacheSize() override {
    auto value = values_["preparedTextCacheSize"];
    if (!value.isNull()) {
      return value.isInt() ? static_cast<double>(value.getInt()) : value.getDouble();
    }

    return base_->preparedTextCacheSize();
  }

  bool preventShadowTreeCommitExhaustion() override {
    auto value = values_["preventShadowTreeCommitExhaustion"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return base_->preventShadowTreeCommitExhaustion();
  }

  bool redBoxV2Android() override {
    auto value = values_["redBoxV2Android"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return base_->redBoxV2Android();
  }

  bool redBoxV2IOS() override {
    auto value = values_["redBoxV2IOS"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return base_->redBoxV2IOS();
  }

  bool shouldPressibilityUseW3CPointerEventsForHover() override {
    auto value = values_["shouldPressibilityUseW3CPointerEventsForHover"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return base_->shouldPressibilityUseW3CPointerEventsForHover();
  }

  bool shouldTriggerResponderTransferOnScrollAndroid() override {
    auto value = values_["shouldTriggerResponderTransferOnScrollAndroid"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return base_->shouldTriggerResponderTransferOnScrollAndroid();
  }

  bool skipActivityIdentityAssertionOnHostPause() override {
    auto value = values_["skipActivityIdentityAssertionOnHostPause"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return base_->skipActivityIdentityAssertionOnHostPause();
  }

  bool skipNativePropsForViewManagerWithDelegateAndroid() override {
    auto value = values_["skipNativePropsForViewManagerWithDelegateAndroid"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return base_->skipNativePropsForViewManagerWithDelegateAndroid();
  }

  bool skipUnchangedChildrenInDifferentiator() override {
    auto value = values_["skipUnchangedChildrenInDifferentiator"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return base_->skipUnchangedChildrenInDifferentiator();
  }

  bool skipUnhandledImageLoadEventsAndroid() override {
    auto value = values_["skipUnhandledImageLoadEventsAndroid"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return base_->skipUnhandledImageLoadEventsAndroid();
  }

  bool syncAndroidClipBoundsWithOverflow() override {
    auto value = values_["syncAndroidClipBoundsWithOverflow"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return base_->syncAndroidClipBoundsWithOverflow();
  }

  bool traceTurboModulePromiseRejectionsOnAndroid() override {
    auto value = values_["traceTurboModulePromiseRejectionsOnAndroid"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return base_->traceTurboModulePromiseRejectionsOnAndroid();
  }

  bool updateRuntimeShadowNodeReferencesOnCommit() override {
    auto value = values_["updateRuntimeShadowNodeReferencesOnCommit"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return base_->updateRuntimeShadowNodeReferencesOnCommit();
  }

  bool updateRuntimeShadowNodeReferencesOnCommitThread() override {
    auto value = values_["updateRuntimeShadowNodeReferencesOnCommitThread"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return base_->updateRuntimeShadowNodeReferencesOnCommitThread();
  }

  bool useFabricInterop() override {
    auto value = values_["useFabricInterop"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return base_->useFabricInterop();
  }

  bool useNativeViewConfigsInBridgelessMode() override {
    auto value = values_["useNativeViewConfigsInBridgelessMode"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return base_->useNativeViewConfigsInBridgelessMode();
  }

  bool useNestedScrollViewAndroid() override {
    auto value = values_["useNestedScrollViewAndroid"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return base_->useNestedScrollViewAndroid();
  }

  bool useSharedAnimatedBackend() override {
    auto value = values_["useSharedAnimatedBackend"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return base_->useSharedAnimatedBackend();
  }

  bool useTraitHiddenOnAndroid() override {
    auto value = values_["useTraitHiddenOnAndroid"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return base_->useTraitHiddenOnAndroid();
  }

  bool useTurboModuleInterop() override {
    auto value = values_["useTurboModuleInterop"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return base_->useTurboModuleInterop();
  }

  bool useWindowDensityForDisplayMetricsAndroid() override {
    auto value = values_["useWindowDensityForDisplayMetricsAndroid"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return base_->useWindowDensityForDisplayMetricsAndroid();
  }

  double viewCullingOutsetRatio() override {
    auto value = values_["viewCullingOutsetRatio"];
    if (!value.isNull()) {
      return value.isInt() ? static_cast<double>(value.getInt()) : value.getDouble();
    }

    return base_->viewCullingOutsetRatio();
  }

  bool viewTransitionEnabled() override {
    auto value = values_["viewTransitionEnabled"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return base_->viewTransitionEnabled();
  }

  bool viewTransitionUseHardwareBitmapAndroid() override {
    auto value = values_["viewTransitionUseHardwareBitmapAndroid"];
    if (!value.isNull()) {
      return value.getBool();
    }

    return base_->viewTransitionUseHardwareBitmapAndroid();
  }

  double virtualViewPrerenderRatio() override {
    auto value = values_["virtualViewPrerenderRatio"];
    if (!value.isNull()) {
      return value.isInt() ? static_cast<double>(value.getInt()) : value.getDouble();
    }

    return base_->virtualViewPrerenderRatio();
  }
};

} // namespace facebook::react
