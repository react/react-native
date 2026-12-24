/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @generated SignedSource<<b892227a6eea029b30132ea66f3a8486>>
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

internal class ReactNativeFeatureFlagsCxxAccessor : ReactNativeFeatureFlagsAccessor {
  private var commonTestFlagCache: Boolean? = null
  private var cdpInteractionMetricsEnabledCache: Boolean? = null
  private var deferModalDialogShowAndroidCache: Boolean? = null
  private var deferPreparedLayoutReactTagsToMountAndroidCache: Boolean? = null
  private var deferTextInputTruncationIOSCache: Boolean? = null
  private var disableEarlyViewCommandExecutionCache: Boolean? = null
  private var disableIdleEventDispatchFrameCallbackRearmAndroidCache: Boolean? = null
  private var disableIdleMountItemFrameCallbackRearmAndroidCache: Boolean? = null
  private var disableMountItemReorderingAndroidCache: Boolean? = null
  private var enableAccessibilityOrderCache: Boolean? = null
  private var enableAccumulatedUpdatesInRawPropsAndroidCache: Boolean? = null
  private var enableAliasedTextRoleInheritanceCache: Boolean? = null
  private var enableAnimatedTransformsInLayoutQueriesCache: Boolean? = null
  private var enableAsyncDiskCacheCheckInMultiSourceImageAndroidCache: Boolean? = null
  private var enableBridgelessArchitectureCache: Boolean? = null
  private var enableCppPropsIteratorSetterCache: Boolean? = null
  private var enableCustomFocusSearchOnClippedElementsAndroidCache: Boolean? = null
  private var enableDestroyShadowTreeRevisionAsyncCache: Boolean? = null
  private var enableDirectSubtreeMutationsCache: Boolean? = null
  private var enableDoubleMeasurementFixAndroidCache: Boolean? = null
  private var enableEagerRootViewAttachmentCache: Boolean? = null
  private var enableExclusivePropsUpdateAndroidCache: Boolean? = null
  private var enableFabricCommitBranchingCache: Boolean? = null
  private var enableFabricCommitBranchingMergeOnMainThreadCache: Boolean? = null
  private var enableFabricLogsCache: Boolean? = null
  private var enableFlexItemPercentMinMaxAgainstContainerInStrictModeCache: Boolean? = null
  private var enableFlexboxAutoMinSizeInStrictModeCache: Boolean? = null
  private var enableFlushSyncCache: Boolean? = null
  private var enableFollowUpMountItemDispatchAndroidCache: Boolean? = null
  private var enableIOSCompressedTextFrameAdjustmentCache: Boolean? = null
  private var enableIOSTextBaselineOffsetPerLineCache: Boolean? = null
  private var enableIOSTextStorageWithoutNotificationsCache: Boolean? = null
  private var enableIOSViewClipToPaddingBoxCache: Boolean? = null
  private var enableIOSViewNativeUniformBorderCache: Boolean? = null
  private var enableIdleTimerStopAndroidCache: Boolean? = null
  private var enableImagePrefetchingAndroidCache: Boolean? = null
  private var enableImagePrepareForDisplayIOSCache: Boolean? = null
  private var enableImageTransparentTintColorCache: Boolean? = null
  private var enableImmediateUpdateModeForContentOffsetChangesCache: Boolean? = null
  private var enableImmediateUpdateModeForScrollContentViewCache: Boolean? = null
  private var enableImperativeEventsCache: Boolean? = null
  private var enableImperativeFocusCache: Boolean? = null
  private var enableInteractableResponderViewsCache: Boolean? = null
  private var enableInteractiveInlineButtonsCache: Boolean? = null
  private var enableInteropViewManagerClassLookUpOptimizationIOSCache: Boolean? = null
  private var enableIntersectionObserverByDefaultCache: Boolean? = null
  private var enableKeyEventsCache: Boolean? = null
  private var enableLayoutAnimationsOnAndroidCache: Boolean? = null
  private var enableLayoutAnimationsOnIOSCache: Boolean? = null
  private var enableModuleArgumentNSNullConversionIOSCache: Boolean? = null
  private var enableMountingCoordinatorPullModelAndroidCache: Boolean? = null
  private var enableMutationObserverByDefaultCache: Boolean? = null
  private var enableNativeCSSParsingCache: Boolean? = null
  private var enableNetworkImageResizingAndroidCache: Boolean? = null
  private var enablePercentHeightAgainstDefiniteOwnerInStrictModeCache: Boolean? = null
  private var enablePreallocatedPropsDiffOnInsertAndroidCache: Boolean? = null
  private var enablePreparedTextAccessibilityCharacterLocationsCache: Boolean? = null
  private var enablePreparedTextLayoutCache: Boolean? = null
  private var enablePropsUpdateReconciliationAndroidCache: Boolean? = null
  private var enableResizeObserverByDefaultCache: Boolean? = null
  private var enableSwiftUIBasedFiltersCache: Boolean? = null
  private var enableTimerSleepAndroidCache: Boolean? = null
  private var enableViewCullingCache: Boolean? = null
  private var enableViewRecyclingCache: Boolean? = null
  private var enableViewRecyclingForImageCache: Boolean? = null
  private var enableViewRecyclingForScrollViewCache: Boolean? = null
  private var enableViewRecyclingForTextCache: Boolean? = null
  private var enableViewRecyclingForViewCache: Boolean? = null
  private var enableVirtualViewContainerStateExperimentalCache: Boolean? = null
  private var fixBorderlessRippleAndroidCache: Boolean? = null
  private var fixMappingOfEventPrioritiesBetweenFabricAndReactCache: Boolean? = null
  private var fixMultilineContentJumpAndroidCache: Boolean? = null
  private var fixProgrammaticScrollMomentumEventsIOSCache: Boolean? = null
  private var fixTextInlineViewLineHeightCache: Boolean? = null
  private var fixTextLayoutOnPixelDensityChangeCache: Boolean? = null
  private var fixYogaFlexBasisFitContentInMainAxisCache: Boolean? = null
  private var fuseboxAssertSingleHostStateCache: Boolean? = null
  private var fuseboxEnabledReleaseCache: Boolean? = null
  private var fuseboxFrameRecordingEnabledCache: Boolean? = null
  private var fuseboxScreenshotCaptureEnabledCache: Boolean? = null
  private var fuseboxWebSocketEventsEnabledCache: Boolean? = null
  private var keepTimersRunningWhileHostPausedAndroidCache: Boolean? = null
  private var optimizedAnimatedPropUpdatesCache: Boolean? = null
  private var overrideBySynchronousMountPropsAtMountingAndroidCache: Boolean? = null
  private var perfIssuesEnabledCache: Boolean? = null
  private var perfMonitorV2EnabledCache: Boolean? = null
  private var preparedTextCacheSizeCache: Double? = null
  private var preventShadowTreeCommitExhaustionCache: Boolean? = null
  private var redBoxV2AndroidCache: Boolean? = null
  private var redBoxV2IOSCache: Boolean? = null
  private var serializeModalPresentationIOSCache: Boolean? = null
  private var shouldPressibilityUseW3CPointerEventsForHoverCache: Boolean? = null
  private var shouldTriggerResponderTransferOnScrollAndroidCache: Boolean? = null
  private var skipActivityIdentityAssertionOnHostPauseCache: Boolean? = null
  private var skipIdenticalTextInputStateUpdatesAndroidCache: Boolean? = null
  private var skipNativePropsForViewManagerWithDelegateAndroidCache: Boolean? = null
  private var skipUnchangedChildrenInDifferentiatorCache: Boolean? = null
  private var skipUnhandledImageLoadEventsAndroidCache: Boolean? = null
  private var syncAndroidClipBoundsWithOverflowCache: Boolean? = null
  private var traceTurboModulePromiseRejectionsOnAndroidCache: Boolean? = null
  private var updateRuntimeShadowNodeReferencesOnCommitCache: Boolean? = null
  private var updateRuntimeShadowNodeReferencesOnCommitThreadCache: Boolean? = null
  private var useFabricInteropCache: Boolean? = null
  private var useJavaPreparedLayoutCacheAndroidCache: Boolean? = null
  private var useNativeViewConfigsInBridgelessModeCache: Boolean? = null
  private var useNestedScrollViewAndroidCache: Boolean? = null
  private var useSharedAnimatedBackendCache: Boolean? = null
  private var useTraitHiddenOnAndroidCache: Boolean? = null
  private var useTurboModuleInteropCache: Boolean? = null
  private var useWindowDensityForDisplayMetricsAndroidCache: Boolean? = null
  private var viewCullingOutsetRatioCache: Double? = null
  private var viewTransitionEnabledCache: Boolean? = null
  private var viewTransitionUseHardwareBitmapAndroidCache: Boolean? = null
  private var virtualViewPrerenderRatioCache: Double? = null

