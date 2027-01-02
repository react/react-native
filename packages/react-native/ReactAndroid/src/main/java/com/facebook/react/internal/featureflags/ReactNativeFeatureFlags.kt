/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @generated SignedSource<<dbf4ab2abc6d9a494c7767d9246d2559>>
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

import androidx.annotation.VisibleForTesting

/**
 * This object provides access to internal React Native feature flags.
 *
 * All the methods are thread-safe if you handle `override` correctly.
 */
public object ReactNativeFeatureFlags {
  private var accessorProvider: () -> ReactNativeFeatureFlagsAccessor = { ReactNativeFeatureFlagsCxxAccessor() }
  private var accessor: ReactNativeFeatureFlagsAccessor = accessorProvider()

  /**
   * Common flag for testing. Do NOT modify.
   */
  @JvmStatic
  public fun commonTestFlag(): Boolean = accessor.commonTestFlag()

  /**
   * Enable emitting of InteractionEntry live metrics to the debugger. Requires `enableBridgelessArchitecture`.
   */
  @JvmStatic
  public fun cdpInteractionMetricsEnabled(): Boolean = accessor.cdpInteractionMetricsEnabled()

  /**
   * Show the Android Modal dialog window after the mount frame instead of inside it, so adding the window and its first layout do not extend that frame.
   */
  @JvmStatic
  public fun deferModalDialogShowAndroid(): Boolean = accessor.deferModalDialogShowAndroid()

  /**
   * When enabled, cached PreparedLayout objects are shared across ParagraphShadowNodes without creating new JNI global references for differing React tags; new React tags are attached via a local JNI reference on mount.
   */
  @JvmStatic
  public fun deferPreparedLayoutReactTagsToMountAndroid(): Boolean = accessor.deferPreparedLayoutReactTagsToMountAndroid()

  /**
   * When enabled, iOS TextInput applies edits that JS transforms (e.g. maxLength truncation) incrementally after the UIKit text change delegate call returns, avoiding synchronous text and selection rewrites that can deadlock UIKeyboardTaskQueue.
   */
  @JvmStatic
  public fun deferTextInputTruncationIOS(): Boolean = accessor.deferTextInputTruncationIOS()

  /**
   * Dispatch view commands in mount item order.
   */
  @JvmStatic
  public fun disableEarlyViewCommandExecution(): Boolean = accessor.disableEarlyViewCommandExecution()

  /**
   * Make the batched-event-dispatch Choreographer frame callback one-shot on Android instead of re-posting itself every frame
   */
  @JvmStatic
  public fun disableIdleEventDispatchFrameCallbackRearmAndroid(): Boolean = accessor.disableIdleEventDispatchFrameCallbackRearmAndroid()

  /**
   * Stop re-arming the DISPATCH_UI Choreographer frame callback at vsync rate while no mount items are pending on Android; queueing new items re-arms it
   */
  @JvmStatic
  public fun disableIdleMountItemFrameCallbackRearmAndroid(): Boolean = accessor.disableIdleMountItemFrameCallbackRearmAndroid()

  /**
   * Prevent FabricMountingManager from reordering mountItems, which may lead to invalid state on the UI thread
   */
  @JvmStatic
  public fun disableMountItemReorderingAndroid(): Boolean = accessor.disableMountItemReorderingAndroid()

  /**
   * When enabled, the accessibilityOrder prop will propagate to native platforms and define the accessibility order.
   */
  @JvmStatic
  public fun enableAccessibilityOrder(): Boolean = accessor.enableAccessibilityOrder()

  /**
   * When enabled, Android will accumulate updates in rawProps to reduce the number of mounting instructions for cascading re-renders.
   */
  @JvmStatic
  public fun enableAccumulatedUpdatesInRawPropsAndroid(): Boolean = accessor.enableAccumulatedUpdatesInRawPropsAndroid()

  /**
   * When enabled, a text fragment that sets either `role` or `accessibilityRole` (the two are aliases) inherits neither.
   */
  @JvmStatic
  public fun enableAliasedTextRoleInheritance(): Boolean = accessor.enableAliasedTextRoleInheritance()

  /**
   * When enabled, C++ Animated with the shared animation backend treats an event-driven animation (such as a native-driver Animated.event on scroll) as finished only on a frame with no new event since the previous frame, instead of on every frame of the scroll. This avoids re-running all event drivers and a full props sync on every scroll frame.
   */
  @JvmStatic
  public fun enableAnimatedEventEndOnIdleFrame(): Boolean = accessor.enableAnimatedEventEndOnIdleFrame()

