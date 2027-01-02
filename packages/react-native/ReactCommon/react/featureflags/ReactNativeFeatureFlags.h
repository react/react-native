/*
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @generated SignedSource<<b59de489293e0d6ba29c015962b11092>>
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

#include <react/featureflags/ReactNativeFeatureFlagsAccessor.h>
#include <react/featureflags/ReactNativeFeatureFlagsProvider.h>
#include <memory>
#include <optional>
#include <string>

#ifndef RN_EXPORT
#define RN_EXPORT __attribute__((visibility("default")))
#endif

namespace facebook::react {

/**
 * This class provides access to internal React Native feature flags.
 *
 * All the methods are thread-safe (as long as the methods in the overridden
 * provider are).
 */
class ReactNativeFeatureFlags {
 public:
  /**
   * Common flag for testing. Do NOT modify.
   */
  RN_EXPORT static bool commonTestFlag();

  /**
   * Enable emitting of InteractionEntry live metrics to the debugger. Requires `enableBridgelessArchitecture`.
   */
  RN_EXPORT static bool cdpInteractionMetricsEnabled();

  /**
   * Show the Android Modal dialog window after the mount frame instead of inside it, so adding the window and its first layout do not extend that frame.
   */
  RN_EXPORT static bool deferModalDialogShowAndroid();

  /**
   * When enabled, cached PreparedLayout objects are shared across ParagraphShadowNodes without creating new JNI global references for differing React tags; new React tags are attached via a local JNI reference on mount.
   */
  RN_EXPORT static bool deferPreparedLayoutReactTagsToMountAndroid();

  /**
   * When enabled, iOS TextInput applies edits that JS transforms (e.g. maxLength truncation) incrementally after the UIKit text change delegate call returns, avoiding synchronous text and selection rewrites that can deadlock UIKeyboardTaskQueue.
   */
  RN_EXPORT static bool deferTextInputTruncationIOS();

  /**
   * Dispatch view commands in mount item order.
   */
  RN_EXPORT static bool disableEarlyViewCommandExecution();

  /**
   * Make the batched-event-dispatch Choreographer frame callback one-shot on Android instead of re-posting itself every frame
   */
  RN_EXPORT static bool disableIdleEventDispatchFrameCallbackRearmAndroid();

  /**
   * Stop re-arming the DISPATCH_UI Choreographer frame callback at vsync rate while no mount items are pending on Android; queueing new items re-arms it
   */
  RN_EXPORT static bool disableIdleMountItemFrameCallbackRearmAndroid();

  /**
   * Prevent FabricMountingManager from reordering mountItems, which may lead to invalid state on the UI thread
   */
  RN_EXPORT static bool disableMountItemReorderingAndroid();

  /**
   * When enabled, the accessibilityOrder prop will propagate to native platforms and define the accessibility order.
   */
  RN_EXPORT static bool enableAccessibilityOrder();

  /**
   * When enabled, Android will accumulate updates in rawProps to reduce the number of mounting instructions for cascading re-renders.
   */
  RN_EXPORT static bool enableAccumulatedUpdatesInRawPropsAndroid();

  /**
   * When enabled, a text fragment that sets either `role` or `accessibilityRole` (the two are aliases) inherits neither.
   */
  RN_EXPORT static bool enableAliasedTextRoleInheritance();

  /**
   * When enabled, C++ Animated with the shared animation backend treats an event-driven animation (such as a native-driver Animated.event on scroll) as finished only on a frame with no new event since the previous frame, instead of on every frame of the scroll. This avoids re-running all event drivers and a full props sync on every scroll frame.
   */
  RN_EXPORT static bool enableAnimatedEventEndOnIdleFrame();

  /**
   * When enabled, layout queries (measure, measureInWindow, getBoundingClientRect, findNodeAtPoint) take into account the transforms that the Animation Backend applied to the mounted views without a ShadowTree commit, so that they match the mounted views.
   */
  RN_EXPORT static bool enableAnimatedTransformsInLayoutQueries();

  /**
   * Runs multi-source image disk-cache checks asynchronously on Android.
   */
  RN_EXPORT static bool enableAsyncDiskCacheCheckInMultiSourceImageAndroid();

  /**
   * Feature flag to enable the new bridgeless architecture.
   */
  RN_EXPORT static bool enableBridgelessArchitecture();

