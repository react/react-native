/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @generated SignedSource<<b3111c6dbe6f9c1fda686a5b8e025542>>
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

import {
  type Getter,
  type OverridesFor,
  createJavaScriptFlagGetter,
  createNativeFlagGetter,
  setOverrides,
} from './ReactNativeFeatureFlagsBase';

export type ReactNativeFeatureFlagsJsOnly = Readonly<{
  jsOnlyTestFlag: Getter<boolean>,
  animatedDeferStartOfTimingAnimations: Getter<boolean>,
  animatedForceNativeDriver: Getter<boolean>,
  animatedKeepListenersOnDetach: Getter<boolean>,
  animatedShouldSyncValueBeforeStartCallback: Getter<boolean>,
  deferFlatListFocusChangeRenderUpdate: Getter<boolean>,
  delayPressInInScrollView: Getter<boolean>,
  enableStableFabricTextIdentity: Getter<boolean>,
  enableVirtualizedListDirectionalWindow: Getter<boolean>,
  externalElementInspectionEnabled: Getter<boolean>,
  fixCrossOrientationNestedListViewability: Getter<boolean>,
  fixVirtualizeListCollapseWindowSize: Getter<boolean>,
  isLayoutAnimationEnabled: Getter<boolean>,
  shouldUseAnimatedObjectForTransform: Getter<boolean>,
  shouldUseRemoveClippedSubviewsAsDefaultOnIOS: Getter<boolean>,
  shouldUseSetNativePropsInFabric: Getter<boolean>,
}>;

export type ReactNativeFeatureFlagsJsOnlyOverrides = OverridesFor<ReactNativeFeatureFlagsJsOnly>;

export type ReactNativeFeatureFlags = Readonly<{
  ...ReactNativeFeatureFlagsJsOnly,
  commonTestFlag: Getter<boolean>,
  commonTestFlagWithoutNativeImplementation: Getter<boolean>,
  cdpInteractionMetricsEnabled: Getter<boolean>,
  deferModalDialogShowAndroid: Getter<boolean>,
  deferPreparedLayoutReactTagsToMountAndroid: Getter<boolean>,
  deferTextInputTruncationIOS: Getter<boolean>,
  disableEarlyViewCommandExecution: Getter<boolean>,
  disableIdleEventDispatchFrameCallbackRearmAndroid: Getter<boolean>,
  disableIdleMountItemFrameCallbackRearmAndroid: Getter<boolean>,
  disableMountItemReorderingAndroid: Getter<boolean>,
  enableAccessibilityOrder: Getter<boolean>,
  enableAccumulatedUpdatesInRawPropsAndroid: Getter<boolean>,
  enableAliasedTextRoleInheritance: Getter<boolean>,
  enableAnimatedTransformsInLayoutQueries: Getter<boolean>,
  enableAsyncDiskCacheCheckInMultiSourceImageAndroid: Getter<boolean>,
  enableBridgelessArchitecture: Getter<boolean>,
  enableCppPropsIteratorSetter: Getter<boolean>,
  enableCustomFocusSearchOnClippedElementsAndroid: Getter<boolean>,
  enableDestroyShadowTreeRevisionAsync: Getter<boolean>,
  enableDirectSubtreeMutations: Getter<boolean>,
  enableDoubleMeasurementFixAndroid: Getter<boolean>,
  enableEagerRootViewAttachment: Getter<boolean>,
  enableExclusivePropsUpdateAndroid: Getter<boolean>,
  enableFabricCommitBranching: Getter<boolean>,
  enableFabricCommitBranchingMergeOnMainThread: Getter<boolean>,
  enableFabricLogs: Getter<boolean>,
  enableFlexItemPercentMinMaxAgainstContainerInStrictMode: Getter<boolean>,
  enableFlexboxAutoMinSizeInStrictMode: Getter<boolean>,
  enableFlushSync: Getter<boolean>,
  enableFollowUpMountItemDispatchAndroid: Getter<boolean>,
  enableIOSCompressedTextFrameAdjustment: Getter<boolean>,
  enableIOSTextBaselineOffsetPerLine: Getter<boolean>,
  enableIOSTextStorageWithoutNotifications: Getter<boolean>,
  enableIOSViewClipToPaddingBox: Getter<boolean>,
  enableIOSViewNativeUniformBorder: Getter<boolean>,
  enableIdleTimerStopAndroid: Getter<boolean>,
  enableImagePrefetchingAndroid: Getter<boolean>,
  enableImagePrepareForDisplayIOS: Getter<boolean>,
  enableImageTransparentTintColor: Getter<boolean>,
  enableImmediateUpdateModeForContentOffsetChanges: Getter<boolean>,
  enableImmediateUpdateModeForScrollContentView: Getter<boolean>,
  enableImperativeEvents: Getter<boolean>,
  enableImperativeFocus: Getter<boolean>,
  enableInteractableResponderViews: Getter<boolean>,
  enableInteractiveInlineButtons: Getter<boolean>,
  enableInteropViewManagerClassLookUpOptimizationIOS: Getter<boolean>,
  enableIntersectionObserverByDefault: Getter<boolean>,
  enableKeyEvents: Getter<boolean>,
  enableLayoutAnimationsOnAndroid: Getter<boolean>,
  enableLayoutAnimationsOnIOS: Getter<boolean>,
  enableModuleArgumentNSNullConversionIOS: Getter<boolean>,
  enableMountingCoordinatorPullModelAndroid: Getter<boolean>,
  enableMutationObserverByDefault: Getter<boolean>,
  enableNativeCSSParsing: Getter<boolean>,
  enableNetworkImageResizingAndroid: Getter<boolean>,
  enablePercentHeightAgainstDefiniteOwnerInStrictMode: Getter<boolean>,
  enablePreallocatedPropsDiffOnInsertAndroid: Getter<boolean>,
  enablePreparedTextAccessibilityCharacterLocations: Getter<boolean>,
  enablePreparedTextLayout: Getter<boolean>,
  enablePropsUpdateReconciliationAndroid: Getter<boolean>,
  enableResizeObserverByDefault: Getter<boolean>,
  enableSwiftUIBasedFilters: Getter<boolean>,
  enableViewCulling: Getter<boolean>,
  enableViewRecycling: Getter<boolean>,
  enableViewRecyclingForImage: Getter<boolean>,
  enableViewRecyclingForScrollView: Getter<boolean>,
  enableViewRecyclingForText: Getter<boolean>,
  enableViewRecyclingForView: Getter<boolean>,
  enableVirtualViewContainerStateExperimental: Getter<boolean>,
  fixBorderlessRippleAndroid: Getter<boolean>,
  fixMappingOfEventPrioritiesBetweenFabricAndReact: Getter<boolean>,
  fixMultilineContentJumpAndroid: Getter<boolean>,
  fixProgrammaticScrollMomentumEventsIOS: Getter<boolean>,
  fixTextInlineViewLineHeight: Getter<boolean>,
  fixTextLayoutOnPixelDensityChange: Getter<boolean>,
  fixYogaFlexBasisFitContentInMainAxis: Getter<boolean>,
  fuseboxAssertSingleHostState: Getter<boolean>,
  fuseboxEnabledRelease: Getter<boolean>,
  fuseboxFrameRecordingEnabled: Getter<boolean>,
  fuseboxScreenshotCaptureEnabled: Getter<boolean>,
  fuseboxWebSocketEventsEnabled: Getter<boolean>,
  keepTimersRunningWhileHostPausedAndroid: Getter<boolean>,
  optimizedAnimatedPropUpdates: Getter<boolean>,
  overrideBySynchronousMountPropsAtMountingAndroid: Getter<boolean>,
  perfIssuesEnabled: Getter<boolean>,
  perfMonitorV2Enabled: Getter<boolean>,
  preparedTextCacheSize: Getter<number>,
  preventShadowTreeCommitExhaustion: Getter<boolean>,
  redBoxV2Android: Getter<boolean>,
  redBoxV2IOS: Getter<boolean>,
  serializeModalPresentationIOS: Getter<boolean>,
  shouldPressibilityUseW3CPointerEventsForHover: Getter<boolean>,
  shouldTriggerResponderTransferOnScrollAndroid: Getter<boolean>,
  skipActivityIdentityAssertionOnHostPause: Getter<boolean>,
  skipNativePropsForViewManagerWithDelegateAndroid: Getter<boolean>,
  skipUnchangedChildrenInDifferentiator: Getter<boolean>,
  skipUnhandledImageLoadEventsAndroid: Getter<boolean>,
  syncAndroidClipBoundsWithOverflow: Getter<boolean>,
  traceTurboModulePromiseRejectionsOnAndroid: Getter<boolean>,
  updateRuntimeShadowNodeReferencesOnCommit: Getter<boolean>,
  updateRuntimeShadowNodeReferencesOnCommitThread: Getter<boolean>,
  useFabricInterop: Getter<boolean>,
  useJavaPreparedLayoutCacheAndroid: Getter<boolean>,
  useNativeViewConfigsInBridgelessMode: Getter<boolean>,
  useNestedScrollViewAndroid: Getter<boolean>,
  useSharedAnimatedBackend: Getter<boolean>,
  useTraitHiddenOnAndroid: Getter<boolean>,
  useTurboModuleInterop: Getter<boolean>,
  useWindowDensityForDisplayMetricsAndroid: Getter<boolean>,
  viewCullingOutsetRatio: Getter<number>,
  viewTransitionEnabled: Getter<boolean>,
  viewTransitionUseHardwareBitmapAndroid: Getter<boolean>,
  virtualViewPrerenderRatio: Getter<number>,
}>;