  override fun commonTestFlag(): Boolean {
    var cached = commonTestFlagCache
    if (cached == null) {
      cached = ReactNativeFeatureFlagsCxxInterop.commonTestFlag()
      commonTestFlagCache = cached
    }
    return cached
  }

  override fun cdpInteractionMetricsEnabled(): Boolean {
    var cached = cdpInteractionMetricsEnabledCache
    if (cached == null) {
      cached = ReactNativeFeatureFlagsCxxInterop.cdpInteractionMetricsEnabled()
      cdpInteractionMetricsEnabledCache = cached
    }
    return cached
  }

  override fun deferModalDialogShowAndroid(): Boolean {
    var cached = deferModalDialogShowAndroidCache
    if (cached == null) {
      cached = ReactNativeFeatureFlagsCxxInterop.deferModalDialogShowAndroid()
      deferModalDialogShowAndroidCache = cached
    }
    return cached
  }

  override fun deferPreparedLayoutReactTagsToMountAndroid(): Boolean {
    var cached = deferPreparedLayoutReactTagsToMountAndroidCache
    if (cached == null) {
      cached = ReactNativeFeatureFlagsCxxInterop.deferPreparedLayoutReactTagsToMountAndroid()
      deferPreparedLayoutReactTagsToMountAndroidCache = cached
    }
    return cached
  }

  override fun deferTextInputTruncationIOS(): Boolean {
    var cached = deferTextInputTruncationIOSCache
    if (cached == null) {
      cached = ReactNativeFeatureFlagsCxxInterop.deferTextInputTruncationIOS()
      deferTextInputTruncationIOSCache = cached
    }
    return cached
  }

  override fun disableEarlyViewCommandExecution(): Boolean {
    var cached = disableEarlyViewCommandExecutionCache
    if (cached == null) {
      cached = ReactNativeFeatureFlagsCxxInterop.disableEarlyViewCommandExecution()
      disableEarlyViewCommandExecutionCache = cached
    }
    return cached
  }

  override fun disableIdleEventDispatchFrameCallbackRearmAndroid(): Boolean {
    var cached = disableIdleEventDispatchFrameCallbackRearmAndroidCache
    if (cached == null) {
      cached = ReactNativeFeatureFlagsCxxInterop.disableIdleEventDispatchFrameCallbackRearmAndroid()
      disableIdleEventDispatchFrameCallbackRearmAndroidCache = cached
    }
    return cached
  }

  override fun disableIdleMountItemFrameCallbackRearmAndroid(): Boolean {
    var cached = disableIdleMountItemFrameCallbackRearmAndroidCache
    if (cached == null) {
      cached = ReactNativeFeatureFlagsCxxInterop.disableIdleMountItemFrameCallbackRearmAndroid()
      disableIdleMountItemFrameCallbackRearmAndroidCache = cached
    }
    return cached
  }

  override fun disableMountItemReorderingAndroid(): Boolean {
    var cached = disableMountItemReorderingAndroidCache
    if (cached == null) {
      cached = ReactNativeFeatureFlagsCxxInterop.disableMountItemReorderingAndroid()
      disableMountItemReorderingAndroidCache = cached
    }
    return cached
  }

  override fun enableAccessibilityOrder(): Boolean {
    var cached = enableAccessibilityOrderCache
    if (cached == null) {
      cached = ReactNativeFeatureFlagsCxxInterop.enableAccessibilityOrder()
      enableAccessibilityOrderCache = cached
    }
    return cached
  }