  /**
   * When enabled, layout queries (measure, measureInWindow, getBoundingClientRect, findNodeAtPoint) take into account the transforms that the Animation Backend applied to the mounted views without a ShadowTree commit, so that they match the mounted views.
   */
  @JvmStatic
  public fun enableAnimatedTransformsInLayoutQueries(): Boolean = accessor.enableAnimatedTransformsInLayoutQueries()

  /**
   * Runs multi-source image disk-cache checks asynchronously on Android.
   */
  @JvmStatic
  public fun enableAsyncDiskCacheCheckInMultiSourceImageAndroid(): Boolean = accessor.enableAsyncDiskCacheCheckInMultiSourceImageAndroid()

  /**
   * Feature flag to enable the new bridgeless architecture.
   */
  @JvmStatic
  public fun enableBridgelessArchitecture(): Boolean = accessor.enableBridgelessArchitecture()

  /**
   * Enable prop iterator setter-style construction of Props in C++ (this flag is not used in Java).
   */
  @JvmStatic
  public fun enableCppPropsIteratorSetter(): Boolean = accessor.enableCppPropsIteratorSetter()

  /**
   * This enables the fabric implementation of focus search so that we can focus clipped elements
   */
  @JvmStatic
  public fun enableCustomFocusSearchOnClippedElementsAndroid(): Boolean = accessor.enableCustomFocusSearchOnClippedElementsAndroid()

  /**
   * Enables destructor calls for ShadowTreeRevision in the background to reduce UI thread work.
   */
  @JvmStatic
  public fun enableDestroyShadowTreeRevisionAsync(): Boolean = accessor.enableDestroyShadowTreeRevisionAsync()

  /**
   * Emits Fabric mount and unmount mutations for whole subtrees directly into the output list.
   */
  @JvmStatic
  public fun enableDirectSubtreeMutations(): Boolean = accessor.enableDirectSubtreeMutations()

  /**
   * When enabled a subset of components will avoid double measurement on Android.
   */
  @JvmStatic
  public fun enableDoubleMeasurementFixAndroid(): Boolean = accessor.enableDoubleMeasurementFixAndroid()

  /**
   * Feature flag to configure eager attachment of the root view/initialisation of the JS code.
   */
  @JvmStatic
  public fun enableEagerRootViewAttachment(): Boolean = accessor.enableEagerRootViewAttachment()

  /**
   * When enabled, Android will disable Props 1.5 raw value merging when Props 2.0 is available.
   */
  @JvmStatic
  public fun enableExclusivePropsUpdateAndroid(): Boolean = accessor.enableExclusivePropsUpdateAndroid()

  /**
   * Enables Fabric commit branching to fix atomic JS updates.
   */
  @JvmStatic
  public fun enableFabricCommitBranching(): Boolean = accessor.enableFabricCommitBranching()

  /**
   * Enables Fabric commit branching merge to happen on the main thread to fix starvation problems.
   */
  @JvmStatic
  public fun enableFabricCommitBranchingMergeOnMainThread(): Boolean = accessor.enableFabricCommitBranchingMergeOnMainThread()

  /**
   * This feature flag enables logs for Fabric.
   */
  @JvmStatic
  public fun enableFabricLogs(): Boolean = accessor.enableFabricLogs()

  /**
   * Resolves a flex item's percentage minimum and maximum sizes against its container in strict layout conformance. When disabled, Yoga uses the container's owner during flex sizing.
   */
  @JvmStatic
  public fun enableFlexItemPercentMinMaxAgainstContainerInStrictMode(): Boolean = accessor.enableFlexItemPercentMinMaxAgainstContainerInStrictMode()

  /**
   * Enables CSS Flexbox §4.5 automatic minimum sizing under strict layout conformance. When enabled, a flex item with an undefined main-axis `min-width`/`min-height` under strict conformance receives a content-derived minimum size (per spec) instead of an undefined (0) minimum. Defaults off so the behaviour can be ramped independently of strict conformance.
   */
  @JvmStatic
  public fun enableFlexboxAutoMinSizeInStrictMode(): Boolean = accessor.enableFlexboxAutoMinSizeInStrictMode()

  /**
   * Exposes `flushSync` from the `react-native` package, with the same semantics as `flushSync` from `react-dom`.
   */
  @JvmStatic
  public fun enableFlushSync(): Boolean = accessor.enableFlushSync()