/**
 * JS-only flag for testing. Do NOT modify.
 */
export const jsOnlyTestFlag: Getter<boolean> = createJavaScriptFlagGetter('jsOnlyTestFlag', false);

/**
 * When enabled, the JS Animated layer defers the start of native-driven timing animations to the first rendered frame and re-anchors timing to prevent skipping initial frames when the UI thread is busy with layout work.
 */
export const animatedDeferStartOfTimingAnimations: Getter<boolean> = createJavaScriptFlagGetter('animatedDeferStartOfTimingAnimations', false);

/**
 * When enabled, forces `useNativeDriver` to `true` for all Animated animations and events, overriding the config (including an explicit `false`). Has no effect unless the shared animated backend is enabled, which is required to support native driver for all props.
 */
export const animatedForceNativeDriver: Getter<boolean> = createJavaScriptFlagGetter('animatedForceNativeDriver', false);

/**
 * When enabled, detaching an animated node from the graph retains listeners registered with `addListener` instead of removing them, so an `Animated.Value` that outlives the components using it still notifies them once it is attached again.
 */
export const animatedKeepListenersOnDetach: Getter<boolean> = createJavaScriptFlagGetter('animatedKeepListenersOnDetach', true);

/**
 * When a useNativeDriver animation completes, syncs the JS-side AnimatedValue with the post-animation value BEFORE invoking the user-supplied start({finished}) callback. Without the flag, the callback observes the pre-animation value, which can cause downstream re-renders to read stale interpolation outputs.
 */
export const animatedShouldSyncValueBeforeStartCallback: Getter<boolean> = createJavaScriptFlagGetter('animatedShouldSyncValueBeforeStartCallback', true);

/**
 * Use the deferred cell render update mechanism for focus change in FlatList.
 */