  override fun enableAccumulatedUpdatesInRawPropsAndroid(): Boolean {
    var cached = enableAccumulatedUpdatesInRawPropsAndroidCache
    if (cached == null) {
      cached = ReactNativeFeatureFlagsCxxInterop.enableAccumulatedUpdatesInRawPropsAndroid()
      enableAccumulatedUpdatesInRawPropsAndroidCache = cached
    }
    return cached
  }

  override fun enableAliasedTextRoleInheritance(): Boolean {
    var cached = enableAliasedTextRoleInheritanceCache
    if (cached == null) {
      cached = ReactNativeFeatureFlagsCxxInterop.enableAliasedTextRoleInheritance()
      enableAliasedTextRoleInheritanceCache = cached
    }
    return cached
  }

  override fun enableAnimatedTransformsInLayoutQueries(): Boolean {
    var cached = enableAnimatedTransformsInLayoutQueriesCache
    if (cached == null) {
      cached = ReactNativeFeatureFlagsCxxInterop.enableAnimatedTransformsInLayoutQueries()
      enableAnimatedTransformsInLayoutQueriesCache = cached
    }
    return cached
  }

  override fun enableAsyncDiskCacheCheckInMultiSourceImageAndroid(): Boolean {
    var cached = enableAsyncDiskCacheCheckInMultiSourceImageAndroidCache
    if (cached == null) {
      cached = ReactNativeFeatureFlagsCxxInterop.enableAsyncDiskCacheCheckInMultiSourceImageAndroid()
      enableAsyncDiskCacheCheckInMultiSourceImageAndroidCache = cached
    }
    return cached
  }

  override fun enableBridgelessArchitecture(): Boolean {
    var cached = enableBridgelessArchitectureCache
    if (cached == null) {
      cached = ReactNativeFeatureFlagsCxxInterop.enableBridgelessArchitecture()
      enableBridgelessArchitectureCache = cached
    }
    return cached
  }

  override fun enableCppPropsIteratorSetter(): Boolean {
    var cached = enableCppPropsIteratorSetterCache
    if (cached == null) {
      cached = ReactNativeFeatureFlagsCxxInterop.enableCppPropsIteratorSetter()
      enableCppPropsIteratorSetterCache = cached
    }
    return cached
  }

  override fun enableCustomFocusSearchOnClippedElementsAndroid(): Boolean {
    var cached = enableCustomFocusSearchOnClippedElementsAndroidCache
    if (cached == null) {
      cached = ReactNativeFeatureFlagsCxxInterop.enableCustomFocusSearchOnClippedElementsAndroid()
      enableCustomFocusSearchOnClippedElementsAndroidCache = cached
    }
    return cached
  }

  override fun enableDestroyShadowTreeRevisionAsync(): Boolean {
    var cached = enableDestroyShadowTreeRevisionAsyncCache
    if (cached == null) {
      cached = ReactNativeFeatureFlagsCxxInterop.enableDestroyShadowTreeRevisionAsync()
      enableDestroyShadowTreeRevisionAsyncCache = cached
    }
    return cached
  }

  override fun enableDirectSubtreeMutations(): Boolean {
    var cached = enableDirectSubtreeMutationsCache
    if (cached == null) {
      cached = ReactNativeFeatureFlagsCxxInterop.enableDirectSubtreeMutations()
      enableDirectSubtreeMutationsCache = cached
    }
    return cached
  }

  override fun enableDoubleMeasurementFixAndroid(): Boolean {
    var cached = enableDoubleMeasurementFixAndroidCache
    if (cached == null) {
      cached = ReactNativeFeatureFlagsCxxInterop.enableDoubleMeasurementFixAndroid()
      enableDoubleMeasurementFixAndroidCache = cached
    }
    return cached
  }

  override fun enableEagerRootViewAttachment(): Boolean {
    var cached = enableEagerRootViewAttachmentCache
    if (cached == null) {
      cached = ReactNativeFeatureFlagsCxxInterop.enableEagerRootViewAttachment()
      enableEagerRootViewAttachmentCache = cached
    }
    return cached
  }

  override fun enableExclusivePropsUpdateAndroid(): Boolean {
    var cached = enableExclusivePropsUpdateAndroidCache
    if (cached == null) {
      cached = ReactNativeFeatureFlagsCxxInterop.enableExclusivePropsUpdateAndroid()
      enableExclusivePropsUpdateAndroidCache = cached
    }
    return cached
  }

  override fun enableFabricCommitBranching(): Boolean {
    var cached = enableFabricCommitBranchingCache
    if (cached == null) {
      cached = ReactNativeFeatureFlagsCxxInterop.enableFabricCommitBranching()
      enableFabricCommitBranchingCache = cached
    }
    return cached
  }

  override fun enableFabricCommitBranchingMergeOnMainThread(): Boolean {
    var cached = enableFabricCommitBranchingMergeOnMainThreadCache
    if (cached == null) {
      cached = ReactNativeFeatureFlagsCxxInterop.enableFabricCommitBranchingMergeOnMainThread()
      enableFabricCommitBranchingMergeOnMainThreadCache = cached
    }
    return cached
  }

  override fun enableFabricLogs(): Boolean {
    var cached = enableFabricLogsCache
    if (cached == null) {
      cached = ReactNativeFeatureFlagsCxxInterop.enableFabricLogs()
      enableFabricLogsCache = cached
    }
    return cached
  }

  override fun enableFlexItemPercentMinMaxAgainstContainerInStrictMode(): Boolean {
    var cached = enableFlexItemPercentMinMaxAgainstContainerInStrictModeCache
    if (cached == null) {
      cached = ReactNativeFeatureFlagsCxxInterop.enableFlexItemPercentMinMaxAgainstContainerInStrictMode()
      enableFlexItemPercentMinMaxAgainstContainerInStrictModeCache = cached
    }
    return cached
  }

  override fun enableFlexboxAutoMinSizeInStrictMode(): Boolean {
    var cached = enableFlexboxAutoMinSizeInStrictModeCache
    if (cached == null) {
      cached = ReactNativeFeatureFlagsCxxInterop.enableFlexboxAutoMinSizeInStrictMode()
      enableFlexboxAutoMinSizeInStrictModeCache = cached
    }
    return cached
  }