  /**
   * When mount items are queued while MountItemDispatcher is already dispatching on Android (e.g. from a synchronous state update), dispatch them in the same frame instead of deferring them to the next one.
   */
  @JvmStatic
  public fun enableFollowUpMountItemDispatchAndroid(): Boolean = accessor.enableFollowUpMountItemDispatchAndroid()

  /**
   * Adjusts iOS Text drawing frames for compressed explicit line heights.
   */
  @JvmStatic
  public fun enableIOSCompressedTextFrameAdjustment(): Boolean = accessor.enableIOSCompressedTextFrameAdjustment()

  /**
   * Applies base offset for each line of text separately on iOS.
   */
  @JvmStatic
  public fun enableIOSTextBaselineOffsetPerLine(): Boolean = accessor.enableIOSTextBaselineOffsetPerLine()

  /**
   * Lays text out on iOS with a text storage that posts no text storage notifications, so that measuring text on the JavaScript thread does not wait for an observer on the main queue.
   */
  @JvmStatic
  public fun enableIOSTextStorageWithoutNotifications(): Boolean = accessor.enableIOSTextStorageWithoutNotifications()

  /**
   * iOS Views will clip to their padding box vs border box
   */
  @JvmStatic
  public fun enableIOSViewClipToPaddingBox(): Boolean = accessor.enableIOSViewClipToPaddingBox()

  /**
   * iOS Views draw a solid border with one width, one color and equal circular corners with Core Animation instead of a border image, also when the View does not clip its content.
   */
  @JvmStatic
  public fun enableIOSViewNativeUniformBorder(): Boolean = accessor.enableIOSViewNativeUniformBorder()

  /**
   * On Android, stop polling frame callbacks for JavaScript timers when the queue is empty.
   */
  @JvmStatic
  public fun enableIdleTimerStopAndroid(): Boolean = accessor.enableIdleTimerStopAndroid()

  /**
   * When enabled, Android will build and initiate image prefetch requests on ImageShadowNode::layout
   */
  @JvmStatic
  public fun enableImagePrefetchingAndroid(): Boolean = accessor.enableImagePrefetchingAndroid()

  /**
   * When enabled, an iOS image that is requested with a size and decoded at full size (not downscaled to its view) is prepared for display on the background decode queue, instead of being decoded lazily on the main thread when Core Animation first draws it.
   */
  @JvmStatic
  public fun enableImagePrepareForDisplayIOS(): Boolean = accessor.enableImagePrepareForDisplayIOS()

  /**
   * When enabled, Image `tintColor` is handled as a true optional: any defined color is applied as a tint — including `transparent` (alpha 0), which renders the image invisible — and an unset value clears a previously applied tint. When disabled, the prior behavior is preserved, where a transparent `tintColor` is treated as unassigned and the image renders untinted.
   */
  @JvmStatic
  public fun enableImageTransparentTintColor(): Boolean = accessor.enableImageTransparentTintColor()

  /**
   * Dispatches state updates for content offset changes synchronously on the main thread.
   */
  @JvmStatic
  public fun enableImmediateUpdateModeForContentOffsetChanges(): Boolean = accessor.enableImmediateUpdateModeForContentOffsetChanges()

  /**
   * Apply ScrollContentView state updates synchronously on the main thread.
   */
  @JvmStatic
  public fun enableImmediateUpdateModeForScrollContentView(): Boolean = accessor.enableImmediateUpdateModeForScrollContentView()

  /**
   * When enabled, ReactNativeElement and ReadOnlyText expose the public EventTarget API (addEventListener, removeEventListener, dispatchEvent). When disabled, those methods are removed from those final classes.
   */
  @JvmStatic
  public fun enableImperativeEvents(): Boolean = accessor.enableImperativeEvents()

  /**
   * Enable ref.focus() and ref.blur() for all views, not just TextInput.
   */
  @JvmStatic
  public fun enableImperativeFocus(): Boolean = accessor.enableImperativeFocus()

  /**
   * Android views that declare a gesture-responder handler (e.g. PanResponder) register a no-op touch listener so they can be recognized as interactable.
   */
  @JvmStatic
  public fun enableInteractableResponderViews(): Boolean = accessor.enableInteractableResponderViews()

  /**
   * When enabled, inline text with a button role produces a ClickableSpan (like a link).
   */
  @JvmStatic
  public fun enableInteractiveInlineButtons(): Boolean = accessor.enableInteractiveInlineButtons()