export const deferFlatListFocusChangeRenderUpdate: Getter<boolean> = createJavaScriptFlagGetter('deferFlatListFocusChangeRenderUpdate', false);

/**
 * Delay `onPressIn` of `Pressable` placed inside a `ScrollView`, so press feedback does not show when the touch turns into a scroll.
 */
export const delayPressInInScrollView: Getter<boolean> = createJavaScriptFlagGetter('delayPressInInScrollView', false);

/**
 * Preserve Fabric text node identity when the text contents change.
 */
export const enableStableFabricTextIdentity: Getter<boolean> = createJavaScriptFlagGetter('enableStableFabricTextIdentity', false);

/**
 * VirtualizedList splits its window by scroll direction instead of half on each side: with the default windowSize, up to 3 viewports of cells ahead of the scroll direction and 1 behind it; with a windowSize set by the app, its overscan split 3/4 ahead and 1/4 behind. Cells are refilled in chunks, and the scroll range extends past the last measured cell by an estimate of one lead, so that flings do not stop there.
 */
export const enableVirtualizedListDirectionalWindow: Getter<boolean> = createJavaScriptFlagGetter('enableVirtualizedListDirectionalWindow', false);

/**
 * Enable the external inspection API for DevTools to communicate with the Inspector overlay.
 */
export const externalElementInspectionEnabled: Getter<boolean> = createJavaScriptFlagGetter('externalElementInspectionEnabled', true);

/**
 * When enabled, a VirtualizedList nested inside a list of the opposite orientation does not report viewable items while its containing cell is outside the parent viewport.
 */
export const fixCrossOrientationNestedListViewability: Getter<boolean> = createJavaScriptFlagGetter('fixCrossOrientationNestedListViewability', false);

/**
 * Fixing an edge case where the current window size is not properly calculated with fast scrolling. Window size collapsed to 1 element even if windowSize more than the current amount of elements
 */
export const fixVirtualizeListCollapseWindowSize: Getter<boolean> = createJavaScriptFlagGetter('fixVirtualizeListCollapseWindowSize', false);

/**
 * Function used to enable / disabled Layout Animations in React Native.
 */
export const isLayoutAnimationEnabled: Getter<boolean> = createJavaScriptFlagGetter('isLayoutAnimationEnabled', true);

/**
 * Enables use of AnimatedObject for animating transform values.
 */
export const shouldUseAnimatedObjectForTransform: Getter<boolean> = createJavaScriptFlagGetter('shouldUseAnimatedObjectForTransform', false);

/**
 * removeClippedSubviews prop will be used as the default in FlatList on iOS to match Android
 */
export const shouldUseRemoveClippedSubviewsAsDefaultOnIOS: Getter<boolean> = createJavaScriptFlagGetter('shouldUseRemoveClippedSubviewsAsDefaultOnIOS', false);

/**
 * Enables use of setNativeProps in JS driven animations.
 */
export const shouldUseSetNativePropsInFabric: Getter<boolean> = createJavaScriptFlagGetter('shouldUseSetNativePropsInFabric', true);

/**
 * Common flag for testing. Do NOT modify.
 */
export const commonTestFlag: Getter<boolean> = createNativeFlagGetter('commonTestFlag', false);
/**
 * Common flag for testing (without native implementation). Do NOT modify.
 */
export const commonTestFlagWithoutNativeImplementation: Getter<boolean> = createNativeFlagGetter('commonTestFlagWithoutNativeImplementation', false);
/**
 * Enable emitting of InteractionEntry live metrics to the debugger. Requires `enableBridgelessArchitecture`.
 */
export const cdpInteractionMetricsEnabled: Getter<boolean> = createNativeFlagGetter('cdpInteractionMetricsEnabled', false);
/**
 * Show the Android Modal dialog window after the mount frame instead of inside it, so adding the window and its first layout do not extend that frame.
 */
export const deferModalDialogShowAndroid: Getter<boolean> = createNativeFlagGetter('deferModalDialogShowAndroid', false);
/**
 * When enabled, cached PreparedLayout objects are shared across ParagraphShadowNodes without creating new JNI global references for differing React tags; new React tags are attached via a local JNI reference on mount.
 */
export const deferPreparedLayoutReactTagsToMountAndroid: Getter<boolean> = createNativeFlagGetter('deferPreparedLayoutReactTagsToMountAndroid', false);
/**
 * When enabled, iOS TextInput applies edits that JS transforms (e.g. maxLength truncation) incrementally after the UIKit text change delegate call returns, avoiding synchronous text and selection rewrites that can deadlock UIKeyboardTaskQueue.
 */
export const deferTextInputTruncationIOS: Getter<boolean> = createNativeFlagGetter('deferTextInputTruncationIOS', false);
/**
 * Dispatch view commands in mount item order.
 */
export const disableEarlyViewCommandExecution: Getter<boolean> = createNativeFlagGetter('disableEarlyViewCommandExecution', false);
/**
 * Make the batched-event-dispatch Choreographer frame callback one-shot on Android instead of re-posting itself every frame
 */
export const disableIdleEventDispatchFrameCallbackRearmAndroid: Getter<boolean> = createNativeFlagGetter('disableIdleEventDispatchFrameCallbackRearmAndroid', false);
/**
 * Stop re-arming the DISPATCH_UI Choreographer frame callback at vsync rate while no mount items are pending on Android; queueing new items re-arms it
 */
export const disableIdleMountItemFrameCallbackRearmAndroid: Getter<boolean> = createNativeFlagGetter('disableIdleMountItemFrameCallbackRearmAndroid', false);
/**
 * Prevent FabricMountingManager from reordering mountItems, which may lead to invalid state on the UI thread
 */
export const disableMountItemReorderingAndroid: Getter<boolean> = createNativeFlagGetter('disableMountItemReorderingAndroid', false);
/**
 * When enabled, the accessibilityOrder prop will propagate to native platforms and define the accessibility order.
 */