  override fun enableFlushSync(): Boolean {
    var cached = enableFlushSyncCache
    if (cached == null) {
      cached = ReactNativeFeatureFlagsCxxInterop.enableFlushSync()
      enableFlushSyncCache = cached
    }
    return cached
  }

  override fun enableFollowUpMountItemDispatchAndroid(): Boolean {
    var cached = enableFollowUpMountItemDispatchAndroidCache
    if (cached == null) {
      cached = ReactNativeFeatureFlagsCxxInterop.enableFollowUpMountItemDispatchAndroid()
      enableFollowUpMountItemDispatchAndroidCache = cached
    }
    return cached
  }

  override fun enableIOSCompressedTextFrameAdjustment(): Boolean {
    var cached = enableIOSCompressedTextFrameAdjustmentCache
    if (cached == null) {
      cached = ReactNativeFeatureFlagsCxxInterop.enableIOSCompressedTextFrameAdjustment()
      enableIOSCompressedTextFrameAdjustmentCache = cached
    }
    return cached
  }

  override fun enableIOSTextBaselineOffsetPerLine(): Boolean {
    var cached = enableIOSTextBaselineOffsetPerLineCache
    if (cached == null) {
      cached = ReactNativeFeatureFlagsCxxInterop.enableIOSTextBaselineOffsetPerLine()
      enableIOSTextBaselineOffsetPerLineCache = cached
    }
    return cached
  }

  override fun enableIOSTextStorageWithoutNotifications(): Boolean {
    var cached = enableIOSTextStorageWithoutNotificationsCache
    if (cached == null) {
      cached = ReactNativeFeatureFlagsCxxInterop.enableIOSTextStorageWithoutNotifications()
      enableIOSTextStorageWithoutNotificationsCache = cached
    }
    return cached
  }

  override fun enableIOSViewClipToPaddingBox(): Boolean {
    var cached = enableIOSViewClipToPaddingBoxCache
    if (cached == null) {
      cached = ReactNativeFeatureFlagsCxxInterop.enableIOSViewClipToPaddingBox()
      enableIOSViewClipToPaddingBoxCache = cached
    }
    return cached
  }

  override fun enableIOSViewNativeUniformBorder(): Boolean {
    var cached = enableIOSViewNativeUniformBorderCache
    if (cached == null) {
      cached = ReactNativeFeatureFlagsCxxInterop.enableIOSViewNativeUniformBorder()
      enableIOSViewNativeUniformBorderCache = cached
    }
    return cached
  }

  override fun enableIdleTimerStopAndroid(): Boolean {
    var cached = enableIdleTimerStopAndroidCache
    if (cached == null) {
      cached = ReactNativeFeatureFlagsCxxInterop.enableIdleTimerStopAndroid()
      enableIdleTimerStopAndroidCache = cached
    }
    return cached
  }

  override fun enableImagePrefetchingAndroid(): Boolean {
    var cached = enableImagePrefetchingAndroidCache
    if (cached == null) {
      cached = ReactNativeFeatureFlagsCxxInterop.enableImagePrefetchingAndroid()
      enableImagePrefetchingAndroidCache = cached
    }
    return cached
  }

  override fun enableImagePrepareForDisplayIOS(): Boolean {
    var cached = enableImagePrepareForDisplayIOSCache
    if (cached == null) {
      cached = ReactNativeFeatureFlagsCxxInterop.enableImagePrepareForDisplayIOS()
      enableImagePrepareForDisplayIOSCache = cached
    }
    return cached
  }

  override fun enableImageTransparentTintColor(): Boolean {
    var cached = enableImageTransparentTintColorCache
    if (cached == null) {
      cached = ReactNativeFeatureFlagsCxxInterop.enableImageTransparentTintColor()
      enableImageTransparentTintColorCache = cached
    }
    return cached
  }

  override fun enableImmediateUpdateModeForContentOffsetChanges(): Boolean {
    var cached = enableImmediateUpdateModeForContentOffsetChangesCache
    if (cached == null) {
      cached = ReactNativeFeatureFlagsCxxInterop.enableImmediateUpdateModeForContentOffsetChanges()
      enableImmediateUpdateModeForContentOffsetChangesCache = cached
    }
    return cached
  }

  override fun enableImmediateUpdateModeForScrollContentView(): Boolean {
    var cached = enableImmediateUpdateModeForScrollContentViewCache
    if (cached == null) {
      cached = ReactNativeFeatureFlagsCxxInterop.enableImmediateUpdateModeForScrollContentView()
      enableImmediateUpdateModeForScrollContentViewCache = cached
    }
    return cached
  }

  override fun enableImperativeEvents(): Boolean {
    var cached = enableImperativeEventsCache
    if (cached == null) {
      cached = ReactNativeFeatureFlagsCxxInterop.enableImperativeEvents()
      enableImperativeEventsCache = cached
    }
    return cached
  }

  override fun enableImperativeFocus(): Boolean {
    var cached = enableImperativeFocusCache
    if (cached == null) {
      cached = ReactNativeFeatureFlagsCxxInterop.enableImperativeFocus()
      enableImperativeFocusCache = cached
    }
    return cached
  }

  override fun enableInteractableResponderViews(): Boolean {
    var cached = enableInteractableResponderViewsCache
    if (cached == null) {
      cached = ReactNativeFeatureFlagsCxxInterop.enableInteractableResponderViews()
      enableInteractableResponderViewsCache = cached
    }
    return cached
  }

  override fun enableInteractiveInlineButtons(): Boolean {
    var cached = enableInteractiveInlineButtonsCache
    if (cached == null) {
      cached = ReactNativeFeatureFlagsCxxInterop.enableInteractiveInlineButtons()
      enableInteractiveInlineButtonsCache = cached
    }
    return cached
  }

  override fun enableInteropViewManagerClassLookUpOptimizationIOS(): Boolean {
    var cached = enableInteropViewManagerClassLookUpOptimizationIOSCache
    if (cached == null) {
      cached = ReactNativeFeatureFlagsCxxInterop.enableInteropViewManagerClassLookUpOptimizationIOS()
      enableInteropViewManagerClassLookUpOptimizationIOSCache = cached
    }
    return cached
  }