  /**
   * This is to fix the issue with interop view manager where component descriptor lookup is causing ViewManager to preload.
   */
  @JvmStatic
  public fun enableInteropViewManagerClassLookUpOptimizationIOS(): Boolean = accessor.enableInteropViewManagerClassLookUpOptimizationIOS()

  /**
   * Enables the IntersectionObserver Web API in React Native.
   */
  @JvmStatic
  public fun enableIntersectionObserverByDefault(): Boolean = accessor.enableIntersectionObserverByDefault()

  /**
   * Enables key up/down/press events to be sent to JS from components
   */
  @JvmStatic
  public fun enableKeyEvents(): Boolean = accessor.enableKeyEvents()

  /**
   * When enabled, LayoutAnimations API will animate state changes on Android.
   */
  @JvmStatic
  public fun enableLayoutAnimationsOnAndroid(): Boolean = accessor.enableLayoutAnimationsOnAndroid()

  /**
   * When enabled, LayoutAnimations API will animate state changes on iOS.
   */
  @JvmStatic
  public fun enableLayoutAnimationsOnIOS(): Boolean = accessor.enableLayoutAnimationsOnIOS()

  /**
   * Enable NSNull conversion when handling module arguments on iOS
   */
  @JvmStatic
  public fun enableModuleArgumentNSNullConversionIOS(): Boolean = accessor.enableModuleArgumentNSNullConversionIOS()

  /**
   * When enabled, Android mounts transactions with the pull model (like iOS): the commit thread no longer pulls and builds the mount batch in schedulerShouldRenderTransactions. Instead the UI thread pulls the transaction itself at its next mount dispatch, builds the IntBufferBatchMountItem, and applies it synchronously. Requires `enableAccumulatedUpdatesInRawPropsAndroid` to be enabled as well, since a single pull may collapse several commits into one diff and therefore needs complete accumulated rawProps; when used together with Props 2.0, also enable `enableExclusivePropsUpdateAndroid` and `enablePropsUpdateReconciliationAndroid`.
   */
  @JvmStatic
  public fun enableMountingCoordinatorPullModelAndroid(): Boolean = accessor.enableMountingCoordinatorPullModelAndroid()

  /**
   * Enables the MutationObserver Web API in React Native.
   */
  @JvmStatic
  public fun enableMutationObserverByDefault(): Boolean = accessor.enableMutationObserverByDefault()

  /**
   * Parse CSS strings using the Fabric CSS parser instead of ViewConfig processing
   */
  @JvmStatic
  public fun enableNativeCSSParsing(): Boolean = accessor.enableNativeCSSParsing()

  /**
   * When enabled, an Android Image with `resizeMethod` 'auto' (the default) asks Fresco to downscale http and https images towards the size of the view when decoding, as it already does for local files and as iOS does. Tiled images (`resizeMode` 'repeat') are not resized. When disabled, only local file and content images are resized.
   */
  @JvmStatic
  public fun enableNetworkImageResizingAndroid(): Boolean = accessor.enableNetworkImageResizingAndroid()

  /**
   * Resolves percentage heights only against a definite owner height under strict layout conformance. When disabled, Yoga can resolve them against the available height of an indefinite owner.
   */
  @JvmStatic
  public fun enablePercentHeightAgainstDefiniteOwnerInStrictMode(): Boolean = accessor.enablePercentHeightAgainstDefiniteOwnerInStrictMode()

  /**
   * When enabled together with `enableAccumulatedUpdatesInRawPropsAndroid`, the Insert of a preallocated view only sends the difference between the props the view was preallocated with and the inserted props, instead of sending all props again on every Insert.
   */
  @JvmStatic
  public fun enablePreallocatedPropsDiffOnInsertAndroid(): Boolean = accessor.enablePreallocatedPropsDiffOnInsertAndroid()

  /**
   * Expose accessibility character locations for prepared text on Android 14 and later.
   */
  @JvmStatic
  public fun enablePreparedTextAccessibilityCharacterLocations(): Boolean = accessor.enablePreparedTextAccessibilityCharacterLocations()

  /**
   * Enables caching text layout artifacts for later reuse
   */
  @JvmStatic
  public fun enablePreparedTextLayout(): Boolean = accessor.enablePreparedTextLayout()

