/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @generated SignedSource<<3aee88cb04321718058dbc609464b9a5>>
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

import kotlin.reflect.KClass

/**
 * A [ReactNativeFeatureFlagsProvider] that takes flag values from [values], keyed by flag name,
 * and falls back to [base] for the flags not defined in it. A value of the wrong type throws when
 * its flag is read.
 */
public class ReactNativeFeatureFlagsDynamicProvider(
    private val values: Map<String, Any>,
    private val base: ReactNativeFeatureFlagsProvider = ReactNativeFeatureFlagsDefaults(),
) : ReactNativeFeatureFlagsProvider {
  public val unknownFlagNames: Set<String>
    get() = values.keys - flagTypes.keys - jsOnlyFlagTypes.keys

  public val mistypedFlagNames: Set<String>
    get() =
        values
            .filterKeys { (flagTypes[it] ?: jsOnlyFlagTypes[it])?.isInstance(values[it]) == false }
            .keys

  override fun jsOnlyFlagOverrides(): Map<String, Any> =
      base.jsOnlyFlagOverrides() +
          values
              .filterKeys { it in jsOnlyFlagTypes }
              .mapValues { (_, value) -> if (value is Number) value.toDouble() else value }

  override fun commonTestFlag(): Boolean =
      values["commonTestFlag"]?.let { it as Boolean } ?: base.commonTestFlag()

  override fun cdpInteractionMetricsEnabled(): Boolean =
      values["cdpInteractionMetricsEnabled"]?.let { it as Boolean } ?: base.cdpInteractionMetricsEnabled()

  override fun cxxNativeAnimatedEnabled(): Boolean =
      values["cxxNativeAnimatedEnabled"]?.let { it as Boolean } ?: base.cxxNativeAnimatedEnabled()

  override fun deferPreparedLayoutReactTagsToMountAndroid(): Boolean =
      values["deferPreparedLayoutReactTagsToMountAndroid"]?.let { it as Boolean } ?: base.deferPreparedLayoutReactTagsToMountAndroid()

  override fun deferTextInputTruncationIOS(): Boolean =
      values["deferTextInputTruncationIOS"]?.let { it as Boolean } ?: base.deferTextInputTruncationIOS()

  override fun disableEarlyViewCommandExecution(): Boolean =
      values["disableEarlyViewCommandExecution"]?.let { it as Boolean } ?: base.disableEarlyViewCommandExecution()

  override fun disableIdleEventDispatchFrameCallbackRearmAndroid(): Boolean =
      values["disableIdleEventDispatchFrameCallbackRearmAndroid"]?.let { it as Boolean } ?: base.disableIdleEventDispatchFrameCallbackRearmAndroid()

  override fun disableIdleMountItemFrameCallbackRearmAndroid(): Boolean =
      values["disableIdleMountItemFrameCallbackRearmAndroid"]?.let { it as Boolean } ?: base.disableIdleMountItemFrameCallbackRearmAndroid()

  override fun disableMountItemReorderingAndroid(): Boolean =
      values["disableMountItemReorderingAndroid"]?.let { it as Boolean } ?: base.disableMountItemReorderingAndroid()

  override fun enableAccessibilityOrder(): Boolean =
      values["enableAccessibilityOrder"]?.let { it as Boolean } ?: base.enableAccessibilityOrder()

  override fun enableAccumulatedUpdatesInRawPropsAndroid(): Boolean =
      values["enableAccumulatedUpdatesInRawPropsAndroid"]?.let { it as Boolean } ?: base.enableAccumulatedUpdatesInRawPropsAndroid()

  override fun enableAliasedTextRoleInheritance(): Boolean =
      values["enableAliasedTextRoleInheritance"]?.let { it as Boolean } ?: base.enableAliasedTextRoleInheritance()

  override fun enableAsyncDiskCacheCheckInMultiSourceImageAndroid(): Boolean =
      values["enableAsyncDiskCacheCheckInMultiSourceImageAndroid"]?.let { it as Boolean } ?: base.enableAsyncDiskCacheCheckInMultiSourceImageAndroid()

  override fun enableBridgelessArchitecture(): Boolean =
      values["enableBridgelessArchitecture"]?.let { it as Boolean } ?: base.enableBridgelessArchitecture()

  override fun enableCppPropsIteratorSetter(): Boolean =
      values["enableCppPropsIteratorSetter"]?.let { it as Boolean } ?: base.enableCppPropsIteratorSetter()

  override fun enableCustomFocusSearchOnClippedElementsAndroid(): Boolean =
      values["enableCustomFocusSearchOnClippedElementsAndroid"]?.let { it as Boolean } ?: base.enableCustomFocusSearchOnClippedElementsAndroid()

  override fun enableDestroyShadowTreeRevisionAsync(): Boolean =
      values["enableDestroyShadowTreeRevisionAsync"]?.let { it as Boolean } ?: base.enableDestroyShadowTreeRevisionAsync()

  override fun enableDirectSubtreeMutations(): Boolean =
      values["enableDirectSubtreeMutations"]?.let { it as Boolean } ?: base.enableDirectSubtreeMutations()

  override fun enableDoubleMeasurementFixAndroid(): Boolean =
      values["enableDoubleMeasurementFixAndroid"]?.let { it as Boolean } ?: base.enableDoubleMeasurementFixAndroid()

  override fun enableEagerRootViewAttachment(): Boolean =
      values["enableEagerRootViewAttachment"]?.let { it as Boolean } ?: base.enableEagerRootViewAttachment()

  override fun enableExclusivePropsUpdateAndroid(): Boolean =
      values["enableExclusivePropsUpdateAndroid"]?.let { it as Boolean } ?: base.enableExclusivePropsUpdateAndroid()

  override fun enableFabricCommitBranching(): Boolean =
      values["enableFabricCommitBranching"]?.let { it as Boolean } ?: base.enableFabricCommitBranching()

  override fun enableFabricCommitBranchingMergeOnMainThread(): Boolean =
      values["enableFabricCommitBranchingMergeOnMainThread"]?.let { it as Boolean } ?: base.enableFabricCommitBranchingMergeOnMainThread()

  override fun enableFabricLogs(): Boolean =
      values["enableFabricLogs"]?.let { it as Boolean } ?: base.enableFabricLogs()

  override fun enableFlexboxAutoMinSizeInStrictMode(): Boolean =
      values["enableFlexboxAutoMinSizeInStrictMode"]?.let { it as Boolean } ?: base.enableFlexboxAutoMinSizeInStrictMode()

  override fun enableFlushSync(): Boolean =
      values["enableFlushSync"]?.let { it as Boolean } ?: base.enableFlushSync()

  override fun enableFollowUpMountItemDispatchAndroid(): Boolean =
      values["enableFollowUpMountItemDispatchAndroid"]?.let { it as Boolean } ?: base.enableFollowUpMountItemDispatchAndroid()

  override fun enableIOSCompressedTextFrameAdjustment(): Boolean =
      values["enableIOSCompressedTextFrameAdjustment"]?.let { it as Boolean } ?: base.enableIOSCompressedTextFrameAdjustment()

  override fun enableIOSTextBaselineOffsetPerLine(): Boolean =
      values["enableIOSTextBaselineOffsetPerLine"]?.let { it as Boolean } ?: base.enableIOSTextBaselineOffsetPerLine()

  override fun enableIOSViewClipToPaddingBox(): Boolean =
      values["enableIOSViewClipToPaddingBox"]?.let { it as Boolean } ?: base.enableIOSViewClipToPaddingBox()

  override fun enableImagePrefetchingAndroid(): Boolean =
      values["enableImagePrefetchingAndroid"]?.let { it as Boolean } ?: base.enableImagePrefetchingAndroid()

  override fun enableImagePrepareForDisplayIOS(): Boolean =
      values["enableImagePrepareForDisplayIOS"]?.let { it as Boolean } ?: base.enableImagePrepareForDisplayIOS()

  override fun enableImageTransparentTintColor(): Boolean =
      values["enableImageTransparentTintColor"]?.let { it as Boolean } ?: base.enableImageTransparentTintColor()

  override fun enableImmediateUpdateModeForContentOffsetChanges(): Boolean =
      values["enableImmediateUpdateModeForContentOffsetChanges"]?.let { it as Boolean } ?: base.enableImmediateUpdateModeForContentOffsetChanges()

  override fun enableImmediateUpdateModeForScrollContentView(): Boolean =
      values["enableImmediateUpdateModeForScrollContentView"]?.let { it as Boolean } ?: base.enableImmediateUpdateModeForScrollContentView()

  override fun enableImperativeEvents(): Boolean =
      values["enableImperativeEvents"]?.let { it as Boolean } ?: base.enableImperativeEvents()

  override fun enableImperativeFocus(): Boolean =
      values["enableImperativeFocus"]?.let { it as Boolean } ?: base.enableImperativeFocus()

  override fun enableInteractableResponderViews(): Boolean =
      values["enableInteractableResponderViews"]?.let { it as Boolean } ?: base.enableInteractableResponderViews()

  override fun enableInteractiveInlineButtons(): Boolean =
      values["enableInteractiveInlineButtons"]?.let { it as Boolean } ?: base.enableInteractiveInlineButtons()

  override fun enableInteropViewManagerClassLookUpOptimizationIOS(): Boolean =
      values["enableInteropViewManagerClassLookUpOptimizationIOS"]?.let { it as Boolean } ?: base.enableInteropViewManagerClassLookUpOptimizationIOS()

  override fun enableIntersectionObserverByDefault(): Boolean =
      values["enableIntersectionObserverByDefault"]?.let { it as Boolean } ?: base.enableIntersectionObserverByDefault()

  override fun enableKeyEvents(): Boolean =
      values["enableKeyEvents"]?.let { it as Boolean } ?: base.enableKeyEvents()

  override fun enableLayoutAnimationsOnAndroid(): Boolean =
      values["enableLayoutAnimationsOnAndroid"]?.let { it as Boolean } ?: base.enableLayoutAnimationsOnAndroid()

  override fun enableLayoutAnimationsOnIOS(): Boolean =
      values["enableLayoutAnimationsOnIOS"]?.let { it as Boolean } ?: base.enableLayoutAnimationsOnIOS()

  override fun enableModuleArgumentNSNullConversionIOS(): Boolean =
      values["enableModuleArgumentNSNullConversionIOS"]?.let { it as Boolean } ?: base.enableModuleArgumentNSNullConversionIOS()

  override fun enableMountingCoordinatorPullModelAndroid(): Boolean =
      values["enableMountingCoordinatorPullModelAndroid"]?.let { it as Boolean } ?: base.enableMountingCoordinatorPullModelAndroid()

  override fun enableMutationObserverByDefault(): Boolean =
      values["enableMutationObserverByDefault"]?.let { it as Boolean } ?: base.enableMutationObserverByDefault()

  override fun enableNativeCSSParsing(): Boolean =
      values["enableNativeCSSParsing"]?.let { it as Boolean } ?: base.enableNativeCSSParsing()

  override fun enablePreallocatedPropsDiffOnInsertAndroid(): Boolean =
      values["enablePreallocatedPropsDiffOnInsertAndroid"]?.let { it as Boolean } ?: base.enablePreallocatedPropsDiffOnInsertAndroid()

  override fun enablePreparedTextLayout(): Boolean =
      values["enablePreparedTextLayout"]?.let { it as Boolean } ?: base.enablePreparedTextLayout()

  override fun enablePropsUpdateReconciliationAndroid(): Boolean =
      values["enablePropsUpdateReconciliationAndroid"]?.let { it as Boolean } ?: base.enablePropsUpdateReconciliationAndroid()

  override fun enableResizeObserverByDefault(): Boolean =
      values["enableResizeObserverByDefault"]?.let { it as Boolean } ?: base.enableResizeObserverByDefault()

  override fun enableSwiftUIBasedFilters(): Boolean =
      values["enableSwiftUIBasedFilters"]?.let { it as Boolean } ?: base.enableSwiftUIBasedFilters()

  override fun enableViewCulling(): Boolean =
      values["enableViewCulling"]?.let { it as Boolean } ?: base.enableViewCulling()

  override fun enableViewRecycling(): Boolean =
      values["enableViewRecycling"]?.let { it as Boolean } ?: base.enableViewRecycling()

  override fun enableViewRecyclingForImage(): Boolean =
      values["enableViewRecyclingForImage"]?.let { it as Boolean } ?: base.enableViewRecyclingForImage()

  override fun enableViewRecyclingForScrollView(): Boolean =
      values["enableViewRecyclingForScrollView"]?.let { it as Boolean } ?: base.enableViewRecyclingForScrollView()

  override fun enableViewRecyclingForText(): Boolean =
      values["enableViewRecyclingForText"]?.let { it as Boolean } ?: base.enableViewRecyclingForText()

  override fun enableViewRecyclingForView(): Boolean =
      values["enableViewRecyclingForView"]?.let { it as Boolean } ?: base.enableViewRecyclingForView()

  override fun enableVirtualViewContainerStateExperimental(): Boolean =
      values["enableVirtualViewContainerStateExperimental"]?.let { it as Boolean } ?: base.enableVirtualViewContainerStateExperimental()

  override fun fixBorderlessRippleAndroid(): Boolean =
      values["fixBorderlessRippleAndroid"]?.let { it as Boolean } ?: base.fixBorderlessRippleAndroid()

  override fun fixMappingOfEventPrioritiesBetweenFabricAndReact(): Boolean =
      values["fixMappingOfEventPrioritiesBetweenFabricAndReact"]?.let { it as Boolean } ?: base.fixMappingOfEventPrioritiesBetweenFabricAndReact()

  override fun fixMultilineContentJumpAndroid(): Boolean =
      values["fixMultilineContentJumpAndroid"]?.let { it as Boolean } ?: base.fixMultilineContentJumpAndroid()

  override fun fixProgrammaticScrollMomentumEventsIOS(): Boolean =
      values["fixProgrammaticScrollMomentumEventsIOS"]?.let { it as Boolean } ?: base.fixProgrammaticScrollMomentumEventsIOS()

  override fun fixTextInlineViewLineHeight(): Boolean =
      values["fixTextInlineViewLineHeight"]?.let { it as Boolean } ?: base.fixTextInlineViewLineHeight()

  override fun fixTextLayoutOnPixelDensityChange(): Boolean =
      values["fixTextLayoutOnPixelDensityChange"]?.let { it as Boolean } ?: base.fixTextLayoutOnPixelDensityChange()

  override fun fixYogaFlexBasisFitContentInMainAxis(): Boolean =
      values["fixYogaFlexBasisFitContentInMainAxis"]?.let { it as Boolean } ?: base.fixYogaFlexBasisFitContentInMainAxis()

  override fun fuseboxAssertSingleHostState(): Boolean =
      values["fuseboxAssertSingleHostState"]?.let { it as Boolean } ?: base.fuseboxAssertSingleHostState()

  override fun fuseboxEnabledRelease(): Boolean =
      values["fuseboxEnabledRelease"]?.let { it as Boolean } ?: base.fuseboxEnabledRelease()

  override fun fuseboxFrameRecordingEnabled(): Boolean =
      values["fuseboxFrameRecordingEnabled"]?.let { it as Boolean } ?: base.fuseboxFrameRecordingEnabled()

  override fun fuseboxScreenshotCaptureEnabled(): Boolean =
      values["fuseboxScreenshotCaptureEnabled"]?.let { it as Boolean } ?: base.fuseboxScreenshotCaptureEnabled()

  override fun fuseboxWebSocketEventsEnabled(): Boolean =
      values["fuseboxWebSocketEventsEnabled"]?.let { it as Boolean } ?: base.fuseboxWebSocketEventsEnabled()

  override fun keepTimersRunningWhileHostPausedAndroid(): Boolean =
      values["keepTimersRunningWhileHostPausedAndroid"]?.let { it as Boolean } ?: base.keepTimersRunningWhileHostPausedAndroid()

  override fun optimizedAnimatedPropUpdates(): Boolean =
      values["optimizedAnimatedPropUpdates"]?.let { it as Boolean } ?: base.optimizedAnimatedPropUpdates()

  override fun overrideBySynchronousMountPropsAtMountingAndroid(): Boolean =
      values["overrideBySynchronousMountPropsAtMountingAndroid"]?.let { it as Boolean } ?: base.overrideBySynchronousMountPropsAtMountingAndroid()

  override fun perfIssuesEnabled(): Boolean =
      values["perfIssuesEnabled"]?.let { it as Boolean } ?: base.perfIssuesEnabled()

  override fun perfMonitorV2Enabled(): Boolean =
      values["perfMonitorV2Enabled"]?.let { it as Boolean } ?: base.perfMonitorV2Enabled()

  override fun preparedTextCacheSize(): Double =
      values["preparedTextCacheSize"]?.let { (it as Number).toDouble() } ?: base.preparedTextCacheSize()

  override fun preventShadowTreeCommitExhaustion(): Boolean =
      values["preventShadowTreeCommitExhaustion"]?.let { it as Boolean } ?: base.preventShadowTreeCommitExhaustion()

  override fun redBoxV2Android(): Boolean =
      values["redBoxV2Android"]?.let { it as Boolean } ?: base.redBoxV2Android()

  override fun redBoxV2IOS(): Boolean =
      values["redBoxV2IOS"]?.let { it as Boolean } ?: base.redBoxV2IOS()

  override fun shouldPressibilityUseW3CPointerEventsForHover(): Boolean =
      values["shouldPressibilityUseW3CPointerEventsForHover"]?.let { it as Boolean } ?: base.shouldPressibilityUseW3CPointerEventsForHover()

  override fun shouldTriggerResponderTransferOnScrollAndroid(): Boolean =
      values["shouldTriggerResponderTransferOnScrollAndroid"]?.let { it as Boolean } ?: base.shouldTriggerResponderTransferOnScrollAndroid()

  override fun skipActivityIdentityAssertionOnHostPause(): Boolean =
      values["skipActivityIdentityAssertionOnHostPause"]?.let { it as Boolean } ?: base.skipActivityIdentityAssertionOnHostPause()

  override fun skipNativePropsForViewManagerWithDelegateAndroid(): Boolean =
      values["skipNativePropsForViewManagerWithDelegateAndroid"]?.let { it as Boolean } ?: base.skipNativePropsForViewManagerWithDelegateAndroid()

  override fun skipUnchangedChildrenInDifferentiator(): Boolean =
      values["skipUnchangedChildrenInDifferentiator"]?.let { it as Boolean } ?: base.skipUnchangedChildrenInDifferentiator()

  override fun skipUnhandledImageLoadEventsAndroid(): Boolean =
      values["skipUnhandledImageLoadEventsAndroid"]?.let { it as Boolean } ?: base.skipUnhandledImageLoadEventsAndroid()

  override fun syncAndroidClipBoundsWithOverflow(): Boolean =
      values["syncAndroidClipBoundsWithOverflow"]?.let { it as Boolean } ?: base.syncAndroidClipBoundsWithOverflow()

  override fun traceTurboModulePromiseRejectionsOnAndroid(): Boolean =
      values["traceTurboModulePromiseRejectionsOnAndroid"]?.let { it as Boolean } ?: base.traceTurboModulePromiseRejectionsOnAndroid()

  override fun updateRuntimeShadowNodeReferencesOnCommit(): Boolean =
      values["updateRuntimeShadowNodeReferencesOnCommit"]?.let { it as Boolean } ?: base.updateRuntimeShadowNodeReferencesOnCommit()

  override fun updateRuntimeShadowNodeReferencesOnCommitThread(): Boolean =
      values["updateRuntimeShadowNodeReferencesOnCommitThread"]?.let { it as Boolean } ?: base.updateRuntimeShadowNodeReferencesOnCommitThread()

  override fun useFabricInterop(): Boolean =
      values["useFabricInterop"]?.let { it as Boolean } ?: base.useFabricInterop()

  override fun useNativeViewConfigsInBridgelessMode(): Boolean =
      values["useNativeViewConfigsInBridgelessMode"]?.let { it as Boolean } ?: base.useNativeViewConfigsInBridgelessMode()

  override fun useNestedScrollViewAndroid(): Boolean =
      values["useNestedScrollViewAndroid"]?.let { it as Boolean } ?: base.useNestedScrollViewAndroid()

  override fun useSharedAnimatedBackend(): Boolean =
      values["useSharedAnimatedBackend"]?.let { it as Boolean } ?: base.useSharedAnimatedBackend()

  override fun useTraitHiddenOnAndroid(): Boolean =
      values["useTraitHiddenOnAndroid"]?.let { it as Boolean } ?: base.useTraitHiddenOnAndroid()

  override fun useTurboModuleInterop(): Boolean =
      values["useTurboModuleInterop"]?.let { it as Boolean } ?: base.useTurboModuleInterop()

  override fun useWindowDensityForDisplayMetricsAndroid(): Boolean =
      values["useWindowDensityForDisplayMetricsAndroid"]?.let { it as Boolean } ?: base.useWindowDensityForDisplayMetricsAndroid()

  override fun viewCullingOutsetRatio(): Double =
      values["viewCullingOutsetRatio"]?.let { (it as Number).toDouble() } ?: base.viewCullingOutsetRatio()

  override fun viewTransitionEnabled(): Boolean =
      values["viewTransitionEnabled"]?.let { it as Boolean } ?: base.viewTransitionEnabled()

  override fun viewTransitionUseHardwareBitmapAndroid(): Boolean =
      values["viewTransitionUseHardwareBitmapAndroid"]?.let { it as Boolean } ?: base.viewTransitionUseHardwareBitmapAndroid()

  override fun virtualViewPrerenderRatio(): Double =
      values["virtualViewPrerenderRatio"]?.let { (it as Number).toDouble() } ?: base.virtualViewPrerenderRatio()

  private companion object {
    private val flagTypes: Map<String, KClass<*>> =
        mapOf(
            "commonTestFlag" to Boolean::class,
            "cdpInteractionMetricsEnabled" to Boolean::class,
            "cxxNativeAnimatedEnabled" to Boolean::class,
            "deferPreparedLayoutReactTagsToMountAndroid" to Boolean::class,
            "deferTextInputTruncationIOS" to Boolean::class,
            "disableEarlyViewCommandExecution" to Boolean::class,
            "disableIdleEventDispatchFrameCallbackRearmAndroid" to Boolean::class,
            "disableIdleMountItemFrameCallbackRearmAndroid" to Boolean::class,
            "disableMountItemReorderingAndroid" to Boolean::class,
            "enableAccessibilityOrder" to Boolean::class,
            "enableAccumulatedUpdatesInRawPropsAndroid" to Boolean::class,
            "enableAliasedTextRoleInheritance" to Boolean::class,
            "enableAsyncDiskCacheCheckInMultiSourceImageAndroid" to Boolean::class,
            "enableBridgelessArchitecture" to Boolean::class,
            "enableCppPropsIteratorSetter" to Boolean::class,
            "enableCustomFocusSearchOnClippedElementsAndroid" to Boolean::class,
            "enableDestroyShadowTreeRevisionAsync" to Boolean::class,
            "enableDirectSubtreeMutations" to Boolean::class,
            "enableDoubleMeasurementFixAndroid" to Boolean::class,
            "enableEagerRootViewAttachment" to Boolean::class,
            "enableExclusivePropsUpdateAndroid" to Boolean::class,
            "enableFabricCommitBranching" to Boolean::class,
            "enableFabricCommitBranchingMergeOnMainThread" to Boolean::class,
            "enableFabricLogs" to Boolean::class,
            "enableFlexboxAutoMinSizeInStrictMode" to Boolean::class,
            "enableFlushSync" to Boolean::class,
            "enableFollowUpMountItemDispatchAndroid" to Boolean::class,
            "enableIOSCompressedTextFrameAdjustment" to Boolean::class,
            "enableIOSTextBaselineOffsetPerLine" to Boolean::class,
            "enableIOSViewClipToPaddingBox" to Boolean::class,
            "enableImagePrefetchingAndroid" to Boolean::class,
            "enableImagePrepareForDisplayIOS" to Boolean::class,
            "enableImageTransparentTintColor" to Boolean::class,
            "enableImmediateUpdateModeForContentOffsetChanges" to Boolean::class,
            "enableImmediateUpdateModeForScrollContentView" to Boolean::class,
            "enableImperativeEvents" to Boolean::class,
            "enableImperativeFocus" to Boolean::class,
            "enableInteractableResponderViews" to Boolean::class,
            "enableInteractiveInlineButtons" to Boolean::class,
            "enableInteropViewManagerClassLookUpOptimizationIOS" to Boolean::class,
            "enableIntersectionObserverByDefault" to Boolean::class,
            "enableKeyEvents" to Boolean::class,
            "enableLayoutAnimationsOnAndroid" to Boolean::class,
            "enableLayoutAnimationsOnIOS" to Boolean::class,
            "enableModuleArgumentNSNullConversionIOS" to Boolean::class,
            "enableMountingCoordinatorPullModelAndroid" to Boolean::class,
            "enableMutationObserverByDefault" to Boolean::class,
            "enableNativeCSSParsing" to Boolean::class,
            "enablePreallocatedPropsDiffOnInsertAndroid" to Boolean::class,
            "enablePreparedTextLayout" to Boolean::class,
            "enablePropsUpdateReconciliationAndroid" to Boolean::class,
            "enableResizeObserverByDefault" to Boolean::class,
            "enableSwiftUIBasedFilters" to Boolean::class,
            "enableViewCulling" to Boolean::class,
            "enableViewRecycling" to Boolean::class,
            "enableViewRecyclingForImage" to Boolean::class,
            "enableViewRecyclingForScrollView" to Boolean::class,
            "enableViewRecyclingForText" to Boolean::class,
            "enableViewRecyclingForView" to Boolean::class,
            "enableVirtualViewContainerStateExperimental" to Boolean::class,
            "fixBorderlessRippleAndroid" to Boolean::class,
            "fixMappingOfEventPrioritiesBetweenFabricAndReact" to Boolean::class,
            "fixMultilineContentJumpAndroid" to Boolean::class,
            "fixProgrammaticScrollMomentumEventsIOS" to Boolean::class,
            "fixTextInlineViewLineHeight" to Boolean::class,
            "fixTextLayoutOnPixelDensityChange" to Boolean::class,
            "fixYogaFlexBasisFitContentInMainAxis" to Boolean::class,
            "fuseboxAssertSingleHostState" to Boolean::class,
            "fuseboxEnabledRelease" to Boolean::class,
            "fuseboxFrameRecordingEnabled" to Boolean::class,
            "fuseboxScreenshotCaptureEnabled" to Boolean::class,
            "fuseboxWebSocketEventsEnabled" to Boolean::class,
            "keepTimersRunningWhileHostPausedAndroid" to Boolean::class,
            "optimizedAnimatedPropUpdates" to Boolean::class,
            "overrideBySynchronousMountPropsAtMountingAndroid" to Boolean::class,
            "perfIssuesEnabled" to Boolean::class,
            "perfMonitorV2Enabled" to Boolean::class,
            "preparedTextCacheSize" to Number::class,
            "preventShadowTreeCommitExhaustion" to Boolean::class,
            "redBoxV2Android" to Boolean::class,
            "redBoxV2IOS" to Boolean::class,
            "shouldPressibilityUseW3CPointerEventsForHover" to Boolean::class,
            "shouldTriggerResponderTransferOnScrollAndroid" to Boolean::class,
            "skipActivityIdentityAssertionOnHostPause" to Boolean::class,
            "skipNativePropsForViewManagerWithDelegateAndroid" to Boolean::class,
            "skipUnchangedChildrenInDifferentiator" to Boolean::class,
            "skipUnhandledImageLoadEventsAndroid" to Boolean::class,
            "syncAndroidClipBoundsWithOverflow" to Boolean::class,
            "traceTurboModulePromiseRejectionsOnAndroid" to Boolean::class,
            "updateRuntimeShadowNodeReferencesOnCommit" to Boolean::class,
            "updateRuntimeShadowNodeReferencesOnCommitThread" to Boolean::class,
            "useFabricInterop" to Boolean::class,
            "useNativeViewConfigsInBridgelessMode" to Boolean::class,
            "useNestedScrollViewAndroid" to Boolean::class,
            "useSharedAnimatedBackend" to Boolean::class,
            "useTraitHiddenOnAndroid" to Boolean::class,
            "useTurboModuleInterop" to Boolean::class,
            "useWindowDensityForDisplayMetricsAndroid" to Boolean::class,
            "viewCullingOutsetRatio" to Number::class,
            "viewTransitionEnabled" to Boolean::class,
            "viewTransitionUseHardwareBitmapAndroid" to Boolean::class,
            "virtualViewPrerenderRatio" to Number::class,
        )

    private val jsOnlyFlagTypes: Map<String, KClass<*>> =
        mapOf(
            "jsOnlyTestFlag" to Boolean::class,
            "animatedDeferStartOfTimingAnimations" to Boolean::class,
            "animatedForceNativeDriver" to Boolean::class,
            "animatedKeepListenersOnDetach" to Boolean::class,
            "animatedShouldSyncValueBeforeStartCallback" to Boolean::class,
            "deferFlatListFocusChangeRenderUpdate" to Boolean::class,
            "delayPressInInScrollView" to Boolean::class,
            "enableStableFabricTextIdentity" to Boolean::class,
            "externalElementInspectionEnabled" to Boolean::class,
            "fixCrossOrientationNestedListViewability" to Boolean::class,
            "fixVirtualizeListCollapseWindowSize" to Boolean::class,
            "isLayoutAnimationEnabled" to Boolean::class,
            "shouldUseAnimatedObjectForTransform" to Boolean::class,
            "shouldUseRemoveClippedSubviewsAsDefaultOnIOS" to Boolean::class,
            "shouldUseSetNativePropsInFabric" to Boolean::class,
        )
  }
}
