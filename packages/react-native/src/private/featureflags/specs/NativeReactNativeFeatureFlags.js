/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @generated SignedSource<<4f842e1591f69b5cd73528883dca3fc6>>
 * @flow strict
 * @noformat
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

import type {TurboModule} from '../../../../Libraries/TurboModule/RCTExport';

import * as TurboModuleRegistry from '../../../../Libraries/TurboModule/TurboModuleRegistry';

export type JsOnlyFlagOverrides = {
  jsOnlyTestFlag?: boolean,
  animatedDeferStartOfTimingAnimations?: boolean,
  animatedForceNativeDriver?: boolean,
  animatedKeepListenersOnDetach?: boolean,
  animatedShouldSyncValueBeforeStartCallback?: boolean,
  deferFlatListFocusChangeRenderUpdate?: boolean,
  delayPressInInScrollView?: boolean,
  enableStableFabricTextIdentity?: boolean,
  externalElementInspectionEnabled?: boolean,
  fixCrossOrientationNestedListViewability?: boolean,
  fixVirtualizeListCollapseWindowSize?: boolean,
  isLayoutAnimationEnabled?: boolean,
  shouldUseAnimatedObjectForTransform?: boolean,
  shouldUseRemoveClippedSubviewsAsDefaultOnIOS?: boolean,
  shouldUseSetNativePropsInFabric?: boolean,
};