  /**
   * When enabled, Android will receive prop updates based on the differences between the last rendered shadow node and the last committed shadow node.
   */
  @JvmStatic
  public fun enablePropsUpdateReconciliationAndroid(): Boolean = accessor.enablePropsUpdateReconciliationAndroid()

  /**
   * Enables the ResizeObserver Web API in React Native.
   */
  @JvmStatic
  public fun enableResizeObserverByDefault(): Boolean = accessor.enableResizeObserverByDefault()

  /**
   * When enabled, it will use SwiftUI for filter effects like blur on iOS.
   */
  @JvmStatic
  public fun enableSwiftUIBasedFilters(): Boolean = accessor.enableSwiftUIBasedFilters()

  /**
   * On Android, stop polling frame callbacks while JavaScript timers wait for a distant deadline.
   */
  @JvmStatic
  public fun enableTimerSleepAndroid(): Boolean = accessor.enableTimerSleepAndroid()

  /**
   * Enables View Culling: as soon as a view goes off screen, it can be reused anywhere in the UI and pieced together with other items to create new UI elements.
   */
  @JvmStatic
  public fun enableViewCulling(): Boolean = accessor.enableViewCulling()

  /**
   * Enables View Recycling. When enabled, individual ViewManagers must still opt-in.
   */
  @JvmStatic
  public fun enableViewRecycling(): Boolean = accessor.enableViewRecycling()

  /**
   * Enables View Recycling for <Image> via ReactViewGroup/ReactViewManager.
   */
  @JvmStatic
  public fun enableViewRecyclingForImage(): Boolean = accessor.enableViewRecyclingForImage()

  /**
   * Enables View Recycling for <ScrollView> via ReactViewGroup/ReactViewManager.
   */
  @JvmStatic
  public fun enableViewRecyclingForScrollView(): Boolean = accessor.enableViewRecyclingForScrollView()

  /**
   * Enables View Recycling for <Text> via ReactTextView/ReactTextViewManager.
   */
  @JvmStatic
  public fun enableViewRecyclingForText(): Boolean = accessor.enableViewRecyclingForText()

  /**
   * Enables View Recycling for <View> via ReactViewGroup/ReactViewManager.
   */
  @JvmStatic
  public fun enableViewRecyclingForView(): Boolean = accessor.enableViewRecyclingForView()

  /**
   * Enables the experimental version of `VirtualViewContainerState`.
   */
  @JvmStatic
  public fun enableVirtualViewContainerStateExperimental(): Boolean = accessor.enableVirtualViewContainerStateExperimental()

  /**
   * Prevents a borderless ripple feedback underlay from projecting the entire view background on Android, which could hide the background and ripple.
   */
  @JvmStatic
  public fun fixBorderlessRippleAndroid(): Boolean = accessor.fixBorderlessRippleAndroid()

  /**
   * Uses the default event priority instead of the discreet event priority by default when dispatching events from Fabric to React.
   */
  @JvmStatic
  public fun fixMappingOfEventPrioritiesBetweenFabricAndReact(): Boolean = accessor.fixMappingOfEventPrioritiesBetweenFabricAndReact()

  /**
   * Flushes TextInput state updates synchronously on Android when a multiline input changes line count, so the new height mounts in the same frame instead of the content jumping. Pairs with enableFollowUpMountItemDispatchAndroid for updates that happen during mount dispatch.
   */
  @JvmStatic
  public fun fixMultilineContentJumpAndroid(): Boolean = accessor.fixMultilineContentJumpAndroid()

  /**
   * Dispatches `onMomentumScrollBegin` and `onMomentumScrollEnd` as an ordered pair for animated programmatic scrolls on iOS, and neither for non-animated programmatic scrolls.
   */
  @JvmStatic
  public fun fixProgrammaticScrollMomentumEventsIOS(): Boolean = accessor.fixProgrammaticScrollMomentumEventsIOS()

  /**
   * Grows lines of text with `lineHeight` to fit taller inline views instead of letting them overflow, keeps lines after an inline view at `lineHeight` on Android, and aligns inline views with the text baseline on iOS.
   */
  @JvmStatic
  public fun fixTextInlineViewLineHeight(): Boolean = accessor.fixTextInlineViewLineHeight()

  /**
   * Re-measures text and re-sends padding and overflow insets to mounted views when the pixel density changes, so text and padded views do not keep sizes from the old density.
   */
  @JvmStatic
  public fun fixTextLayoutOnPixelDensityChange(): Boolean = accessor.fixTextLayoutOnPixelDensityChange()