  override fun enableIntersectionObserverByDefault(): Boolean {
    var cached = enableIntersectionObserverByDefaultCache
    if (cached == null) {
      cached = ReactNativeFeatureFlagsCxxInterop.enableIntersectionObserverByDefault()
      enableIntersectionObserverByDefaultCache = cached
    }
    return cached
  }

  override fun enableKeyEvents(): Boolean {
    var cached = enableKeyEventsCache
    if (cached == null) {
      cached = ReactNativeFeatureFlagsCxxInterop.enableKeyEvents()
      enableKeyEventsCache = cached
    }
    return cached
  }

  override fun enableLayoutAnimationsOnAndroid(): Boolean {
    var cached = enableLayoutAnimationsOnAndroidCache
    if (cached == null) {
      cached = ReactNativeFeatureFlagsCxxInterop.enableLayoutAnimationsOnAndroid()
      enableLayoutAnimationsOnAndroidCache = cached
    }
    return cached
  }

  override fun enableLayoutAnimationsOnIOS(): Boolean {
    var cached = enableLayoutAnimationsOnIOSCache
    if (cached == null) {
      cached = ReactNativeFeatureFlagsCxxInterop.enableLayoutAnimationsOnIOS()
      enableLayoutAnimationsOnIOSCache = cached
    }
    return cached
  }

  override fun enableModuleArgumentNSNullConversionIOS(): Boolean {
    var cached = enableModuleArgumentNSNullConversionIOSCache
    if (cached == null) {
      cached = ReactNativeFeatureFlagsCxxInterop.enableModuleArgumentNSNullConversionIOS()
      enableModuleArgumentNSNullConversionIOSCache = cached
    }
    return cached
  }

  override fun enableMountingCoordinatorPullModelAndroid(): Boolean {
    var cached = enableMountingCoordinatorPullModelAndroidCache
    if (cached == null) {
      cached = ReactNativeFeatureFlagsCxxInterop.enableMountingCoordinatorPullModelAndroid()
      enableMountingCoordinatorPullModelAndroidCache = cached
    }
    return cached
  }

  override fun enableMutationObserverByDefault(): Boolean {
    var cached = enableMutationObserverByDefaultCache
    if (cached == null) {
      cached = ReactNativeFeatureFlagsCxxInterop.enableMutationObserverByDefault()
      enableMutationObserverByDefaultCache = cached
    }
    return cached
  }

  override fun enableNativeCSSParsing(): Boolean {
    var cached = enableNativeCSSParsingCache
    if (cached == null) {
      cached = ReactNativeFeatureFlagsCxxInterop.enableNativeCSSParsing()
      enableNativeCSSParsingCache = cached
    }
    return cached
  }

  override fun enableNetworkImageResizingAndroid(): Boolean {
    var cached = enableNetworkImageResizingAndroidCache
    if (cached == null) {
      cached = ReactNativeFeatureFlagsCxxInterop.enableNetworkImageResizingAndroid()
      enableNetworkImageResizingAndroidCache = cached
    }
    return cached
  }

  override fun enablePercentHeightAgainstDefiniteOwnerInStrictMode(): Boolean {
    var cached = enablePercentHeightAgainstDefiniteOwnerInStrictModeCache
    if (cached == null) {
      cached = ReactNativeFeatureFlagsCxxInterop.enablePercentHeightAgainstDefiniteOwnerInStrictMode()
      enablePercentHeightAgainstDefiniteOwnerInStrictModeCache = cached
    }
    return cached
  }

  override fun enablePreallocatedPropsDiffOnInsertAndroid(): Boolean {
    var cached = enablePreallocatedPropsDiffOnInsertAndroidCache
    if (cached == null) {
      cached = ReactNativeFeatureFlagsCxxInterop.enablePreallocatedPropsDiffOnInsertAndroid()
      enablePreallocatedPropsDiffOnInsertAndroidCache = cached
    }
    return cached
  }

  override fun enablePreparedTextAccessibilityCharacterLocations(): Boolean {
    var cached = enablePreparedTextAccessibilityCharacterLocationsCache
    if (cached == null) {
      cached = ReactNativeFeatureFlagsCxxInterop.enablePreparedTextAccessibilityCharacterLocations()
      enablePreparedTextAccessibilityCharacterLocationsCache = cached
    }
    return cached
  }

  override fun enablePreparedTextLayout(): Boolean {
    var cached = enablePreparedTextLayoutCache
    if (cached == null) {
      cached = ReactNativeFeatureFlagsCxxInterop.enablePreparedTextLayout()
      enablePreparedTextLayoutCache = cached
    }
    return cached
  }

  override fun enablePropsUpdateReconciliationAndroid(): Boolean {
    var cached = enablePropsUpdateReconciliationAndroidCache
    if (cached == null) {
      cached = ReactNativeFeatureFlagsCxxInterop.enablePropsUpdateReconciliationAndroid()
      enablePropsUpdateReconciliationAndroidCache = cached
    }
    return cached
  }

  override fun enableResizeObserverByDefault(): Boolean {
    var cached = enableResizeObserverByDefaultCache
    if (cached == null) {
      cached = ReactNativeFeatureFlagsCxxInterop.enableResizeObserverByDefault()
      enableResizeObserverByDefaultCache = cached
    }
    return cached
  }

  override fun enableSwiftUIBasedFilters(): Boolean {
    var cached = enableSwiftUIBasedFiltersCache
    if (cached == null) {
      cached = ReactNativeFeatureFlagsCxxInterop.enableSwiftUIBasedFilters()
      enableSwiftUIBasedFiltersCache = cached
    }
    return cached
  }

  override fun enableTimerSleepAndroid(): Boolean {
    var cached = enableTimerSleepAndroidCache
    if (cached == null) {
      cached = ReactNativeFeatureFlagsCxxInterop.enableTimerSleepAndroid()
      enableTimerSleepAndroidCache = cached
    }
    return cached
  }