export interface Spec extends TurboModule {
  readonly commonTestFlag?: () => boolean;
  readonly commonTestFlagWithoutNativeImplementation?: () => boolean;
  readonly cdpInteractionMetricsEnabled?: () => boolean;
  readonly cxxNativeAnimatedEnabled?: () => boolean;
  readonly deferPreparedLayoutReactTagsToMountAndroid?: () => boolean;
  readonly deferTextInputTruncationIOS?: () => boolean;
  readonly disableEarlyViewCommandExecution?: () => boolean;
  readonly disableIdleEventDispatchFrameCallbackRearmAndroid?: () => boolean;
  readonly disableIdleMountItemFrameCallbackRearmAndroid?: () => boolean;
  readonly disableMountItemReorderingAndroid?: () => boolean;
  readonly enableAccessibilityOrder?: () => boolean;
  readonly enableAccumulatedUpdatesInRawPropsAndroid?: () => boolean;
  readonly enableAliasedTextRoleInheritance?: () => boolean;
  readonly enableAsyncDiskCacheCheckInMultiSourceImageAndroid?: () => boolean;
  readonly enableBridgelessArchitecture?: () => boolean;
  readonly enableCppPropsIteratorSetter?: () => boolean;
  readonly enableCustomFocusSearchOnClippedElementsAndroid?: () => boolean;
  readonly enableDestroyShadowTreeRevisionAsync?: () => boolean;
  readonly enableDirectSubtreeMutations?: () => boolean;
  readonly enableDoubleMeasurementFixAndroid?: () => boolean;
  readonly enableEagerRootViewAttachment?: () => boolean;
  readonly enableExclusivePropsUpdateAndroid?: () => boolean;
  readonly enableFabricCommitBranching?: () => boolean;
  readonly enableFabricCommitBranchingMergeOnMainThread?: () => boolean;
  readonly enableFabricLogs?: () => boolean;
  readonly enableFlexItemPercentMinMaxAgainstContainerInStrictMode?: () => boolean;
  readonly enableFlexboxAutoMinSizeInStrictMode?: () => boolean;
  readonly enableFlushSync?: () => boolean;
  readonly enableFollowUpMountItemDispatchAndroid?: () => boolean;
  readonly enableIOSCompressedTextFrameAdjustment?: () => boolean;
  readonly enableIOSTextBaselineOffsetPerLine?: () => boolean;
  readonly enableIOSTextStorageWithoutNotifications?: () => boolean;
  readonly enableIOSViewClipToPaddingBox?: () => boolean;
  readonly enableImagePrefetchingAndroid?: () => boolean;
  readonly enableImagePrepareForDisplayIOS?: () => boolean;
  readonly enableImageTransparentTintColor?: () => boolean;
  readonly enableImmediateUpdateModeForContentOffsetChanges?: () => boolean;
  readonly enableImmediateUpdateModeForScrollContentView?: () => boolean;
  readonly enableImperativeEvents?: () => boolean;
  readonly enableImperativeFocus?: () => boolean;
  readonly enableInteractableResponderViews?: () => boolean;
  readonly enableInteractiveInlineButtons?: () => boolean;
  readonly enableInteropViewManagerClassLookUpOptimizationIOS?: () => boolean;
  readonly enableIntersectionObserverByDefault?: () => boolean;
  readonly enableKeyEvents?: () => boolean;
  readonly enableLayoutAnimationsOnAndroid?: () => boolean;
  readonly enableLayoutAnimationsOnIOS?: () => boolean;
  readonly enableModuleArgumentNSNullConversionIOS?: () => boolean;
  readonly enableMountingCoordinatorPullModelAndroid?: () => boolean;
  readonly enableMutationObserverByDefault?: () => boolean;
  readonly enableNativeCSSParsing?: () => boolean;
  readonly enablePercentHeightAgainstDefiniteOwnerInStrictMode?: () => boolean;
  readonly enablePreallocatedPropsDiffOnInsertAndroid?: () => boolean;
  readonly enablePreparedTextAccessibilityCharacterLocations?: () => boolean;
  readonly enablePreparedTextLayout?: () => boolean;
  readonly enablePropsUpdateReconciliationAndroid?: () => boolean;
  readonly enableResizeObserverByDefault?: () => boolean;
  readonly enableSwiftUIBasedFilters?: () => boolean;
  readonly enableViewCulling?: () => boolean;
  readonly enableViewRecycling?: () => boolean;
  readonly enableViewRecyclingForImage?: () => boolean;
  readonly enableViewRecyclingForScrollView?: () => boolean;
  readonly enableViewRecyclingForText?: () => boolean;
  readonly enableViewRecyclingForView?: () => boolean;
  readonly enableVirtualViewContainerStateExperimental?: () => boolean;
  readonly fixBorderlessRippleAndroid?: () => boolean;
  readonly fixMappingOfEventPrioritiesBetweenFabricAndReact?: () => boolean;
  readonly fixMultilineContentJumpAndroid?: () => boolean;
  readonly fixProgrammaticScrollMomentumEventsIOS?: () => boolean;
  readonly fixTextInlineViewLineHeight?: () => boolean;
  readonly fixTextLayoutOnPixelDensityChange?: () => boolean;
  readonly fixYogaFlexBasisFitContentInMainAxis?: () => boolean;
  readonly fuseboxAssertSingleHostState?: () => boolean;
  readonly fuseboxEnabledRelease?: () => boolean;
  readonly fuseboxFrameRecordingEnabled?: () => boolean;
  readonly fuseboxScreenshotCaptureEnabled?: () => boolean;
  readonly fuseboxWebSocketEventsEnabled?: () => boolean;
  readonly keepTimersRunningWhileHostPausedAndroid?: () => boolean;
  readonly optimizedAnimatedPropUpdates?: () => boolean;
  readonly overrideBySynchronousMountPropsAtMountingAndroid?: () => boolean;
  readonly perfIssuesEnabled?: () => boolean;
  readonly perfMonitorV2Enabled?: () => boolean;
  readonly preparedTextCacheSize?: () => number;
  readonly preventShadowTreeCommitExhaustion?: () => boolean;
  readonly redBoxV2Android?: () => boolean;
  readonly redBoxV2IOS?: () => boolean;
  readonly shouldPressibilityUseW3CPointerEventsForHover?: () => boolean;
  readonly shouldTriggerResponderTransferOnScrollAndroid?: () => boolean;
  readonly skipActivityIdentityAssertionOnHostPause?: () => boolean;
  readonly skipNativePropsForViewManagerWithDelegateAndroid?: () => boolean;
  readonly skipUnchangedChildrenInDifferentiator?: () => boolean;
  readonly skipUnhandledImageLoadEventsAndroid?: () => boolean;
  readonly syncAndroidClipBoundsWithOverflow?: () => boolean;
  readonly traceTurboModulePromiseRejectionsOnAndroid?: () => boolean;
  readonly updateRuntimeShadowNodeReferencesOnCommit?: () => boolean;
  readonly updateRuntimeShadowNodeReferencesOnCommitThread?: () => boolean;
  readonly useFabricInterop?: () => boolean;
  readonly useJavaPreparedLayoutCacheAndroid?: () => boolean;
  readonly useNativeViewConfigsInBridgelessMode?: () => boolean;
  readonly useNestedScrollViewAndroid?: () => boolean;
  readonly useSharedAnimatedBackend?: () => boolean;
  readonly useTraitHiddenOnAndroid?: () => boolean;
  readonly useTurboModuleInterop?: () => boolean;
  readonly useWindowDensityForDisplayMetricsAndroid?: () => boolean;
  readonly viewCullingOutsetRatio?: () => number;
  readonly viewTransitionEnabled?: () => boolean;
  readonly viewTransitionUseHardwareBitmapAndroid?: () => boolean;
  readonly virtualViewPrerenderRatio?: () => number;
  readonly jsOnlyFlagOverrides?: () => JsOnlyFlagOverrides;
}

const NativeReactNativeFeatureFlags: ?Spec = TurboModuleRegistry.get<Spec>(
  'NativeReactNativeFeatureFlagsCxx',
);

export default NativeReactNativeFeatureFlags;