  /**
   * Fix flex basis computation to not apply FitContent constraint in the main axis for non-measure container nodes, preventing unnecessary re-measurement in scroll containers.
   */
  @JvmStatic
  public fun fixYogaFlexBasisFitContentInMainAxis(): Boolean = accessor.fixYogaFlexBasisFitContentInMainAxis()

  /**
   * Enable system assertion validating that Fusebox is configured with a single host. When set, the CDP backend will dynamically disable features (Perf and Network) in the event that multiple hosts are registered (undefined behaviour), and broadcast this over `ReactNativeApplication.systemStateChanged`.
   */
  @JvmStatic
  public fun fuseboxAssertSingleHostState(): Boolean = accessor.fuseboxAssertSingleHostState()

  /**
   * Flag determining if the React Native DevTools (Fusebox) CDP backend should be enabled in release builds. This flag is global and should not be changed across React Host lifetimes.
   */
  @JvmStatic
  public fun fuseboxEnabledRelease(): Boolean = accessor.fuseboxEnabledRelease()

  /**
   * Enable frame timings and screenshots support in the React Native DevTools CDP backend. This flag is global and should not be changed across React Host lifetimes.
   */
  @JvmStatic
  public fun fuseboxFrameRecordingEnabled(): Boolean = accessor.fuseboxFrameRecordingEnabled()

  /**
   * Enable Page.captureScreenshot CDP method support in the React Native DevTools CDP backend. This flag is global and should not be changed across React Host lifetimes.
   */
  @JvmStatic
  public fun fuseboxScreenshotCaptureEnabled(): Boolean = accessor.fuseboxScreenshotCaptureEnabled()

  /**
   * Enable reporting of WebSocket network events (`Network.webSocket*` CDP events) to the React Native DevTools CDP backend.
   */
  @JvmStatic
  public fun fuseboxWebSocketEventsEnabled(): Boolean = accessor.fuseboxWebSocketEventsEnabled()

  /**
   * Keep JS timers running on Android while the React host is paused, stopping them only when the React instance is destroyed. Matches iOS, where timers do not depend on host lifecycle.
   */
  @JvmStatic
  public fun keepTimersRunningWhileHostPausedAndroid(): Boolean = accessor.keepTimersRunningWhileHostPausedAndroid()

  /**
   * When enabled, uses optimized platform-specific paths to apply animated props synchronously. On Android, this uses a batched int/double buffer protocol with a single JNI call. Other platforms apply the props of each view through the existing synchronous update.
   */
  @JvmStatic
  public fun optimizedAnimatedPropUpdates(): Boolean = accessor.optimizedAnimatedPropUpdates()

  /**
   * Override props at mounting with synchronously mounted (i.e. direct manipulation) props from Native Animated.
   */
  @JvmStatic
  public fun overrideBySynchronousMountPropsAtMountingAndroid(): Boolean = accessor.overrideBySynchronousMountPropsAtMountingAndroid()

  /**
   * Enable reporting Performance Issues (`detail.devtools.performanceIssue`). Displayed in the V2 Performance Monitor and the "Performance Issues" sub-panel in DevTools.
   */
  @JvmStatic
  public fun perfIssuesEnabled(): Boolean = accessor.perfIssuesEnabled()

  /**
   * Enable the V2 in-app Performance Monitor. This flag is global and should not be changed across React Host lifetimes.
   */
  @JvmStatic
  public fun perfMonitorV2Enabled(): Boolean = accessor.perfMonitorV2Enabled()

  /**
   * Number cached PreparedLayouts in TextLayoutManager cache
   */
  @JvmStatic
  public fun preparedTextCacheSize(): Double = accessor.preparedTextCacheSize()

  /**
   * Enables a new mechanism in ShadowTree to prevent problems caused by multiple threads trying to commit concurrently. If a thread tries to commit a few times unsuccessfully, it will acquire a lock and try again.
   */
  @JvmStatic
  public fun preventShadowTreeCommitExhaustion(): Boolean = accessor.preventShadowTreeCommitExhaustion()

  /**
   * Use the redesigned RedBox error overlay on Android, styled to match the LogBox visual language.
   */
  @JvmStatic
  public fun redBoxV2Android(): Boolean = accessor.redBoxV2Android()

  /**
   * Use the redesigned RedBox error overlay on iOS, styled to match the LogBox visual language.
   */
  @JvmStatic
  public fun redBoxV2IOS(): Boolean = accessor.redBoxV2IOS()