  override fun enableViewCulling(): Boolean {
    var cached = enableViewCullingCache
    if (cached == null) {
      cached = ReactNativeFeatureFlagsCxxInterop.enableViewCulling()
      enableViewCullingCache = cached
    }
    return cached
  }

  override fun enableViewRecycling(): Boolean {
    var cached = enableViewRecyclingCache
    if (cached == null) {
      cached = ReactNativeFeatureFlagsCxxInterop.enableViewRecycling()
      enableViewRecyclingCache = cached
    }
    return cached
  }

  override fun enableViewRecyclingForImage(): Boolean {
    var cached = enableViewRecyclingForImageCache
    if (cached == null) {
      cached = ReactNativeFeatureFlagsCxxInterop.enableViewRecyclingForImage()
      enableViewRecyclingForImageCache = cached
    }
    return cached
  }

  override fun enableViewRecyclingForScrollView(): Boolean {
    var cached = enableViewRecyclingForScrollViewCache
    if (cached == null) {
      cached = ReactNativeFeatureFlagsCxxInterop.enableViewRecyclingForScrollView()
      enableViewRecyclingForScrollViewCache = cached
    }
    return cached
  }

  override fun enableViewRecyclingForText(): Boolean {
    var cached = enableViewRecyclingForTextCache
    if (cached == null) {
      cached = ReactNativeFeatureFlagsCxxInterop.enableViewRecyclingForText()
      enableViewRecyclingForTextCache = cached
    }
    return cached
  }

  override fun enableViewRecyclingForView(): Boolean {
    var cached = enableViewRecyclingForViewCache
    if (cached == null) {
      cached = ReactNativeFeatureFlagsCxxInterop.enableViewRecyclingForView()
      enableViewRecyclingForViewCache = cached
    }
    return cached
  }

  override fun enableVirtualViewContainerStateExperimental(): Boolean {
    var cached = enableVirtualViewContainerStateExperimentalCache
    if (cached == null) {
      cached = ReactNativeFeatureFlagsCxxInterop.enableVirtualViewContainerStateExperimental()
      enableVirtualViewContainerStateExperimentalCache = cached
    }
    return cached
  }

  override fun fixBorderlessRippleAndroid(): Boolean {
    var cached = fixBorderlessRippleAndroidCache
    if (cached == null) {
      cached = ReactNativeFeatureFlagsCxxInterop.fixBorderlessRippleAndroid()
      fixBorderlessRippleAndroidCache = cached
    }
    return cached
  }

  override fun fixMappingOfEventPrioritiesBetweenFabricAndReact(): Boolean {
    var cached = fixMappingOfEventPrioritiesBetweenFabricAndReactCache
    if (cached == null) {
      cached = ReactNativeFeatureFlagsCxxInterop.fixMappingOfEventPrioritiesBetweenFabricAndReact()
      fixMappingOfEventPrioritiesBetweenFabricAndReactCache = cached
    }
    return cached
  }

  override fun fixMultilineContentJumpAndroid(): Boolean {
    var cached = fixMultilineContentJumpAndroidCache
    if (cached == null) {
      cached = ReactNativeFeatureFlagsCxxInterop.fixMultilineContentJumpAndroid()
      fixMultilineContentJumpAndroidCache = cached
    }
    return cached
  }

  override fun fixProgrammaticScrollMomentumEventsIOS(): Boolean {
    var cached = fixProgrammaticScrollMomentumEventsIOSCache
    if (cached == null) {
      cached = ReactNativeFeatureFlagsCxxInterop.fixProgrammaticScrollMomentumEventsIOS()
      fixProgrammaticScrollMomentumEventsIOSCache = cached
    }
    return cached
  }

  override fun fixTextInlineViewLineHeight(): Boolean {
    var cached = fixTextInlineViewLineHeightCache
    if (cached == null) {
      cached = ReactNativeFeatureFlagsCxxInterop.fixTextInlineViewLineHeight()
      fixTextInlineViewLineHeightCache = cached
    }
    return cached
  }

  override fun fixTextLayoutOnPixelDensityChange(): Boolean {
    var cached = fixTextLayoutOnPixelDensityChangeCache
    if (cached == null) {
      cached = ReactNativeFeatureFlagsCxxInterop.fixTextLayoutOnPixelDensityChange()
      fixTextLayoutOnPixelDensityChangeCache = cached
    }
    return cached
  }

  override fun fixYogaFlexBasisFitContentInMainAxis(): Boolean {
    var cached = fixYogaFlexBasisFitContentInMainAxisCache
    if (cached == null) {
      cached = ReactNativeFeatureFlagsCxxInterop.fixYogaFlexBasisFitContentInMainAxis()
      fixYogaFlexBasisFitContentInMainAxisCache = cached
    }
    return cached
  }

  override fun fuseboxAssertSingleHostState(): Boolean {
    var cached = fuseboxAssertSingleHostStateCache
    if (cached == null) {
      cached = ReactNativeFeatureFlagsCxxInterop.fuseboxAssertSingleHostState()
      fuseboxAssertSingleHostStateCache = cached
    }
    return cached
  }

  override fun fuseboxEnabledRelease(): Boolean {
    var cached = fuseboxEnabledReleaseCache
    if (cached == null) {
      cached = ReactNativeFeatureFlagsCxxInterop.fuseboxEnabledRelease()
      fuseboxEnabledReleaseCache = cached
    }
    return cached
  }

  override fun fuseboxFrameRecordingEnabled(): Boolean {
    var cached = fuseboxFrameRecordingEnabledCache
    if (cached == null) {
      cached = ReactNativeFeatureFlagsCxxInterop.fuseboxFrameRecordingEnabled()
      fuseboxFrameRecordingEnabledCache = cached
    }
    return cached
  }

  override fun fuseboxScreenshotCaptureEnabled(): Boolean {
    var cached = fuseboxScreenshotCaptureEnabledCache
    if (cached == null) {
      cached = ReactNativeFeatureFlagsCxxInterop.fuseboxScreenshotCaptureEnabled()
      fuseboxScreenshotCaptureEnabledCache = cached
    }
    return cached
  }