export const enableAccessibilityOrder: Getter<boolean> = createNativeFlagGetter('enableAccessibilityOrder', false);
/**
 * When enabled, Android will accumulate updates in rawProps to reduce the number of mounting instructions for cascading re-renders.
 */
export const enableAccumulatedUpdatesInRawPropsAndroid: Getter<boolean> = createNativeFlagGetter('enableAccumulatedUpdatesInRawPropsAndroid', false);
/**
 * When enabled, a text fragment that sets either `role` or `accessibilityRole` (the two are aliases) inherits neither.
 */
export const enableAliasedTextRoleInheritance: Getter<boolean> = createNativeFlagGetter('enableAliasedTextRoleInheritance', false);
/**
 * When enabled, layout queries (measure, measureInWindow, getBoundingClientRect, findNodeAtPoint) take into account the transforms that the Animation Backend applied to the mounted views without a ShadowTree commit, so that they match the mounted views.
 */
export const enableAnimatedTransformsInLayoutQueries: Getter<boolean> = createNativeFlagGetter('enableAnimatedTransformsInLayoutQueries', false);
/**
 * Runs multi-source image disk-cache checks asynchronously on Android.
 */
export const enableAsyncDiskCacheCheckInMultiSourceImageAndroid: Getter<boolean> = createNativeFlagGetter('enableAsyncDiskCacheCheckInMultiSourceImageAndroid', true);
/**
 * Feature flag to enable the new bridgeless architecture.
 */
export const enableBridgelessArchitecture: Getter<boolean> = createNativeFlagGetter('enableBridgelessArchitecture', true);
/**
 * Enable prop iterator setter-style construction of Props in C++ (this flag is not used in Java).
 */
export const enableCppPropsIteratorSetter: Getter<boolean> = createNativeFlagGetter('enableCppPropsIteratorSetter', false);
/**
 * This enables the fabric implementation of focus search so that we can focus clipped elements
 */
export const enableCustomFocusSearchOnClippedElementsAndroid: Getter<boolean> = createNativeFlagGetter('enableCustomFocusSearchOnClippedElementsAndroid', true);
/**
 * Enables destructor calls for ShadowTreeRevision in the background to reduce UI thread work.
 */
export const enableDestroyShadowTreeRevisionAsync: Getter<boolean> = createNativeFlagGetter('enableDestroyShadowTreeRevisionAsync', false);
/**
 * Emits Fabric mount and unmount mutations for whole subtrees directly into the output list.
 */
export const enableDirectSubtreeMutations: Getter<boolean> = createNativeFlagGetter('enableDirectSubtreeMutations', false);
/**
 * When enabled a subset of components will avoid double measurement on Android.
 */
export const enableDoubleMeasurementFixAndroid: Getter<boolean> = createNativeFlagGetter('enableDoubleMeasurementFixAndroid', false);
/**
 * Feature flag to configure eager attachment of the root view/initialisation of the JS code.
 */
export const enableEagerRootViewAttachment: Getter<boolean> = createNativeFlagGetter('enableEagerRootViewAttachment', false);
/**
 * When enabled, Android will disable Props 1.5 raw value merging when Props 2.0 is available.
 */
export const enableExclusivePropsUpdateAndroid: Getter<boolean> = createNativeFlagGetter('enableExclusivePropsUpdateAndroid', false);
/**
 * Enables Fabric commit branching to fix atomic JS updates.
 */
export const enableFabricCommitBranching: Getter<boolean> = createNativeFlagGetter('enableFabricCommitBranching', false);
/**
 * Enables Fabric commit branching merge to happen on the main thread to fix starvation problems.
 */
export const enableFabricCommitBranchingMergeOnMainThread: Getter<boolean> = createNativeFlagGetter('enableFabricCommitBranchingMergeOnMainThread', false);
/**
 * This feature flag enables logs for Fabric.
 */
export const enableFabricLogs: Getter<boolean> = createNativeFlagGetter('enableFabricLogs', false);
/**
 * Resolves a flex item's percentage minimum and maximum sizes against its container in strict layout conformance. When disabled, Yoga uses the container's owner during flex sizing.
 */
export const enableFlexItemPercentMinMaxAgainstContainerInStrictMode: Getter<boolean> = createNativeFlagGetter('enableFlexItemPercentMinMaxAgainstContainerInStrictMode', false);
/**
 * Enables CSS Flexbox §4.5 automatic minimum sizing under strict layout conformance. When enabled, a flex item with an undefined main-axis `min-width`/`min-height` under strict conformance receives a content-derived minimum size (per spec) instead of an undefined (0) minimum. Defaults off so the behaviour can be ramped independently of strict conformance.
 */
export const enableFlexboxAutoMinSizeInStrictMode: Getter<boolean> = createNativeFlagGetter('enableFlexboxAutoMinSizeInStrictMode', false);
/**
 * Exposes `flushSync` from the `react-native` package, with the same semantics as `flushSync` from `react-dom`.
 */
export const enableFlushSync: Getter<boolean> = createNativeFlagGetter('enableFlushSync', false);
/**
 * When mount items are queued while MountItemDispatcher is already dispatching on Android (e.g. from a synchronous state update), dispatch them in the same frame instead of deferring them to the next one.
 */
export const enableFollowUpMountItemDispatchAndroid: Getter<boolean> = createNativeFlagGetter('enableFollowUpMountItemDispatchAndroid', false);
/**
 * Adjusts iOS Text drawing frames for compressed explicit line heights.
 */
export const enableIOSCompressedTextFrameAdjustment: Getter<boolean> = createNativeFlagGetter('enableIOSCompressedTextFrameAdjustment', false);
/**
 * Applies base offset for each line of text separately on iOS.
 */