  /**
   * Enable prop iterator setter-style construction of Props in C++ (this flag is not used in Java).
   */
  RN_EXPORT static bool enableCppPropsIteratorSetter();

  /**
   * This enables the fabric implementation of focus search so that we can focus clipped elements
   */
  RN_EXPORT static bool enableCustomFocusSearchOnClippedElementsAndroid();

  /**
   * Enables destructor calls for ShadowTreeRevision in the background to reduce UI thread work.
   */
  RN_EXPORT static bool enableDestroyShadowTreeRevisionAsync();

  /**
   * Emits Fabric mount and unmount mutations for whole subtrees directly into the output list.
   */
  RN_EXPORT static bool enableDirectSubtreeMutations();

  /**
   * When enabled a subset of components will avoid double measurement on Android.
   */
  RN_EXPORT static bool enableDoubleMeasurementFixAndroid();

  /**
   * Feature flag to configure eager attachment of the root view/initialisation of the JS code.
   */
  RN_EXPORT static bool enableEagerRootViewAttachment();

  /**
   * When enabled, Android will disable Props 1.5 raw value merging when Props 2.0 is available.
   */
  RN_EXPORT static bool enableExclusivePropsUpdateAndroid();

  /**
   * Enables Fabric commit branching to fix atomic JS updates.
   */
  RN_EXPORT static bool enableFabricCommitBranching();

  /**
   * Enables Fabric commit branching merge to happen on the main thread to fix starvation problems.
   */
  RN_EXPORT static bool enableFabricCommitBranchingMergeOnMainThread();

  /**
   * This feature flag enables logs for Fabric.
   */
  RN_EXPORT static bool enableFabricLogs();

  /**
   * Resolves a flex item's percentage minimum and maximum sizes against its container in strict layout conformance. When disabled, Yoga uses the container's owner during flex sizing.
   */
  RN_EXPORT static bool enableFlexItemPercentMinMaxAgainstContainerInStrictMode();

  /**
   * Enables CSS Flexbox §4.5 automatic minimum sizing under strict layout conformance. When enabled, a flex item with an undefined main-axis `min-width`/`min-height` under strict conformance receives a content-derived minimum size (per spec) instead of an undefined (0) minimum. Defaults off so the behaviour can be ramped independently of strict conformance.
   */
  RN_EXPORT static bool enableFlexboxAutoMinSizeInStrictMode();

  /**
   * Exposes `flushSync` from the `react-native` package, with the same semantics as `flushSync` from `react-dom`.
   */
  RN_EXPORT static bool enableFlushSync();

  /**
   * When mount items are queued while MountItemDispatcher is already dispatching on Android (e.g. from a synchronous state update), dispatch them in the same frame instead of deferring them to the next one.
   */
  RN_EXPORT static bool enableFollowUpMountItemDispatchAndroid();

  /**
   * Adjusts iOS Text drawing frames for compressed explicit line heights.
   */
  RN_EXPORT static bool enableIOSCompressedTextFrameAdjustment();

  /**
   * Applies base offset for each line of text separately on iOS.
   */
  RN_EXPORT static bool enableIOSTextBaselineOffsetPerLine();

  /**
   * Lays text out on iOS with a text storage that posts no text storage notifications, so that measuring text on the JavaScript thread does not wait for an observer on the main queue.
   */
  RN_EXPORT static bool enableIOSTextStorageWithoutNotifications();

  /**
   * iOS Views will clip to their padding box vs border box
   */
  RN_EXPORT static bool enableIOSViewClipToPaddingBox();

  /**
   * iOS Views draw a solid border with one width, one color and equal circular corners with Core Animation instead of a border image, also when the View does not clip its content.
   */
  RN_EXPORT static bool enableIOSViewNativeUniformBorder();

  /**
   * On Android, stop polling frame callbacks for JavaScript timers when the queue is empty.
   */
  RN_EXPORT static bool enableIdleTimerStopAndroid();

  /**
   * When enabled, Android will build and initiate image prefetch requests on ImageShadowNode::layout
   */
  RN_EXPORT static bool enableImagePrefetchingAndroid();

  /**
   * When enabled, an iOS image that is requested with a size and decoded at full size (not downscaled to its view) is prepared for display on the background decode queue, instead of being decoded lazily on the main thread when Core Animation first draws it.
   */
  RN_EXPORT static bool enableImagePrepareForDisplayIOS();