  override fun fuseboxWebSocketEventsEnabled(): Boolean {
    var cached = fuseboxWebSocketEventsEnabledCache
    if (cached == null) {
      cached = ReactNativeFeatureFlagsCxxInterop.fuseboxWebSocketEventsEnabled()
      fuseboxWebSocketEventsEnabledCache = cached
    }
    return cached
  }

  override fun keepTimersRunningWhileHostPausedAndroid(): Boolean {
    var cached = keepTimersRunningWhileHostPausedAndroidCache
    if (cached == null) {
      cached = ReactNativeFeatureFlagsCxxInterop.keepTimersRunningWhileHostPausedAndroid()
      keepTimersRunningWhileHostPausedAndroidCache = cached
    }
    return cached
  }

  override fun optimizedAnimatedPropUpdates(): Boolean {
    var cached = optimizedAnimatedPropUpdatesCache
    if (cached == null) {
      cached = ReactNativeFeatureFlagsCxxInterop.optimizedAnimatedPropUpdates()
      optimizedAnimatedPropUpdatesCache = cached
    }
    return cached
  }

  override fun overrideBySynchronousMountPropsAtMountingAndroid(): Boolean {
    var cached = overrideBySynchronousMountPropsAtMountingAndroidCache
    if (cached == null) {
      cached = ReactNativeFeatureFlagsCxxInterop.overrideBySynchronousMountPropsAtMountingAndroid()
      overrideBySynchronousMountPropsAtMountingAndroidCache = cached
    }
    return cached
  }

  override fun perfIssuesEnabled(): Boolean {
    var cached = perfIssuesEnabledCache
    if (cached == null) {
      cached = ReactNativeFeatureFlagsCxxInterop.perfIssuesEnabled()
      perfIssuesEnabledCache = cached
    }
    return cached
  }

  override fun perfMonitorV2Enabled(): Boolean {
    var cached = perfMonitorV2EnabledCache
    if (cached == null) {
      cached = ReactNativeFeatureFlagsCxxInterop.perfMonitorV2Enabled()
      perfMonitorV2EnabledCache = cached
    }
    return cached
  }

  override fun preparedTextCacheSize(): Double {
    var cached = preparedTextCacheSizeCache
    if (cached == null) {
      cached = ReactNativeFeatureFlagsCxxInterop.preparedTextCacheSize()
      preparedTextCacheSizeCache = cached
    }
    return cached
  }

  override fun preventShadowTreeCommitExhaustion(): Boolean {
    var cached = preventShadowTreeCommitExhaustionCache
    if (cached == null) {
      cached = ReactNativeFeatureFlagsCxxInterop.preventShadowTreeCommitExhaustion()
      preventShadowTreeCommitExhaustionCache = cached
    }
    return cached
  }

  override fun redBoxV2Android(): Boolean {
    var cached = redBoxV2AndroidCache
    if (cached == null) {
      cached = ReactNativeFeatureFlagsCxxInterop.redBoxV2Android()
      redBoxV2AndroidCache = cached
    }
    return cached
  }

  override fun redBoxV2IOS(): Boolean {
    var cached = redBoxV2IOSCache
    if (cached == null) {
      cached = ReactNativeFeatureFlagsCxxInterop.redBoxV2IOS()
      redBoxV2IOSCache = cached
    }
    return cached
  }

  override fun serializeModalPresentationIOS(): Boolean {
    var cached = serializeModalPresentationIOSCache
    if (cached == null) {
      cached = ReactNativeFeatureFlagsCxxInterop.serializeModalPresentationIOS()
      serializeModalPresentationIOSCache = cached
    }
    return cached
  }

  override fun shouldPressibilityUseW3CPointerEventsForHover(): Boolean {
    var cached = shouldPressibilityUseW3CPointerEventsForHoverCache
    if (cached == null) {
      cached = ReactNativeFeatureFlagsCxxInterop.shouldPressibilityUseW3CPointerEventsForHover()
      shouldPressibilityUseW3CPointerEventsForHoverCache = cached
    }
    return cached
  }

  override fun shouldTriggerResponderTransferOnScrollAndroid(): Boolean {
    var cached = shouldTriggerResponderTransferOnScrollAndroidCache
    if (cached == null) {
      cached = ReactNativeFeatureFlagsCxxInterop.shouldTriggerResponderTransferOnScrollAndroid()
      shouldTriggerResponderTransferOnScrollAndroidCache = cached
    }
    return cached
  }

  override fun skipActivityIdentityAssertionOnHostPause(): Boolean {
    var cached = skipActivityIdentityAssertionOnHostPauseCache
    if (cached == null) {
      cached = ReactNativeFeatureFlagsCxxInterop.skipActivityIdentityAssertionOnHostPause()
      skipActivityIdentityAssertionOnHostPauseCache = cached
    }
    return cached
  }

  override fun skipIdenticalTextInputStateUpdatesAndroid(): Boolean {
    var cached = skipIdenticalTextInputStateUpdatesAndroidCache
    if (cached == null) {
      cached = ReactNativeFeatureFlagsCxxInterop.skipIdenticalTextInputStateUpdatesAndroid()
      skipIdenticalTextInputStateUpdatesAndroidCache = cached
    }
    return cached
  }

  override fun skipNativePropsForViewManagerWithDelegateAndroid(): Boolean {
    var cached = skipNativePropsForViewManagerWithDelegateAndroidCache
    if (cached == null) {
      cached = ReactNativeFeatureFlagsCxxInterop.skipNativePropsForViewManagerWithDelegateAndroid()
      skipNativePropsForViewManagerWithDelegateAndroidCache = cached
    }
    return cached
  }

  override fun skipUnchangedChildrenInDifferentiator(): Boolean {
    var cached = skipUnchangedChildrenInDifferentiatorCache
    if (cached == null) {
      cached = ReactNativeFeatureFlagsCxxInterop.skipUnchangedChildrenInDifferentiator()
      skipUnchangedChildrenInDifferentiatorCache = cached
    }
    return cached
  }

  override fun skipUnhandledImageLoadEventsAndroid(): Boolean {
    var cached = skipUnhandledImageLoadEventsAndroidCache
    if (cached == null) {
      cached = ReactNativeFeatureFlagsCxxInterop.skipUnhandledImageLoadEventsAndroid()
      skipUnhandledImageLoadEventsAndroidCache = cached
    }
    return cached
  }