export const enableIOSTextBaselineOffsetPerLine: Getter<boolean> = createNativeFlagGetter('enableIOSTextBaselineOffsetPerLine', false);
/**
 * Lays text out on iOS with a text storage that posts no text storage notifications, so that measuring text on the JavaScript thread does not wait for an observer on the main queue.
 */
export const enableIOSTextStorageWithoutNotifications: Getter<boolean> = createNativeFlagGetter('enableIOSTextStorageWithoutNotifications', true);
/**
 * iOS Views will clip to their padding box vs border box
 */
export const enableIOSViewClipToPaddingBox: Getter<boolean> = createNativeFlagGetter('enableIOSViewClipToPaddingBox', false);
/**
 * iOS Views draw a solid border with one width, one color and equal circular corners with Core Animation instead of a border image, also when the View does not clip its content.
 */
export const enableIOSViewNativeUniformBorder: Getter<boolean> = createNativeFlagGetter('enableIOSViewNativeUniformBorder', false);
/**
 * On Android, stop polling frame callbacks for JavaScript timers when the queue is empty.
 */
export const enableIdleTimerStopAndroid: Getter<boolean> = createNativeFlagGetter('enableIdleTimerStopAndroid', false);
/**
 * When enabled, Android will build and initiate image prefetch requests on ImageShadowNode::layout
 */
export const enableImagePrefetchingAndroid: Getter<boolean> = createNativeFlagGetter('enableImagePrefetchingAndroid', false);
/**
 * When enabled, an iOS image that is requested with a size and decoded at full size (not downscaled to its view) is prepared for display on the background decode queue, instead of being decoded lazily on the main thread when Core Animation first draws it.
 */
export const enableImagePrepareForDisplayIOS: Getter<boolean> = createNativeFlagGetter('enableImagePrepareForDisplayIOS', true);
/**
 * When enabled, Image `tintColor` is handled as a true optional: any defined color is applied as a tint — including `transparent` (alpha 0), which renders the image invisible — and an unset value clears a previously applied tint. When disabled, the prior behavior is preserved, where a transparent `tintColor` is treated as unassigned and the image renders untinted.
 */
export const enableImageTransparentTintColor: Getter<boolean> = createNativeFlagGetter('enableImageTransparentTintColor', false);
/**
 * Dispatches state updates for content offset changes synchronously on the main thread.
 */
export const enableImmediateUpdateModeForContentOffsetChanges: Getter<boolean> = createNativeFlagGetter('enableImmediateUpdateModeForContentOffsetChanges', false);
/**
 * Apply ScrollContentView state updates synchronously on the main thread.
 */
export const enableImmediateUpdateModeForScrollContentView: Getter<boolean> = createNativeFlagGetter('enableImmediateUpdateModeForScrollContentView', false);
/**
 * When enabled, ReactNativeElement and ReadOnlyText expose the public EventTarget API (addEventListener, removeEventListener, dispatchEvent). When disabled, those methods are removed from those final classes.
 */
export const enableImperativeEvents: Getter<boolean> = createNativeFlagGetter('enableImperativeEvents', true);
/**
 * Enable ref.focus() and ref.blur() for all views, not just TextInput.
 */
export const enableImperativeFocus: Getter<boolean> = createNativeFlagGetter('enableImperativeFocus', false);
/**
 * Android views that declare a gesture-responder handler (e.g. PanResponder) register a no-op touch listener so they can be recognized as interactable.
 */
export const enableInteractableResponderViews: Getter<boolean> = createNativeFlagGetter('enableInteractableResponderViews', false);
/**
 * When enabled, inline text with a button role produces a ClickableSpan (like a link).
 */
export const enableInteractiveInlineButtons: Getter<boolean> = createNativeFlagGetter('enableInteractiveInlineButtons', false);
/**
 * This is to fix the issue with interop view manager where component descriptor lookup is causing ViewManager to preload.
 */
export const enableInteropViewManagerClassLookUpOptimizationIOS: Getter<boolean> = createNativeFlagGetter('enableInteropViewManagerClassLookUpOptimizationIOS', false);
/**
 * Enables the IntersectionObserver Web API in React Native.
 */
export const enableIntersectionObserverByDefault: Getter<boolean> = createNativeFlagGetter('enableIntersectionObserverByDefault', false);
/**
 * Enables key up/down/press events to be sent to JS from components
 */
export const enableKeyEvents: Getter<boolean> = createNativeFlagGetter('enableKeyEvents', false);
/**
 * When enabled, LayoutAnimations API will animate state changes on Android.
 */
export const enableLayoutAnimationsOnAndroid: Getter<boolean> = createNativeFlagGetter('enableLayoutAnimationsOnAndroid', false);
/**
 * When enabled, LayoutAnimations API will animate state changes on iOS.
 */
export const enableLayoutAnimationsOnIOS: Getter<boolean> = createNativeFlagGetter('enableLayoutAnimationsOnIOS', true);
/**
 * Enable NSNull conversion when handling module arguments on iOS
 */
export const enableModuleArgumentNSNullConversionIOS: Getter<boolean> = createNativeFlagGetter('enableModuleArgumentNSNullConversionIOS', false);
/**
 * When enabled, Android mounts transactions with the pull model (like iOS): the commit thread no longer pulls and builds the mount batch in schedulerShouldRenderTransactions. Instead the UI thread pulls the transaction itself at its next mount dispatch, builds the IntBufferBatchMountItem, and applies it synchronously. Requires `enableAccumulatedUpdatesInRawPropsAndroid` to be enabled as well, since a single pull may collapse several commits into one diff and therefore needs complete accumulated rawProps; when used together with Props 2.0, also enable `enableExclusivePropsUpdateAndroid` and `enablePropsUpdateReconciliationAndroid`.
 */