  /**
   * Queue overlapping iOS Modal presentations per presenting view controller until the active modal finishes dismissing.
   */
  @JvmStatic
  public fun serializeModalPresentationIOS(): Boolean = accessor.serializeModalPresentationIOS()

  /**
   * Function used to enable / disable Pressibility from using W3C Pointer Events for its hover callbacks
   */
  @JvmStatic
  public fun shouldPressibilityUseW3CPointerEventsForHover(): Boolean = accessor.shouldPressibilityUseW3CPointerEventsForHover()

  /**
   * Do not emit touchcancel from Android ScrollView, instead native topScroll event will trigger responder transfer and terminate in RN renderer.
   */
  @JvmStatic
  public fun shouldTriggerResponderTransferOnScrollAndroid(): Boolean = accessor.shouldTriggerResponderTransferOnScrollAndroid()

  /**
   * Skip activity identity assertion in ReactHostImpl::onHostPause()
   */
  @JvmStatic
  public fun skipActivityIdentityAssertionOnHostPause(): Boolean = accessor.skipActivityIdentityAssertionOnHostPause()

  /**
   * Skip native prop metadata generation on Android for view managers with custom delegates. Requires their components to use static view configs.
   */
  @JvmStatic
  public fun skipNativePropsForViewManagerWithDelegateAndroid(): Boolean = accessor.skipNativePropsForViewManagerWithDelegateAndroid()

  /**
   * When a node changes, the differ leaves out its children that are unchanged in both trees instead of describing and comparing them.
   */
  @JvmStatic
  public fun skipUnchangedChildrenInDifferentiator(): Boolean = accessor.skipUnchangedChildrenInDifferentiator()

  /**
   * When enabled, an Android Image sends only the load events (load start, progress, load, load end, error) that have a JS handler, instead of all of them once any load handler is set.
   */
  @JvmStatic
  public fun skipUnhandledImageLoadEventsAndroid(): Boolean = accessor.skipUnhandledImageLoadEventsAndroid()

  /**
   * Override getClipBounds on Android views to return the padding box when overflow is hidden
   */
  @JvmStatic
  public fun syncAndroidClipBoundsWithOverflow(): Boolean = accessor.syncAndroidClipBoundsWithOverflow()

  /**
   * Enables storing js caller stack when creating promise in native module. This is useful in case of Promise rejection and tracing the cause.
   */
  @JvmStatic
  public fun traceTurboModulePromiseRejectionsOnAndroid(): Boolean = accessor.traceTurboModulePromiseRejectionsOnAndroid()

  /**
   * When enabled, runtime shadow node references will be updated during the commit. This allows running RSNRU from any thread without corrupting the renderer state.
   */
  @JvmStatic
  public fun updateRuntimeShadowNodeReferencesOnCommit(): Boolean = accessor.updateRuntimeShadowNodeReferencesOnCommit()

  /**
   * When enabled, runtime shadow node references will be updated during the commit only on the allowed thread.
   */
  @JvmStatic
  public fun updateRuntimeShadowNodeReferencesOnCommitThread(): Boolean = accessor.updateRuntimeShadowNodeReferencesOnCommitThread()

  /**
   * Should this application enable the Fabric Interop Layer for Android? If yes, the application will behave so that it can accept non-Fabric components and render them on Fabric. This toggle is controlling extra logic such as custom event dispatching that are needed for the Fabric Interop Layer to work correctly.
   */
  @JvmStatic
  public fun useFabricInterop(): Boolean = accessor.useFabricInterop()

  /**
   * When enabled, PreparedLayout instances are stored in a Java-heap cache keyed by opaque ID (managed by C++ handle lifetime) rather than held via JNI global references.
   */
  @JvmStatic
  public fun useJavaPreparedLayoutCacheAndroid(): Boolean = accessor.useJavaPreparedLayoutCacheAndroid()

  /**
   * When enabled, the native view configs are used in bridgeless mode.
   */
  @JvmStatic
  public fun useNativeViewConfigsInBridgelessMode(): Boolean = accessor.useNativeViewConfigsInBridgelessMode()

  /**
   * When enabled, ReactScrollView will extend NestedScrollView instead of ScrollView on Android for improved nested scrolling support.
   */
  @JvmStatic
  public fun useNestedScrollViewAndroid(): Boolean = accessor.useNestedScrollViewAndroid()