  override fun syncAndroidClipBoundsWithOverflow(): Boolean {
    var cached = syncAndroidClipBoundsWithOverflowCache
    if (cached == null) {
      cached = ReactNativeFeatureFlagsCxxInterop.syncAndroidClipBoundsWithOverflow()
      syncAndroidClipBoundsWithOverflowCache = cached
    }
    return cached
  }

  override fun traceTurboModulePromiseRejectionsOnAndroid(): Boolean {
    var cached = traceTurboModulePromiseRejectionsOnAndroidCache
    if (cached == null) {
      cached = ReactNativeFeatureFlagsCxxInterop.traceTurboModulePromiseRejectionsOnAndroid()
      traceTurboModulePromiseRejectionsOnAndroidCache = cached
    }
    return cached
  }

  override fun updateRuntimeShadowNodeReferencesOnCommit(): Boolean {
    var cached = updateRuntimeShadowNodeReferencesOnCommitCache
    if (cached == null) {
      cached = ReactNativeFeatureFlagsCxxInterop.updateRuntimeShadowNodeReferencesOnCommit()
      updateRuntimeShadowNodeReferencesOnCommitCache = cached
    }
    return cached
  }

  override fun updateRuntimeShadowNodeReferencesOnCommitThread(): Boolean {
    var cached = updateRuntimeShadowNodeReferencesOnCommitThreadCache
    if (cached == null) {
      cached = ReactNativeFeatureFlagsCxxInterop.updateRuntimeShadowNodeReferencesOnCommitThread()
      updateRuntimeShadowNodeReferencesOnCommitThreadCache = cached
    }
    return cached
  }

  override fun useFabricInterop(): Boolean {
    var cached = useFabricInteropCache
    if (cached == null) {
      cached = ReactNativeFeatureFlagsCxxInterop.useFabricInterop()
      useFabricInteropCache = cached
    }
    return cached
  }

  override fun useJavaPreparedLayoutCacheAndroid(): Boolean {
    var cached = useJavaPreparedLayoutCacheAndroidCache
    if (cached == null) {
      cached = ReactNativeFeatureFlagsCxxInterop.useJavaPreparedLayoutCacheAndroid()
      useJavaPreparedLayoutCacheAndroidCache = cached
    }
    return cached
  }

  override fun useNativeViewConfigsInBridgelessMode(): Boolean {
    var cached = useNativeViewConfigsInBridgelessModeCache
    if (cached == null) {
      cached = ReactNativeFeatureFlagsCxxInterop.useNativeViewConfigsInBridgelessMode()
      useNativeViewConfigsInBridgelessModeCache = cached
    }
    return cached
  }

  override fun useNestedScrollViewAndroid(): Boolean {
    var cached = useNestedScrollViewAndroidCache
    if (cached == null) {
      cached = ReactNativeFeatureFlagsCxxInterop.useNestedScrollViewAndroid()
      useNestedScrollViewAndroidCache = cached
    }
    return cached
  }

  override fun useSharedAnimatedBackend(): Boolean {
    var cached = useSharedAnimatedBackendCache
    if (cached == null) {
      cached = ReactNativeFeatureFlagsCxxInterop.useSharedAnimatedBackend()
      useSharedAnimatedBackendCache = cached
    }
    return cached
  }

  override fun useTraitHiddenOnAndroid(): Boolean {
    var cached = useTraitHiddenOnAndroidCache
    if (cached == null) {
      cached = ReactNativeFeatureFlagsCxxInterop.useTraitHiddenOnAndroid()
      useTraitHiddenOnAndroidCache = cached
    }
    return cached
  }

  override fun useTurboModuleInterop(): Boolean {
    var cached = useTurboModuleInteropCache
    if (cached == null) {
      cached = ReactNativeFeatureFlagsCxxInterop.useTurboModuleInterop()
      useTurboModuleInteropCache = cached
    }
    return cached
  }

  override fun useWindowDensityForDisplayMetricsAndroid(): Boolean {
    var cached = useWindowDensityForDisplayMetricsAndroidCache
    if (cached == null) {
      cached = ReactNativeFeatureFlagsCxxInterop.useWindowDensityForDisplayMetricsAndroid()
      useWindowDensityForDisplayMetricsAndroidCache = cached
    }
    return cached
  }

  override fun viewCullingOutsetRatio(): Double {
    var cached = viewCullingOutsetRatioCache
    if (cached == null) {
      cached = ReactNativeFeatureFlagsCxxInterop.viewCullingOutsetRatio()
      viewCullingOutsetRatioCache = cached
    }
    return cached
  }

  override fun viewTransitionEnabled(): Boolean {
    var cached = viewTransitionEnabledCache
    if (cached == null) {
      cached = ReactNativeFeatureFlagsCxxInterop.viewTransitionEnabled()
      viewTransitionEnabledCache = cached
    }
    return cached
  }

  override fun viewTransitionUseHardwareBitmapAndroid(): Boolean {
    var cached = viewTransitionUseHardwareBitmapAndroidCache
    if (cached == null) {
      cached = ReactNativeFeatureFlagsCxxInterop.viewTransitionUseHardwareBitmapAndroid()
      viewTransitionUseHardwareBitmapAndroidCache = cached
    }
    return cached
  }

  override fun virtualViewPrerenderRatio(): Double {
    var cached = virtualViewPrerenderRatioCache
    if (cached == null) {
      cached = ReactNativeFeatureFlagsCxxInterop.virtualViewPrerenderRatio()
      virtualViewPrerenderRatioCache = cached
    }
    return cached
  }

  override fun override(provider: ReactNativeFeatureFlagsProvider): Unit =
      ReactNativeFeatureFlagsCxxInterop.override(provider as Any)

  override fun dangerouslyReset(): Unit = ReactNativeFeatureFlagsCxxInterop.dangerouslyReset()

  override fun dangerouslyForceOverride(provider: ReactNativeFeatureFlagsProvider): String? =
      ReactNativeFeatureFlagsCxxInterop.dangerouslyForceOverride(provider as Any)
}