export const enableMountingCoordinatorPullModelAndroid: Getter<boolean> = createNativeFlagGetter('enableMountingCoordinatorPullModelAndroid', false);
/**
 * Enables the MutationObserver Web API in React Native.
 */
export const enableMutationObserverByDefault: Getter<boolean> = createNativeFlagGetter('enableMutationObserverByDefault', false);
/**
 * Parse CSS strings using the Fabric CSS parser instead of ViewConfig processing
 */
export const enableNativeCSSParsing: Getter<boolean> = createNativeFlagGetter('enableNativeCSSParsing', false);
/**
 * When enabled, an Android Image with `resizeMethod` 'auto' (the default) asks Fresco to downscale http and https images towards the size of the view when decoding, as it already does for local files and as iOS does. Tiled images (`resizeMode` 'repeat') are not resized. When disabled, only local file and content images are resized.
 */
export const enableNetworkImageResizingAndroid: Getter<boolean> = createNativeFlagGetter('enableNetworkImageResizingAndroid', false);
/**
 * Resolves percentage heights only against a definite owner height under strict layout conformance. When disabled, Yoga can resolve them against the available height of an indefinite owner.
 */
export const enablePercentHeightAgainstDefiniteOwnerInStrictMode: Getter<boolean> = createNativeFlagGetter('enablePercentHeightAgainstDefiniteOwnerInStrictMode', false);
/**
 * When enabled together with `enableAccumulatedUpdatesInRawPropsAndroid`, the Insert of a preallocated view only sends the difference between the props the view was preallocated with and the inserted props, instead of sending all props again on every Insert.
 */
export const enablePreallocatedPropsDiffOnInsertAndroid: Getter<boolean> = createNativeFlagGetter('enablePreallocatedPropsDiffOnInsertAndroid', false);
/**
 * Expose accessibility character locations for prepared text on Android 14 and later.
 */
export const enablePreparedTextAccessibilityCharacterLocations: Getter<boolean> = createNativeFlagGetter('enablePreparedTextAccessibilityCharacterLocations', false);
/**
 * Enables caching text layout artifacts for later reuse
 */
export const enablePreparedTextLayout: Getter<boolean> = createNativeFlagGetter('enablePreparedTextLayout', true);
/**
 * When enabled, Android will receive prop updates based on the differences between the last rendered shadow node and the last committed shadow node.
 */
export const enablePropsUpdateReconciliationAndroid: Getter<boolean> = createNativeFlagGetter('enablePropsUpdateReconciliationAndroid', false);
/**
 * Enables the ResizeObserver Web API in React Native.
 */
export const enableResizeObserverByDefault: Getter<boolean> = createNativeFlagGetter('enableResizeObserverByDefault', false);
/**
 * When enabled, it will use SwiftUI for filter effects like blur on iOS.
 */
export const enableSwiftUIBasedFilters: Getter<boolean> = createNativeFlagGetter('enableSwiftUIBasedFilters', true);
/**
 * Enables View Culling: as soon as a view goes off screen, it can be reused anywhere in the UI and pieced together with other items to create new UI elements.
 */
export const enableViewCulling: Getter<boolean> = createNativeFlagGetter('enableViewCulling', false);
/**
 * Enables View Recycling. When enabled, individual ViewManagers must still opt-in.
 */
export const enableViewRecycling: Getter<boolean> = createNativeFlagGetter('enableViewRecycling', false);
/**
 * Enables View Recycling for <Image> via ReactViewGroup/ReactViewManager.
 */
export const enableViewRecyclingForImage: Getter<boolean> = createNativeFlagGetter('enableViewRecyclingForImage', true);
/**
 * Enables View Recycling for <ScrollView> via ReactViewGroup/ReactViewManager.
 */
export const enableViewRecyclingForScrollView: Getter<boolean> = createNativeFlagGetter('enableViewRecyclingForScrollView', false);
/**
 * Enables View Recycling for <Text> via ReactTextView/ReactTextViewManager.
 */
export const enableViewRecyclingForText: Getter<boolean> = createNativeFlagGetter('enableViewRecyclingForText', true);
/**
 * Enables View Recycling for <View> via ReactViewGroup/ReactViewManager.
 */
export const enableViewRecyclingForView: Getter<boolean> = createNativeFlagGetter('enableViewRecyclingForView', true);
/**
 * Enables the experimental version of `VirtualViewContainerState`.
 */
export const enableVirtualViewContainerStateExperimental: Getter<boolean> = createNativeFlagGetter('enableVirtualViewContainerStateExperimental', false);
/**
 * Prevents a borderless ripple feedback underlay from projecting the entire view background on Android, which could hide the background and ripple.
 */
export const fixBorderlessRippleAndroid: Getter<boolean> = createNativeFlagGetter('fixBorderlessRippleAndroid', false);
/**
 * Uses the default event priority instead of the discreet event priority by default when dispatching events from Fabric to React.
 */
export const fixMappingOfEventPrioritiesBetweenFabricAndReact: Getter<boolean> = createNativeFlagGetter('fixMappingOfEventPrioritiesBetweenFabricAndReact', false);
/**
 * Flushes TextInput state updates synchronously on Android when a multiline input changes line count, so the new height mounts in the same frame instead of the content jumping. Pairs with enableFollowUpMountItemDispatchAndroid for updates that happen during mount dispatch.
 */
export const fixMultilineContentJumpAndroid: Getter<boolean> = createNativeFlagGetter('fixMultilineContentJumpAndroid', false);
/**
 * Dispatches `onMomentumScrollBegin` and `onMomentumScrollEnd` as an ordered pair for animated programmatic scrolls on iOS, and neither for non-animated programmatic scrolls.
 */