  /**
   * When enabled, Image `tintColor` is handled as a true optional: any defined color is applied as a tint — including `transparent` (alpha 0), which renders the image invisible — and an unset value clears a previously applied tint. When disabled, the prior behavior is preserved, where a transparent `tintColor` is treated as unassigned and the image renders untinted.
   */
  RN_EXPORT static bool enableImageTransparentTintColor();

  /**
   * Dispatches state updates for content offset changes synchronously on the main thread.
   */
  RN_EXPORT static bool enableImmediateUpdateModeForContentOffsetChanges();

  /**
   * Apply ScrollContentView state updates synchronously on the main thread.
   */
  RN_EXPORT static bool enableImmediateUpdateModeForScrollContentView();

  /**
   * When enabled, ReactNativeElement and ReadOnlyText expose the public EventTarget API (addEventListener, removeEventListener, dispatchEvent). When disabled, those methods are removed from those final classes.
   */
  RN_EXPORT static bool enableImperativeEvents();

  /**
   * Enable ref.focus() and ref.blur() for all views, not just TextInput.
   */
  RN_EXPORT static bool enableImperativeFocus();

  /**
   * Android views that declare a gesture-responder handler (e.g. PanResponder) register a no-op touch listener so they can be recognized as interactable.
   */
  RN_EXPORT static bool enableInteractableResponderViews();

  /**
   * When enabled, inline text with a button role produces a ClickableSpan (like a link).
   */
  RN_EXPORT static bool enableInteractiveInlineButtons();

  /**
   * This is to fix the issue with interop view manager where component descriptor lookup is causing ViewManager to preload.
   */
  RN_EXPORT static bool enableInteropViewManagerClassLookUpOptimizationIOS();

  /**
   * Enables the IntersectionObserver Web API in React Native.
   */
  RN_EXPORT static bool enableIntersectionObserverByDefault();

  /**
   * Enables key up/down/press events to be sent to JS from components
   */
  RN_EXPORT static bool enableKeyEvents();

  /**
   * When enabled, LayoutAnimations API will animate state changes on Android.
   */
  RN_EXPORT static bool enableLayoutAnimationsOnAndroid();

  /**
   * When enabled, LayoutAnimations API will animate state changes on iOS.
   */
  RN_EXPORT static bool enableLayoutAnimationsOnIOS();

  /**
   * Enable NSNull conversion when handling module arguments on iOS
   */
  RN_EXPORT static bool enableModuleArgumentNSNullConversionIOS();

  /**
   * When enabled, Android mounts transactions with the pull model (like iOS): the commit thread no longer pulls and builds the mount batch in schedulerShouldRenderTransactions. Instead the UI thread pulls the transaction itself at its next mount dispatch, builds the IntBufferBatchMountItem, and applies it synchronously. Requires `enableAccumulatedUpdatesInRawPropsAndroid` to be enabled as well, since a single pull may collapse several commits into one diff and therefore needs complete accumulated rawProps; when used together with Props 2.0, also enable `enableExclusivePropsUpdateAndroid` and `enablePropsUpdateReconciliationAndroid`.
   */
  RN_EXPORT static bool enableMountingCoordinatorPullModelAndroid();

  /**
   * Enables the MutationObserver Web API in React Native.
   */
  RN_EXPORT static bool enableMutationObserverByDefault();

  /**
   * Parse CSS strings using the Fabric CSS parser instead of ViewConfig processing
   */
  RN_EXPORT static bool enableNativeCSSParsing();

  /**
   * When enabled, an Android Image with `resizeMethod` 'auto' (the default) asks Fresco to downscale http and https images towards the size of the view when decoding, as it already does for local files and as iOS does. Tiled images (`resizeMode` 'repeat') are not resized. When disabled, only local file and content images are resized.
   */
  RN_EXPORT static bool enableNetworkImageResizingAndroid();

  /**
   * Resolves percentage heights only against a definite owner height under strict layout conformance. When disabled, Yoga can resolve them against the available height of an indefinite owner.
   */
  RN_EXPORT static bool enablePercentHeightAgainstDefiniteOwnerInStrictMode();

  /**
   * When enabled together with `enableAccumulatedUpdatesInRawPropsAndroid`, the Insert of a preallocated view only sends the difference between the props the view was preallocated with and the inserted props, instead of sending all props again on every Insert.
   */
  RN_EXPORT static bool enablePreallocatedPropsDiffOnInsertAndroid();