  /**
   * Use shared animation backend in C++ Animated
   */
  @JvmStatic
  public fun useSharedAnimatedBackend(): Boolean = accessor.useSharedAnimatedBackend()

  /**
   * Use Trait::hidden on Android
   */
  @JvmStatic
  public fun useTraitHiddenOnAndroid(): Boolean = accessor.useTraitHiddenOnAndroid()

  /**
   * In Bridgeless mode, should legacy NativeModules use the TurboModule system?
   */
  @JvmStatic
  public fun useTurboModuleInterop(): Boolean = accessor.useTurboModuleInterop()

  /**
   * Keeps the window density in the screen display metrics instead of the physical display density, so text is measured at the density the window renders at.
   */
  @JvmStatic
  public fun useWindowDensityForDisplayMetricsAndroid(): Boolean = accessor.useWindowDensityForDisplayMetricsAndroid()

  /**
   * Outset the culling context frame with the provided ratio. The culling context frame size will be outset by width * ratio on the left and right, and height * ratio on the top and bottom.
   */
  @JvmStatic
  public fun viewCullingOutsetRatio(): Double = accessor.viewCullingOutsetRatio()

  /**
   * Enable the View Transition API for animating transitions between views.
   */
  @JvmStatic
  public fun viewTransitionEnabled(): Boolean = accessor.viewTransitionEnabled()

  /**
   * Use hardware bitmaps for view transition snapshots on Android.
   */
  @JvmStatic
  public fun viewTransitionUseHardwareBitmapAndroid(): Boolean = accessor.viewTransitionUseHardwareBitmapAndroid()

  /**
   * Initial prerender ratio for VirtualView.
   */
  @JvmStatic
  public fun virtualViewPrerenderRatio(): Double = accessor.virtualViewPrerenderRatio()

  /**
   * Overrides the feature flags with the ones provided by the given provider
   * (generally one that extends `ReactNativeFeatureFlagsDefaults`).
   *
   * This method must be called before you initialize the React Native runtime.
   *
   * @example
   *
   * ```
   * ReactNativeFeatureFlags.override(object : ReactNativeFeatureFlagsDefaults() {
   *   override fun someFlag(): Boolean = true // or a dynamic value
   * })
   * ```
   */
  @JvmStatic
  public fun override(provider: ReactNativeFeatureFlagsProvider): Unit = accessor.override(provider)

  /**
   * Removes the overridden feature flags and makes the API return default
   * values again.
   *
   * This should only be called if you destroy the React Native runtime and
   * need to create a new one with different overrides. In that case,
   * call `dangerouslyReset` after destroying the runtime and `override`
   * again before initializing the new one.
   */
  @JvmStatic
  public fun dangerouslyReset() {
    // This is necessary when the accessor interops with C++ and we need to
    // remove the overrides set there.
    accessor.dangerouslyReset()

    // This discards the cached values and the overrides set in the JVM.
    accessor = accessorProvider()
  }

  /**
   * This is a combination of `dangerouslyReset` and `override` that reduces
   * the likeliness of a race condition between the two calls.
   *
   * This is **dangerous** because it can introduce consistency issues that will
   * be much harder to debug. For example, it could hide the fact that feature
   * flags are read before you set the values you want to use everywhere. It
   * could also cause a workflow to suddenly have different feature flags for
   * behaviors that were configured with different values before.
   *
   * It returns a string that contains the feature flags that were accessed
   * before this call (or between the last call to `dangerouslyReset` and this
   * call). If you are using this method, you do not want the hard crash that
   * you would get from using `dangerouslyReset` and `override` separately,
   * but you should still log this somehow.
   *
   * Please see the documentation of `dangerouslyReset` for additional details.
   */
  @JvmStatic
  public fun dangerouslyForceOverride(provider: ReactNativeFeatureFlagsProvider): String? {
    val newAccessor = accessorProvider()
    val previouslyAccessedFlags = newAccessor.dangerouslyForceOverride(provider)
    accessor = newAccessor
    return previouslyAccessedFlags
  }

  /**
   * This is just used to replace the default ReactNativeFeatureFlagsCxxAccessor
   * that uses JNI with a version that doesn't, to simplify testing.
   */
  @VisibleForTesting
  internal fun setAccessorProvider(newAccessorProvider: () -> ReactNativeFeatureFlagsAccessor) {
    accessorProvider = newAccessorProvider
    accessor = accessorProvider()
  }
}