export const fixProgrammaticScrollMomentumEventsIOS: Getter<boolean> = createNativeFlagGetter('fixProgrammaticScrollMomentumEventsIOS', false);
/**
 * Grows lines of text with `lineHeight` to fit taller inline views instead of letting them overflow, keeps lines after an inline view at `lineHeight` on Android, and aligns inline views with the text baseline on iOS.
 */
export const fixTextInlineViewLineHeight: Getter<boolean> = createNativeFlagGetter('fixTextInlineViewLineHeight', false);
/**
 * Re-measures text and re-sends padding and overflow insets to mounted views when the pixel density changes, so text and padded views do not keep sizes from the old density.
 */
export const fixTextLayoutOnPixelDensityChange: Getter<boolean> = createNativeFlagGetter('fixTextLayoutOnPixelDensityChange', false);
/**
 * Fix flex basis computation to not apply FitContent constraint in the main axis for non-measure container nodes, preventing unnecessary re-measurement in scroll containers.
 */
export const fixYogaFlexBasisFitContentInMainAxis: Getter<boolean> = createNativeFlagGetter('fixYogaFlexBasisFitContentInMainAxis', false);
/**
 * Enable system assertion validating that Fusebox is configured with a single host. When set, the CDP backend will dynamically disable features (Perf and Network) in the event that multiple hosts are registered (undefined behaviour), and broadcast this over `ReactNativeApplication.systemStateChanged`.
 */
export const fuseboxAssertSingleHostState: Getter<boolean> = createNativeFlagGetter('fuseboxAssertSingleHostState', true);
/**
 * Flag determining if the React Native DevTools (Fusebox) CDP backend should be enabled in release builds. This flag is global and should not be changed across React Host lifetimes.
 */
export const fuseboxEnabledRelease: Getter<boolean> = createNativeFlagGetter('fuseboxEnabledRelease', false);
/**
 * Enable frame timings and screenshots support in the React Native DevTools CDP backend. This flag is global and should not be changed across React Host lifetimes.
 */
export const fuseboxFrameRecordingEnabled: Getter<boolean> = createNativeFlagGetter('fuseboxFrameRecordingEnabled', true);
/**
 * Enable Page.captureScreenshot CDP method support in the React Native DevTools CDP backend. This flag is global and should not be changed across React Host lifetimes.
 */
export const fuseboxScreenshotCaptureEnabled: Getter<boolean> = createNativeFlagGetter('fuseboxScreenshotCaptureEnabled', true);
/**
 * Enable reporting of WebSocket network events (`Network.webSocket*` CDP events) to the React Native DevTools CDP backend.
 */
export const fuseboxWebSocketEventsEnabled: Getter<boolean> = createNativeFlagGetter('fuseboxWebSocketEventsEnabled', true);
/**
 * Keep JS timers running on Android while the React host is paused, stopping them only when the React instance is destroyed. Matches iOS, where timers do not depend on host lifecycle.
 */
export const keepTimersRunningWhileHostPausedAndroid: Getter<boolean> = createNativeFlagGetter('keepTimersRunningWhileHostPausedAndroid', false);
/**
 * When enabled, uses optimized platform-specific paths to apply animated props synchronously. On Android, this uses a batched int/double buffer protocol with a single JNI call. Other platforms apply the props of each view through the existing synchronous update.
 */
export const optimizedAnimatedPropUpdates: Getter<boolean> = createNativeFlagGetter('optimizedAnimatedPropUpdates', false);
/**
 * Override props at mounting with synchronously mounted (i.e. direct manipulation) props from Native Animated.
 */
export const overrideBySynchronousMountPropsAtMountingAndroid: Getter<boolean> = createNativeFlagGetter('overrideBySynchronousMountPropsAtMountingAndroid', true);
/**
 * Enable reporting Performance Issues (`detail.devtools.performanceIssue`). Displayed in the V2 Performance Monitor and the "Performance Issues" sub-panel in DevTools.
 */
export const perfIssuesEnabled: Getter<boolean> = createNativeFlagGetter('perfIssuesEnabled', false);
/**
 * Enable the V2 in-app Performance Monitor. This flag is global and should not be changed across React Host lifetimes.
 */
export const perfMonitorV2Enabled: Getter<boolean> = createNativeFlagGetter('perfMonitorV2Enabled', false);
/**
 * Number cached PreparedLayouts in TextLayoutManager cache
 */
export const preparedTextCacheSize: Getter<number> = createNativeFlagGetter('preparedTextCacheSize', 1000);
/**
 * Enables a new mechanism in ShadowTree to prevent problems caused by multiple threads trying to commit concurrently. If a thread tries to commit a few times unsuccessfully, it will acquire a lock and try again.
 */
export const preventShadowTreeCommitExhaustion: Getter<boolean> = createNativeFlagGetter('preventShadowTreeCommitExhaustion', false);
/**
 * Use the redesigned RedBox error overlay on Android, styled to match the LogBox visual language.
 */
export const redBoxV2Android: Getter<boolean> = createNativeFlagGetter('redBoxV2Android', false);
/**
 * Use the redesigned RedBox error overlay on iOS, styled to match the LogBox visual language.
 */
export const redBoxV2IOS: Getter<boolean> = createNativeFlagGetter('redBoxV2IOS', false);
/**
 * Queue overlapping iOS Modal presentations per presenting view controller until the active modal finishes dismissing.
 */
export const serializeModalPresentationIOS: Getter<boolean> = createNativeFlagGetter('serializeModalPresentationIOS', false);
/**
 * Function used to enable / disable Pressibility from using W3C Pointer Events for its hover callbacks
 */
export const shouldPressibilityUseW3CPointerEventsForHover: Getter<boolean> = createNativeFlagGetter('shouldPressibilityUseW3CPointerEventsForHover', false);
/**
 * Do not emit touchcancel from Android ScrollView, instead native topScroll event will trigger responder transfer and terminate in RN renderer.
 */