  /**
   * Expose accessibility character locations for prepared text on Android 14 and later.
   */
  RN_EXPORT static bool enablePreparedTextAccessibilityCharacterLocations();

  /**
   * Enables caching text layout artifacts for later reuse
   */
  RN_EXPORT static bool enablePreparedTextLayout();

  /**
   * When enabled, Android will receive prop updates based on the differences between the last rendered shadow node and the last committed shadow node.
   */
  RN_EXPORT static bool enablePropsUpdateReconciliationAndroid();

  /**
   * Enables the ResizeObserver Web API in React Native.
   */
  RN_EXPORT static bool enableResizeObserverByDefault();

  /**
   * When enabled, it will use SwiftUI for filter effects like blur on iOS.
   */
  RN_EXPORT static bool enableSwiftUIBasedFilters();

  /**
   * On Android, stop polling frame callbacks while JavaScript timers wait for a distant deadline.
   */
  RN_EXPORT static bool enableTimerSleepAndroid();

  /**
   * Enables View Culling: as soon as a view goes off screen, it can be reused anywhere in the UI and pieced together with other items to create new UI elements.
   */
  RN_EXPORT static bool enableViewCulling();

  /**
   * Enables View Recycling. When enabled, individual ViewManagers must still opt-in.
   */
  RN_EXPORT static bool enableViewRecycling();

  /**
   * Enables View Recycling for <Image> via ReactViewGroup/ReactViewManager.
   */
  RN_EXPORT static bool enableViewRecyclingForImage();

  /**
   * Enables View Recycling for <ScrollView> via ReactViewGroup/ReactViewManager.
   */
  RN_EXPORT static bool enableViewRecyclingForScrollView();

  /**
   * Enables View Recycling for <Text> via ReactTextView/ReactTextViewManager.
   */
  RN_EXPORT static bool enableViewRecyclingForText();

  /**
   * Enables View Recycling for <View> via ReactViewGroup/ReactViewManager.
   */
  RN_EXPORT static bool enableViewRecyclingForView();

  /**
   * Enables the experimental version of `VirtualViewContainerState`.
   */
  RN_EXPORT static bool enableVirtualViewContainerStateExperimental();

  /**
   * Prevents a borderless ripple feedback underlay from projecting the entire view background on Android, which could hide the background and ripple.
   */
  RN_EXPORT static bool fixBorderlessRippleAndroid();

  /**
   * Uses the default event priority instead of the discreet event priority by default when dispatching events from Fabric to React.
   */
  RN_EXPORT static bool fixMappingOfEventPrioritiesBetweenFabricAndReact();

  /**
   * Flushes TextInput state updates synchronously on Android when a multiline input changes line count, so the new height mounts in the same frame instead of the content jumping. Pairs with enableFollowUpMountItemDispatchAndroid for updates that happen during mount dispatch.
   */
  RN_EXPORT static bool fixMultilineContentJumpAndroid();

  /**
   * Dispatches `onMomentumScrollBegin` and `onMomentumScrollEnd` as an ordered pair for animated programmatic scrolls on iOS, and neither for non-animated programmatic scrolls.
   */
  RN_EXPORT static bool fixProgrammaticScrollMomentumEventsIOS();

  /**
   * Grows lines of text with `lineHeight` to fit taller inline views instead of letting them overflow, keeps lines after an inline view at `lineHeight` on Android, and aligns inline views with the text baseline on iOS.
   */
  RN_EXPORT static bool fixTextInlineViewLineHeight();

  /**
   * Re-measures text and re-sends padding and overflow insets to mounted views when the pixel density changes, so text and padded views do not keep sizes from the old density.
   */
  RN_EXPORT static bool fixTextLayoutOnPixelDensityChange();

  /**
   * Fix flex basis computation to not apply FitContent constraint in the main axis for non-measure container nodes, preventing unnecessary re-measurement in scroll containers.
   */
  RN_EXPORT static bool fixYogaFlexBasisFitContentInMainAxis();

  /**
   * Enable system assertion validating that Fusebox is configured with a single host. When set, the CDP backend will dynamically disable features (Perf and Network) in the event that multiple hosts are registered (undefined behaviour), and broadcast this over `ReactNativeApplication.systemStateChanged`.
   */
  RN_EXPORT static bool fuseboxAssertSingleHostState();

  /**
   * Flag determining if the React Native DevTools (Fusebox) CDP backend should be enabled in release builds. This flag is global and should not be changed across React Host lifetimes.
   */
  RN_EXPORT static bool fuseboxEnabledRelease();

  /**
   * Enable frame timings and screenshots support in the React Native DevTools CDP backend. This flag is global and should not be changed across React Host lifetimes.
   */
  RN_EXPORT static bool fuseboxFrameRecordingEnabled();

  /**
   * Enable Page.captureScreenshot CDP method support in the React Native DevTools CDP backend. This flag is global and should not be changed across React Host lifetimes.
   */
  RN_EXPORT static bool fuseboxScreenshotCaptureEnabled();

  /**
   * Enable reporting of WebSocket network events (`Network.webSocket*` CDP events) to the React Native DevTools CDP backend.
   */
  RN_EXPORT static bool fuseboxWebSocketEventsEnabled();

  /**
   * Keep JS timers running on Android while the React host is paused, stopping them only when the React instance is destroyed. Matches iOS, where timers do not depend on host lifecycle.
   */
  RN_EXPORT static bool keepTimersRunningWhileHostPausedAndroid();

  /**
   * When enabled, uses optimized platform-specific paths to apply animated props synchronously. On Android, this uses a batched int/double buffer protocol with a single JNI call. Other platforms apply the props of each view through the existing synchronous update.
   */
  RN_EXPORT static bool optimizedAnimatedPropUpdates();

  /**
   * Override props at mounting with synchronously mounted (i.e. direct manipulation) props from Native Animated.
   */
  RN_EXPORT static bool overrideBySynchronousMountPropsAtMountingAndroid();

  /**
   * Enable reporting Performance Issues (`detail.devtools.performanceIssue`). Displayed in the V2 Performance Monitor and the "Performance Issues" sub-panel in DevTools.
   */
  RN_EXPORT static bool perfIssuesEnabled();

  /**
   * Enable the V2 in-app Performance Monitor. This flag is global and should not be changed across React Host lifetimes.
   */
  RN_EXPORT static bool perfMonitorV2Enabled();

  /**
   * Number cached PreparedLayouts in TextLayoutManager cache
   */
  RN_EXPORT static double preparedTextCacheSize();

  /**
   * Enables a new mechanism in ShadowTree to prevent problems caused by multiple threads trying to commit concurrently. If a thread tries to commit a few times unsuccessfully, it will acquire a lock and try again.
   */
  RN_EXPORT static bool preventShadowTreeCommitExhaustion();

  /**
   * Use the redesigned RedBox error overlay on Android, styled to match the LogBox visual language.
   */
  RN_EXPORT static bool redBoxV2Android();

  /**
   * Use the redesigned RedBox error overlay on iOS, styled to match the LogBox visual language.
   */
  RN_EXPORT static bool redBoxV2IOS();

  /**
   * Queue overlapping iOS Modal presentations per presenting view controller until the active modal finishes dismissing.
   */
  RN_EXPORT static bool serializeModalPresentationIOS();

  /**
   * Function used to enable / disable Pressibility from using W3C Pointer Events for its hover callbacks
   */
  RN_EXPORT static bool shouldPressibilityUseW3CPointerEventsForHover();

  /**
   * Do not emit touchcancel from Android ScrollView, instead native topScroll event will trigger responder transfer and terminate in RN renderer.
   */
  RN_EXPORT static bool shouldTriggerResponderTransferOnScrollAndroid();

  /**
   * Skip activity identity assertion in ReactHostImpl::onHostPause()
   */
  RN_EXPORT static bool skipActivityIdentityAssertionOnHostPause();

  /**
   * Skip native prop metadata generation on Android for view managers with custom delegates. Requires their components to use static view configs.
   */
  RN_EXPORT static bool skipNativePropsForViewManagerWithDelegateAndroid();

  /**
   * When a node changes, the differ leaves out its children that are unchanged in both trees instead of describing and comparing them.
   */
  RN_EXPORT static bool skipUnchangedChildrenInDifferentiator();

  /**
   * When enabled, an Android Image sends only the load events (load start, progress, load, load end, error) that have a JS handler, instead of all of them once any load handler is set.
   */
  RN_EXPORT static bool skipUnhandledImageLoadEventsAndroid();

  /**
   * Override getClipBounds on Android views to return the padding box when overflow is hidden
   */
  RN_EXPORT static bool syncAndroidClipBoundsWithOverflow();