export const shouldTriggerResponderTransferOnScrollAndroid: Getter<boolean> = createNativeFlagGetter('shouldTriggerResponderTransferOnScrollAndroid', false);
/**
 * Skip activity identity assertion in ReactHostImpl::onHostPause()
 */
export const skipActivityIdentityAssertionOnHostPause: Getter<boolean> = createNativeFlagGetter('skipActivityIdentityAssertionOnHostPause', false);
/**
 * Skip native prop metadata generation on Android for view managers with custom delegates. Requires their components to use static view configs.
 */
export const skipNativePropsForViewManagerWithDelegateAndroid: Getter<boolean> = createNativeFlagGetter('skipNativePropsForViewManagerWithDelegateAndroid', false);
/**
 * When a node changes, the differ leaves out its children that are unchanged in both trees instead of describing and comparing them.
 */
export const skipUnchangedChildrenInDifferentiator: Getter<boolean> = createNativeFlagGetter('skipUnchangedChildrenInDifferentiator', false);
/**
 * When enabled, an Android Image sends only the load events (load start, progress, load, load end, error) that have a JS handler, instead of all of them once any load handler is set.
 */
export const skipUnhandledImageLoadEventsAndroid: Getter<boolean> = createNativeFlagGetter('skipUnhandledImageLoadEventsAndroid', false);
/**
 * Override getClipBounds on Android views to return the padding box when overflow is hidden
 */
export const syncAndroidClipBoundsWithOverflow: Getter<boolean> = createNativeFlagGetter('syncAndroidClipBoundsWithOverflow', false);
/**
 * Enables storing js caller stack when creating promise in native module. This is useful in case of Promise rejection and tracing the cause.
 */
export const traceTurboModulePromiseRejectionsOnAndroid: Getter<boolean> = createNativeFlagGetter('traceTurboModulePromiseRejectionsOnAndroid', false);
/**
 * When enabled, runtime shadow node references will be updated during the commit. This allows running RSNRU from any thread without corrupting the renderer state.
 */
export const updateRuntimeShadowNodeReferencesOnCommit: Getter<boolean> = createNativeFlagGetter('updateRuntimeShadowNodeReferencesOnCommit', false);
/**
 * When enabled, runtime shadow node references will be updated during the commit only on the allowed thread.
 */
export const updateRuntimeShadowNodeReferencesOnCommitThread: Getter<boolean> = createNativeFlagGetter('updateRuntimeShadowNodeReferencesOnCommitThread', false);
/**
 * Should this application enable the Fabric Interop Layer for Android? If yes, the application will behave so that it can accept non-Fabric components and render them on Fabric. This toggle is controlling extra logic such as custom event dispatching that are needed for the Fabric Interop Layer to work correctly.
 */
export const useFabricInterop: Getter<boolean> = createNativeFlagGetter('useFabricInterop', true);
/**
 * When enabled, PreparedLayout instances are stored in a Java-heap cache keyed by opaque ID (managed by C++ handle lifetime) rather than held via JNI global references.
 */
export const useJavaPreparedLayoutCacheAndroid: Getter<boolean> = createNativeFlagGetter('useJavaPreparedLayoutCacheAndroid', false);
/**
 * When enabled, the native view configs are used in bridgeless mode.
 */
export const useNativeViewConfigsInBridgelessMode: Getter<boolean> = createNativeFlagGetter('useNativeViewConfigsInBridgelessMode', false);
/**
 * When enabled, ReactScrollView will extend NestedScrollView instead of ScrollView on Android for improved nested scrolling support.
 */
export const useNestedScrollViewAndroid: Getter<boolean> = createNativeFlagGetter('useNestedScrollViewAndroid', false);
/**
 * Use shared animation backend in C++ Animated
 */
export const useSharedAnimatedBackend: Getter<boolean> = createNativeFlagGetter('useSharedAnimatedBackend', false);
/**
 * Use Trait::hidden on Android
 */
export const useTraitHiddenOnAndroid: Getter<boolean> = createNativeFlagGetter('useTraitHiddenOnAndroid', false);
/**
 * In Bridgeless mode, should legacy NativeModules use the TurboModule system?
 */
export const useTurboModuleInterop: Getter<boolean> = createNativeFlagGetter('useTurboModuleInterop', false);
/**
 * Keeps the window density in the screen display metrics instead of the physical display density, so text is measured at the density the window renders at.
 */
export const useWindowDensityForDisplayMetricsAndroid: Getter<boolean> = createNativeFlagGetter('useWindowDensityForDisplayMetricsAndroid', false);
/**
 * Outset the culling context frame with the provided ratio. The culling context frame size will be outset by width * ratio on the left and right, and height * ratio on the top and bottom.
 */
export const viewCullingOutsetRatio: Getter<number> = createNativeFlagGetter('viewCullingOutsetRatio', 0);
/**
 * Enable the View Transition API for animating transitions between views.
 */
export const viewTransitionEnabled: Getter<boolean> = createNativeFlagGetter('viewTransitionEnabled', false);
/**
 * Use hardware bitmaps for view transition snapshots on Android.
 */
export const viewTransitionUseHardwareBitmapAndroid: Getter<boolean> = createNativeFlagGetter('viewTransitionUseHardwareBitmapAndroid', false);
/**
 * Initial prerender ratio for VirtualView.
 */
export const virtualViewPrerenderRatio: Getter<number> = createNativeFlagGetter('virtualViewPrerenderRatio', 5);

/**
 * Overrides the feature flags with the provided methods.
 * NOTE: Only JS-only flags can be overridden from JavaScript using this API.
 */
export const override = setOverrides;