  /**
   * Enables storing js caller stack when creating promise in native module. This is useful in case of Promise rejection and tracing the cause.
   */
  RN_EXPORT static bool traceTurboModulePromiseRejectionsOnAndroid();

  /**
   * When enabled, runtime shadow node references will be updated during the commit. This allows running RSNRU from any thread without corrupting the renderer state.
   */
  RN_EXPORT static bool updateRuntimeShadowNodeReferencesOnCommit();

  /**
   * When enabled, runtime shadow node references will be updated during the commit only on the allowed thread.
   */
  RN_EXPORT static bool updateRuntimeShadowNodeReferencesOnCommitThread();

  /**
   * Should this application enable the Fabric Interop Layer for Android? If yes, the application will behave so that it can accept non-Fabric components and render them on Fabric. This toggle is controlling extra logic such as custom event dispatching that are needed for the Fabric Interop Layer to work correctly.
   */
  RN_EXPORT static bool useFabricInterop();

  /**
   * When enabled, PreparedLayout instances are stored in a Java-heap cache keyed by opaque ID (managed by C++ handle lifetime) rather than held via JNI global references.
   */
  RN_EXPORT static bool useJavaPreparedLayoutCacheAndroid();

  /**
   * When enabled, the native view configs are used in bridgeless mode.
   */
  RN_EXPORT static bool useNativeViewConfigsInBridgelessMode();

  /**
   * When enabled, ReactScrollView will extend NestedScrollView instead of ScrollView on Android for improved nested scrolling support.
   */
  RN_EXPORT static bool useNestedScrollViewAndroid();

  /**
   * Use shared animation backend in C++ Animated
   */
  RN_EXPORT static bool useSharedAnimatedBackend();

  /**
   * Use Trait::hidden on Android
   */
  RN_EXPORT static bool useTraitHiddenOnAndroid();

  /**
   * In Bridgeless mode, should legacy NativeModules use the TurboModule system?
   */
  RN_EXPORT static bool useTurboModuleInterop();

  /**
   * Keeps the window density in the screen display metrics instead of the physical display density, so text is measured at the density the window renders at.
   */
  RN_EXPORT static bool useWindowDensityForDisplayMetricsAndroid();

  /**
   * Outset the culling context frame with the provided ratio. The culling context frame size will be outset by width * ratio on the left and right, and height * ratio on the top and bottom.
   */
  RN_EXPORT static double viewCullingOutsetRatio();

  /**
   * Enable the View Transition API for animating transitions between views.
   */
  RN_EXPORT static bool viewTransitionEnabled();

  /**
   * Use hardware bitmaps for view transition snapshots on Android.
   */
  RN_EXPORT static bool viewTransitionUseHardwareBitmapAndroid();

  /**
   * Initial prerender ratio for VirtualView.
   */
  RN_EXPORT static double virtualViewPrerenderRatio();

  /**
   * Overrides the feature flags with the ones provided by the given provider
   * (generally one that extends `ReactNativeFeatureFlagsDefaults`).
   *
   * This method must be called before you initialize the React Native runtime.
   *
   * @example
   *
   * ```
   * class MyReactNativeFeatureFlags : public ReactNativeFeatureFlagsDefaults {
   *  public:
   *   bool someFlag() override;
   * };
   *
   * ReactNativeFeatureFlags.override(
   *     std::make_unique<MyReactNativeFeatureFlags>());
   * ```
   */
  RN_EXPORT static void override(
      std::unique_ptr<ReactNativeFeatureFlagsProvider> provider);

  /**
   * Removes the overridden feature flags and makes the API return default
   * values again.
   *
   * This is **dangerous**. Use it only if you really understand the
   * implications of this method.
   *
   * This should only be called if you destroy the React Native runtime and
   * need to create a new one with different overrides. In that case,
   * call `dangerouslyReset` after destroying the runtime and `override` again
   * before initializing the new one.
   */
  RN_EXPORT static void dangerouslyReset();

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
   * Please see the documentation of `dangerouslyReset` for additional details.
   */
  RN_EXPORT static std::optional<std::string> dangerouslyForceOverride(
      std::unique_ptr<ReactNativeFeatureFlagsProvider> provider);

 private:
  ReactNativeFeatureFlags() = delete;
  static ReactNativeFeatureFlagsAccessor& getAccessor();
};

} // namespace facebook::react
