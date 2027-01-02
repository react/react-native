/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict
 * @format
 */

/* eslint sort-keys: 'error' */

import type {FeatureFlagDefinitions} from './types';

/**
 * This is the source of truth for React Native feature flags.
 *
 * If you modify this file, you need to update all the generated files
 * running the following script from the repo root:
 *   yarn featureflags --update
 */

// These flags are only used in tests for the feature flags system
const testDefinitions: FeatureFlagDefinitions = {
  common: {
    commonTestFlag: {
      defaultValue: false,
      metadata: {
        description: 'Common flag for testing. Do NOT modify.',
        expectedReleaseValue: true,
        purpose: 'operational',
      },
      ossReleaseStage: 'none',
    },
    commonTestFlagWithoutNativeImplementation: {
      defaultValue: false,
      metadata: {
        description:
          'Common flag for testing (without native implementation). Do NOT modify.',
        expectedReleaseValue: true,
        purpose: 'operational',
      },
      ossReleaseStage: 'none',
      skipNativeAPI: true,
    },
  },
  jsOnly: {
    jsOnlyTestFlag: {
      defaultValue: false,
      metadata: {
        description: 'JS-only flag for testing. Do NOT modify.',
        expectedReleaseValue: true,
        purpose: 'operational',
      },
      ossReleaseStage: 'none',
    },
  },
};

const definitions: FeatureFlagDefinitions = {
  common: {
    ...testDefinitions.common,
    cdpInteractionMetricsEnabled: {
      defaultValue: false,
      metadata: {
        dateAdded: '2025-07-16',
        description:
          'Enable emitting of InteractionEntry live metrics to the debugger. Requires `enableBridgelessArchitecture`.',
        expectedReleaseValue: true,
        purpose: 'experimentation',
      },
      ossReleaseStage: 'none',
    },
    deferModalDialogShowAndroid: {
      defaultValue: false,
      metadata: {
        dateAdded: '2026-12-21',
        description:
          'Show the Android Modal dialog window after the mount frame instead of inside it, so adding the window and its first layout do not extend that frame.',
        expectedReleaseValue: true,
        purpose: 'experimentation',
      },
      ossReleaseStage: 'none',
    },
    deferPreparedLayoutReactTagsToMountAndroid: {
      defaultValue: false,
      metadata: {
        dateAdded: '2026-12-04',
        description:
          'When enabled, cached PreparedLayout objects are shared across ParagraphShadowNodes without creating new JNI global references for differing React tags; new React tags are attached via a local JNI reference on mount.',
        expectedReleaseValue: true,
        purpose: 'experimentation',
      },
      ossReleaseStage: 'none',
    },
    deferTextInputTruncationIOS: {
      defaultValue: false,
      metadata: {
        dateAdded: '2026-10-09',
        description:
          'When enabled, iOS TextInput applies edits that JS transforms (e.g. maxLength truncation) incrementally after the UIKit text change delegate call returns, avoiding synchronous text and selection rewrites that can deadlock UIKeyboardTaskQueue.',
        expectedReleaseValue: true,
        purpose: 'experimentation',
      },
      ossReleaseStage: 'none',
    },
    disableEarlyViewCommandExecution: {
      defaultValue: false,
      metadata: {
        dateAdded: '2025-10-07',
        description: 'Dispatch view commands in mount item order.',
        expectedReleaseValue: true,
        purpose: 'experimentation',
      },
      ossReleaseStage: 'none',
    },
    disableIdleEventDispatchFrameCallbackRearmAndroid: {
      defaultValue: false,
      metadata: {
        dateAdded: '2026-09-07',
        description:
          'Make the batched-event-dispatch Choreographer frame callback one-shot on Android instead of re-posting itself every frame',
        expectedReleaseValue: true,
        purpose: 'experimentation',
      },
      ossReleaseStage: 'experimental',
    },
    disableIdleMountItemFrameCallbackRearmAndroid: {
      defaultValue: false,
      metadata: {
        dateAdded: '2026-09-07',
        description:
          'Stop re-arming the DISPATCH_UI Choreographer frame callback at vsync rate while no mount items are pending on Android; queueing new items re-arms it',
        expectedReleaseValue: true,
        purpose: 'experimentation',
      },
      ossReleaseStage: 'experimental',
    },
    disableMountItemReorderingAndroid: {
      defaultValue: false,
      metadata: {
        dateAdded: '2024-10-26',
        description:
          'Prevent FabricMountingManager from reordering mountItems, which may lead to invalid state on the UI thread',
        expectedReleaseValue: true,
        purpose: 'experimentation',
      },
      ossReleaseStage: 'none',
    },
    enableAccessibilityOrder: {
      defaultValue: false,
      metadata: {
        dateAdded: '2025-04-03',
        description:
          'When enabled, the accessibilityOrder prop will propagate to native platforms and define the accessibility order.',
        expectedReleaseValue: true,
        purpose: 'experimentation',
      },
      ossReleaseStage: 'canary',
    },
    enableAccumulatedUpdatesInRawPropsAndroid: {
      dangerouslyExposeInPublicCppHeaders: true,
      defaultValue: false,
      metadata: {
        dateAdded: '2024-12-10',
        description:
          'When enabled, Android will accumulate updates in rawProps to reduce the number of mounting instructions for cascading re-renders.',
        expectedReleaseValue: true,
        purpose: 'experimentation',
      },
      ossReleaseStage: 'none',
    },
    enableAliasedTextRoleInheritance: {
      defaultValue: false,
      metadata: {
        dateAdded: '2026-10-30',
        description:
          'When enabled, a text fragment that sets either `role` or `accessibilityRole` (the two are aliases) inherits neither.',
        expectedReleaseValue: true,
        purpose: 'experimentation',
      },
      ossReleaseStage: 'none',
    },
    enableAnimatedTransformsInLayoutQueries: {
      defaultValue: false,
      metadata: {
        dateAdded: '2026-10-23',
        description:
          'When enabled, layout queries (measure, measureInWindow, getBoundingClientRect, findNodeAtPoint) take into account the transforms that the Animation Backend applied to the mounted views without a ShadowTree commit, so that they match the mounted views.',
        expectedReleaseValue: true,
        purpose: 'experimentation',
      },
      ossReleaseStage: 'none',
    },
    enableAsyncDiskCacheCheckInMultiSourceImageAndroid: {
      defaultValue: true,
      metadata: {
        dateAdded: '2026-09-27',
        description:
          'Runs multi-source image disk-cache checks asynchronously on Android.',
        expectedReleaseValue: true,
        purpose: 'experimentation',
      },
      ossReleaseStage: 'none',
    },
    enableBridgelessArchitecture: {
      defaultValue: true,
      metadata: {
        description: 'Feature flag to enable the new bridgeless architecture.',
        expectedReleaseValue: true,
        purpose: 'release',
      },
      ossReleaseStage: 'stable',
    },
    enableCppPropsIteratorSetter: {
      dangerouslyExposeInPublicCppHeaders: true,
      defaultValue: false,
      metadata: {
        dateAdded: '2024-09-13',
        description:
          'Enable prop iterator setter-style construction of Props in C++ (this flag is not used in Java).',
        expectedReleaseValue: true,
        purpose: 'experimentation',
      },
      ossReleaseStage: 'none',
    },
    enableCustomFocusSearchOnClippedElementsAndroid: {
      defaultValue: true,
      metadata: {
        description:
          'This enables the fabric implementation of focus search so that we can focus clipped elements',
        expectedReleaseValue: true,
        purpose: 'operational',
      },
      ossReleaseStage: 'none',
    },
    enableDestroyShadowTreeRevisionAsync: {
      defaultValue: false,
      metadata: {
        dateAdded: '2025-04-29',
        description:
          'Enables destructor calls for ShadowTreeRevision in the background to reduce UI thread work.',
        expectedReleaseValue: true,
        purpose: 'experimentation',
      },
      ossReleaseStage: 'none',
    },
    enableDirectSubtreeMutations: {
      defaultValue: false,
      metadata: {
        dateAdded: '2026-12-04',
        description:
          'Emits Fabric mount and unmount mutations for whole subtrees directly into the output list.',
        expectedReleaseValue: true,
        purpose: 'experimentation',
      },
      ossReleaseStage: 'none',
    },
    enableDoubleMeasurementFixAndroid: {
      defaultValue: false,
      metadata: {
        dateAdded: '2025-04-29',
        description:
          'When enabled a subset of components will avoid double measurement on Android.',
        expectedReleaseValue: true,
        purpose: 'experimentation',
      },
      ossReleaseStage: 'none',
    },
    enableEagerRootViewAttachment: {
      defaultValue: false,
      metadata: {
        dateAdded: '2024-07-28',
        description:
          'Feature flag to configure eager attachment of the root view/initialisation of the JS code.',
        expectedReleaseValue: true,
        purpose: 'experimentation',
      },
      ossReleaseStage: 'none',
    },
    enableExclusivePropsUpdateAndroid: {
      dangerouslyExposeInPublicCppHeaders: true,
      defaultValue: false,
      metadata: {
        dateAdded: '2025-11-11',
        description:
          'When enabled, Android will disable Props 1.5 raw value merging when Props 2.0 is available.',
        expectedReleaseValue: true,
        purpose: 'experimentation',
      },
      ossReleaseStage: 'none',
    },
    enableFabricCommitBranching: {
      defaultValue: false,
      metadata: {
        description:
          'Enables Fabric commit branching to fix atomic JS updates.',
        expectedReleaseValue: true,
        purpose: 'release',
      },
      ossReleaseStage: 'none',
    },
    enableFabricCommitBranchingMergeOnMainThread: {
      defaultValue: false,
      metadata: {
        description:
          'Enables Fabric commit branching merge to happen on the main thread to fix starvation problems.',
        expectedReleaseValue: true,
        purpose: 'release',
      },
      ossReleaseStage: 'none',
    },
    enableFabricLogs: {
      defaultValue: false,
      metadata: {
        description: 'This feature flag enables logs for Fabric.',
        expectedReleaseValue: true,
        purpose: 'operational',
      },
      ossReleaseStage: 'none',
    },
    enableFlexItemPercentMinMaxAgainstContainerInStrictMode: {
      defaultValue: false,
      metadata: {
        dateAdded: '2026-12-15',
        description:
          "Resolves a flex item's percentage minimum and maximum sizes against its container in strict layout conformance. When disabled, Yoga uses the container's owner during flex sizing.",
        expectedReleaseValue: true,
        purpose: 'experimentation',
      },
      ossReleaseStage: 'none',
    },
    enableFlexboxAutoMinSizeInStrictMode: {
      defaultValue: false,
      metadata: {
        dateAdded: '2026-06-02',
        description:
          'Enables CSS Flexbox §4.5 automatic minimum sizing under strict layout conformance. When enabled, a flex item with an undefined main-axis `min-width`/`min-height` under strict conformance receives a content-derived minimum size (per spec) instead of an undefined (0) minimum. Defaults off so the behaviour can be ramped independently of strict conformance.',
        expectedReleaseValue: true,
        purpose: 'experimentation',
      },
      ossReleaseStage: 'experimental',
    },
    enableFlushSync: {
      defaultValue: false,
      metadata: {
        description:
          'Exposes `flushSync` from the `react-native` package, with the same semantics as `flushSync` from `react-dom`.',
        expectedReleaseValue: true,
        purpose: 'release',
      },
      ossReleaseStage: 'canary',
    },
    enableFollowUpMountItemDispatchAndroid: {
      defaultValue: false,
      metadata: {
        dateAdded: '2026-09-29',
        description:
          'When mount items are queued while MountItemDispatcher is already dispatching on Android (e.g. from a synchronous state update), dispatch them in the same frame instead of deferring them to the next one.',
        expectedReleaseValue: true,
        purpose: 'experimentation',
      },
      ossReleaseStage: 'none',
    },
    enableIOSCompressedTextFrameAdjustment: {
      defaultValue: false,
      metadata: {
        dateAdded: '2026-07-02',
        description:
          'Adjusts iOS Text drawing frames for compressed explicit line heights.',
        expectedReleaseValue: true,
        purpose: 'experimentation',
      },
      ossReleaseStage: 'none',
    },
    enableIOSTextBaselineOffsetPerLine: {
      defaultValue: false,
      metadata: {
        dateAdded: '2025-05-21',
        description:
          'Applies base offset for each line of text separately on iOS.',
        expectedReleaseValue: true,
        purpose: 'experimentation',
      },
      ossReleaseStage: 'none',
    },
    enableIOSTextStorageWithoutNotifications: {
      defaultValue: true,
      metadata: {
        dateAdded: '2026-11-19',
        description:
          'Lays text out on iOS with a text storage that posts no text storage notifications, so that measuring text on the JavaScript thread does not wait for an observer on the main queue.',
        expectedReleaseValue: true,
        purpose: 'experimentation',
      },
      ossReleaseStage: 'none',
    },
    enableIOSViewClipToPaddingBox: {
      defaultValue: false,
      metadata: {
        dateAdded: '2024-08-30',
        description: 'iOS Views will clip to their padding box vs border box',
        expectedReleaseValue: true,
        purpose: 'experimentation',
      },
      ossReleaseStage: 'none',
    },
    enableIOSViewNativeUniformBorder: {
      defaultValue: false,
      metadata: {
        dateAdded: '2026-12-21',
        description:
          'iOS Views draw a solid border with one width, one color and equal circular corners with Core Animation instead of a border image, also when the View does not clip its content.',
        expectedReleaseValue: true,
        purpose: 'experimentation',
      },
      ossReleaseStage: 'none',
    },
    enableIdleTimerStopAndroid: {
      defaultValue: false,
      metadata: {
        dateAdded: '2026-12-18',
        description:
          'On Android, stop polling frame callbacks for JavaScript timers when the queue is empty.',
        expectedReleaseValue: true,
        purpose: 'experimentation',
      },
      ossReleaseStage: 'none',
    },
    enableImagePrefetchingAndroid: {
      defaultValue: false,
      metadata: {
        dateAdded: '2025-06-21',
        description:
          'When enabled, Android will build and initiate image prefetch requests on ImageShadowNode::layout',
        expectedReleaseValue: true,
        purpose: 'experimentation',
      },
      ossReleaseStage: 'none',
    },
    enableImagePrepareForDisplayIOS: {
      defaultValue: true,
      metadata: {
        dateAdded: '2026-12-06',
        description:
          'When enabled, an iOS image that is requested with a size and decoded at full size (not downscaled to its view) is prepared for display on the background decode queue, instead of being decoded lazily on the main thread when Core Animation first draws it.',
        expectedReleaseValue: true,
        purpose: 'experimentation',
      },
      ossReleaseStage: 'none',
    },
    enableImageTransparentTintColor: {
      defaultValue: false,
      metadata: {
        dateAdded: '2026-07-17',
        description:
          'When enabled, Image `tintColor` is handled as a true optional: any defined color is applied as a tint — including `transparent` (alpha 0), which renders the image invisible — and an unset value clears a previously applied tint. When disabled, the prior behavior is preserved, where a transparent `tintColor` is treated as unassigned and the image renders untinted.',
        expectedReleaseValue: true,
        purpose: 'experimentation',
      },
      ossReleaseStage: 'none',
    },
    enableImmediateUpdateModeForContentOffsetChanges: {
      defaultValue: false,
      metadata: {
        dateAdded: '2025-07-15',
        description:
          'Dispatches state updates for content offset changes synchronously on the main thread.',
        expectedReleaseValue: true,
        purpose: 'experimentation',
      },
      ossReleaseStage: 'none',
    },
    enableImmediateUpdateModeForScrollContentView: {
      defaultValue: false,
      metadata: {
        dateAdded: '2026-11-17',
        description:
          'Apply ScrollContentView state updates synchronously on the main thread.',
        expectedReleaseValue: true,
        purpose: 'experimentation',
      },
      ossReleaseStage: 'stable',
    },
    enableImperativeEvents: {
      defaultValue: true,
      metadata: {
        description:
          'When enabled, ReactNativeElement and ReadOnlyText expose the public EventTarget API (addEventListener, removeEventListener, dispatchEvent). When disabled, those methods are removed from those final classes.',
        expectedReleaseValue: true,
        purpose: 'release',
      },
      ossReleaseStage: 'stable',
    },
    enableImperativeFocus: {
      defaultValue: false,
      metadata: {
        dateAdded: '2024-09-13',
        description:
          'Enable ref.focus() and ref.blur() for all views, not just TextInput.',
        expectedReleaseValue: true,
        purpose: 'experimentation',
      },
      ossReleaseStage: 'none',
    },
    enableInteractableResponderViews: {
      defaultValue: false,
      metadata: {
        dateAdded: '2026-08-07',
        description:
          'Android views that declare a gesture-responder handler (e.g. PanResponder) register a no-op touch listener so they can be recognized as interactable.',
        expectedReleaseValue: true,
        purpose: 'experimentation',
      },
      ossReleaseStage: 'none',
    },
    enableInteractiveInlineButtons: {
      defaultValue: false,
      metadata: {
        dateAdded: '2026-10-30',
        description:
          'When enabled, inline text with a button role produces a ClickableSpan (like a link).',
        expectedReleaseValue: true,
        purpose: 'experimentation',
      },
      ossReleaseStage: 'none',
    },
    enableInteropViewManagerClassLookUpOptimizationIOS: {
      defaultValue: false,
      metadata: {
        dateAdded: '2025-06-17',
        description:
          'This is to fix the issue with interop view manager where component descriptor lookup is causing ViewManager to preload.',
        expectedReleaseValue: true,
        purpose: 'experimentation',
      },
      ossReleaseStage: 'none',
    },
    enableIntersectionObserverByDefault: {
      defaultValue: false,
      metadata: {
        description:
          'Enables the IntersectionObserver Web API in React Native.',
        expectedReleaseValue: true,
        purpose: 'release',
      },
      ossReleaseStage: 'canary',
    },
    enableKeyEvents: {
      defaultValue: false,
      metadata: {
        dateAdded: '2025-10-17',
        description:
          'Enables key up/down/press events to be sent to JS from components',
        expectedReleaseValue: true,
        purpose: 'experimentation',
      },
      ossReleaseStage: 'none',
    },
    enableLayoutAnimationsOnAndroid: {
      defaultValue: false,
      metadata: {
        description:
          'When enabled, LayoutAnimations API will animate state changes on Android.',
        expectedReleaseValue: true,
        purpose: 'release',
      },
      ossReleaseStage: 'none',
    },
    enableLayoutAnimationsOnIOS: {
      defaultValue: true,
      metadata: {
        description:
          'When enabled, LayoutAnimations API will animate state changes on iOS.',
        expectedReleaseValue: true,
        purpose: 'release',
      },
      ossReleaseStage: 'none',
    },
    enableModuleArgumentNSNullConversionIOS: {
      defaultValue: false,
      metadata: {
        description:
          'Enable NSNull conversion when handling module arguments on iOS',
        expectedReleaseValue: true,
        purpose: 'release',
      },
      ossReleaseStage: 'none',
    },
    enableMountingCoordinatorPullModelAndroid: {
      dangerouslyExposeInPublicCppHeaders: true,
      defaultValue: false,
      metadata: {
        dateAdded: '2026-07-14',
        description:
          'When enabled, Android mounts transactions with the pull model (like iOS): the commit thread no longer pulls and builds the mount batch in schedulerShouldRenderTransactions. Instead the UI thread pulls the transaction itself at its next mount dispatch, builds the IntBufferBatchMountItem, and applies it synchronously. Requires `enableAccumulatedUpdatesInRawPropsAndroid` to be enabled as well, since a single pull may collapse several commits into one diff and therefore needs complete accumulated rawProps; when used together with Props 2.0, also enable `enableExclusivePropsUpdateAndroid` and `enablePropsUpdateReconciliationAndroid`.',
        expectedReleaseValue: true,
        purpose: 'experimentation',
      },
      ossReleaseStage: 'none',
    },
    enableMutationObserverByDefault: {
      defaultValue: false,
      metadata: {
        description: 'Enables the MutationObserver Web API in React Native.',
        expectedReleaseValue: true,
        purpose: 'release',
      },
      ossReleaseStage: 'none',
    },
    enableNativeCSSParsing: {
      dangerouslyExposeInPublicCppHeaders: true,
      defaultValue: false,
      metadata: {
        dateAdded: '2025-02-07',
        description:
          'Parse CSS strings using the Fabric CSS parser instead of ViewConfig processing',
        expectedReleaseValue: true,
        purpose: 'experimentation',
      },
      ossReleaseStage: 'none',
    },
    enableNetworkImageResizingAndroid: {
      defaultValue: false,
      metadata: {
        dateAdded: '2026-12-06',
        description:
          "When enabled, an Android Image with `resizeMethod` 'auto' (the default) asks Fresco to downscale http and https images towards the size of the view when decoding, as it already does for local files and as iOS does. Tiled images (`resizeMode` 'repeat') are not resized. When disabled, only local file and content images are resized.",
        expectedReleaseValue: true,
        purpose: 'experimentation',
      },
      ossReleaseStage: 'none',
    },
    enablePercentHeightAgainstDefiniteOwnerInStrictMode: {
      defaultValue: false,
      metadata: {
        dateAdded: '2026-12-15',
        description:
          'Resolves percentage heights only against a definite owner height under strict layout conformance. When disabled, Yoga can resolve them against the available height of an indefinite owner.',
        expectedReleaseValue: true,
        purpose: 'experimentation',
      },
      ossReleaseStage: 'none',
    },
    enablePreallocatedPropsDiffOnInsertAndroid: {
      defaultValue: false,
      metadata: {
        dateAdded: '2026-09-30',
        description:
          'When enabled together with `enableAccumulatedUpdatesInRawPropsAndroid`, the Insert of a preallocated view only sends the difference between the props the view was preallocated with and the inserted props, instead of sending all props again on every Insert.',
        expectedReleaseValue: true,
        purpose: 'experimentation',
      },
      ossReleaseStage: 'none',
    },
    enablePreparedTextAccessibilityCharacterLocations: {
      defaultValue: false,
      metadata: {
        dateAdded: '2026-12-04',
        description:
          'Expose accessibility character locations for prepared text on Android 14 and later.',
        expectedReleaseValue: true,
        purpose: 'experimentation',
      },
      ossReleaseStage: 'none',
    },
    enablePreparedTextLayout: {
      defaultValue: true,
      metadata: {
        dateAdded: '2025-05-01',
        description: 'Enables caching text layout artifacts for later reuse',
        expectedReleaseValue: true,
        purpose: 'experimentation',
      },
      ossReleaseStage: 'none',
    },
    enablePropsUpdateReconciliationAndroid: {
      dangerouslyExposeInPublicCppHeaders: true,
      defaultValue: false,
      metadata: {
        dateAdded: '2024-07-12',
        description:
          'When enabled, Android will receive prop updates based on the differences between the last rendered shadow node and the last committed shadow node.',
        expectedReleaseValue: true,
        purpose: 'experimentation',
      },
      ossReleaseStage: 'none',
    },
    enableResizeObserverByDefault: {
      defaultValue: false,
      metadata: {
        description: 'Enables the ResizeObserver Web API in React Native.',
        expectedReleaseValue: true,
        purpose: 'release',
      },
      ossReleaseStage: 'canary',
    },
    enableSwiftUIBasedFilters: {
      defaultValue: true,
      metadata: {
        dateAdded: '2025-07-30',
        description:
          'When enabled, it will use SwiftUI for filter effects like blur on iOS.',
        expectedReleaseValue: true,
        purpose: 'experimentation',
      },
      ossReleaseStage: 'stable',
    },
    enableTimerSleepAndroid: {
      defaultValue: false,
      metadata: {
        dateAdded: '2026-12-18',
        description:
          'On Android, stop polling frame callbacks while JavaScript timers wait for a distant deadline.',
        expectedReleaseValue: true,
        purpose: 'experimentation',
      },
      ossReleaseStage: 'none',
      skipJSAPI: true,
    },
    enableViewCulling: {
      defaultValue: false,
      metadata: {
        dateAdded: '2025-01-27',
        description:
          'Enables View Culling: as soon as a view goes off screen, it can be reused anywhere in the UI and pieced together with other items to create new UI elements.',
        expectedReleaseValue: true,
        purpose: 'experimentation',
      },
      ossReleaseStage: 'none',
    },
    enableViewRecycling: {
      defaultValue: false,
      metadata: {
        dateAdded: '2024-07-31',
        description:
          'Enables View Recycling. When enabled, individual ViewManagers must still opt-in.',
        expectedReleaseValue: true,
        purpose: 'experimentation',
      },
      ossReleaseStage: 'none',
    },
    enableViewRecyclingForImage: {
      defaultValue: true,
      metadata: {
        dateAdded: '2025-09-04',
        description:
          'Enables View Recycling for <Image> via ReactViewGroup/ReactViewManager.',
        expectedReleaseValue: true,
        purpose: 'experimentation',
      },
      ossReleaseStage: 'none',
    },
    enableViewRecyclingForScrollView: {
      defaultValue: false,
      metadata: {
        dateAdded: '2025-08-20',
        description:
          'Enables View Recycling for <ScrollView> via ReactViewGroup/ReactViewManager.',
        expectedReleaseValue: true,
        purpose: 'experimentation',
      },
      ossReleaseStage: 'none',
    },
    enableViewRecyclingForText: {
      defaultValue: true,
      metadata: {
        dateAdded: '2025-02-05',
        description:
          'Enables View Recycling for <Text> via ReactTextView/ReactTextViewManager.',
        expectedReleaseValue: true,
        purpose: 'experimentation',
      },
      ossReleaseStage: 'none',
    },
    enableViewRecyclingForView: {
      defaultValue: true,
      metadata: {
        dateAdded: '2025-02-05',
        description:
          'Enables View Recycling for <View> via ReactViewGroup/ReactViewManager.',
        expectedReleaseValue: true,
        purpose: 'experimentation',
      },
      ossReleaseStage: 'none',
    },
    enableVirtualViewContainerStateExperimental: {
      defaultValue: false,
      metadata: {
        dateAdded: '2025-10-09',
        description:
          'Enables the experimental version of `VirtualViewContainerState`.',
        expectedReleaseValue: true,
        purpose: 'experimentation',
      },
      ossReleaseStage: 'none',
    },
    fixBorderlessRippleAndroid: {
      defaultValue: false,
      metadata: {
        dateAdded: '2026-10-06',
        description:
          'Prevents a borderless ripple feedback underlay from projecting the entire view background on Android, which could hide the background and ripple.',
        expectedReleaseValue: true,
        purpose: 'experimentation',
      },
      ossReleaseStage: 'canary',
    },
    fixMappingOfEventPrioritiesBetweenFabricAndReact: {
      defaultValue: false,
      metadata: {
        dateAdded: '2024-06-18',
        description:
          'Uses the default event priority instead of the discreet event priority by default when dispatching events from Fabric to React.',
        expectedReleaseValue: true,
        purpose: 'experimentation',
      },
      ossReleaseStage: 'none',
    },
    fixMultilineContentJumpAndroid: {
      defaultValue: false,
      metadata: {
        dateAdded: '2026-11-27',
        description:
          'Flushes TextInput state updates synchronously on Android when a multiline input changes line count, so the new height mounts in the same frame instead of the content jumping. Pairs with enableFollowUpMountItemDispatchAndroid for updates that happen during mount dispatch.',
        expectedReleaseValue: true,
        purpose: 'experimentation',
      },
      ossReleaseStage: 'none',
    },
    fixProgrammaticScrollMomentumEventsIOS: {
      defaultValue: false,
      metadata: {
        dateAdded: '2026-11-11',
        description:
          'Dispatches `onMomentumScrollBegin` and `onMomentumScrollEnd` as an ordered pair for animated programmatic scrolls on iOS, and neither for non-animated programmatic scrolls.',
        expectedReleaseValue: true,
        purpose: 'experimentation',
      },
      ossReleaseStage: 'canary',
    },
    fixTextInlineViewLineHeight: {
      defaultValue: false,
      metadata: {
        dateAdded: '2026-10-20',
        description:
          'Grows lines of text with `lineHeight` to fit taller inline views instead of letting them overflow, keeps lines after an inline view at `lineHeight` on Android, and aligns inline views with the text baseline on iOS.',
        expectedReleaseValue: true,
        purpose: 'experimentation',
      },
      ossReleaseStage: 'canary',
    },
    fixTextLayoutOnPixelDensityChange: {
      defaultValue: false,
      metadata: {
        dateAdded: '2026-10-11',
        description:
          'Re-measures text and re-sends padding and overflow insets to mounted views when the pixel density changes, so text and padded views do not keep sizes from the old density.',
        expectedReleaseValue: true,
        purpose: 'experimentation',
      },
      ossReleaseStage: 'none',
    },
    fixYogaFlexBasisFitContentInMainAxis: {
      defaultValue: false,
      metadata: {
        dateAdded: '2026-03-09',
        description:
          'Fix flex basis computation to not apply FitContent constraint in the main axis for non-measure container nodes, preventing unnecessary re-measurement in scroll containers.',
        expectedReleaseValue: true,
        purpose: 'experimentation',
      },
      ossReleaseStage: 'none',
    },
    fuseboxAssertSingleHostState: {
      defaultValue: true,
      metadata: {
        description:
          'Enable system assertion validating that Fusebox is configured with a single host. When set, the CDP backend will dynamically disable features (Perf and Network) in the event that multiple hosts are registered (undefined behaviour), and broadcast this over `ReactNativeApplication.systemStateChanged`.',
        expectedReleaseValue: true,
        purpose: 'operational',
      },
      ossReleaseStage: 'stable',
    },
    fuseboxEnabledRelease: {
      defaultValue: false,
      metadata: {
        description:
          'Flag determining if the React Native DevTools (Fusebox) CDP backend should be enabled in release builds. This flag is global and should not be changed across React Host lifetimes.',
        expectedReleaseValue: true,
        purpose: 'release',
      },
      ossReleaseStage: 'none',
    },
    fuseboxFrameRecordingEnabled: {
      defaultValue: true,
      metadata: {
        dateAdded: '2026-03-05',
        description:
          'Enable frame timings and screenshots support in the React Native DevTools CDP backend. This flag is global and should not be changed across React Host lifetimes.',
        expectedReleaseValue: true,
        purpose: 'experimentation',
      },
      ossReleaseStage: 'stable',
    },
    fuseboxScreenshotCaptureEnabled: {
      defaultValue: true,
      metadata: {
        dateAdded: '2026-04-01',
        description:
          'Enable Page.captureScreenshot CDP method support in the React Native DevTools CDP backend. This flag is global and should not be changed across React Host lifetimes.',
        expectedReleaseValue: true,
        purpose: 'experimentation',
      },
      ossReleaseStage: 'stable',
    },
    fuseboxWebSocketEventsEnabled: {
      defaultValue: true,
      metadata: {
        dateAdded: '2026-07-11',
        description:
          'Enable reporting of WebSocket network events (`Network.webSocket*` CDP events) to the React Native DevTools CDP backend.',
        expectedReleaseValue: true,
        purpose: 'experimentation',
      },
      ossReleaseStage: 'stable',
    },
    keepTimersRunningWhileHostPausedAndroid: {
      defaultValue: false,
      metadata: {
        dateAdded: '2026-10-22',
        description:
          'Keep JS timers running on Android while the React host is paused, stopping them only when the React instance is destroyed. Matches iOS, where timers do not depend on host lifecycle.',
        expectedReleaseValue: true,
        purpose: 'experimentation',
      },
      ossReleaseStage: 'none',
    },
    optimizedAnimatedPropUpdates: {
      defaultValue: false,
      metadata: {
        dateAdded: '2026-04-07',
        description:
          'When enabled, uses optimized platform-specific paths to apply animated props synchronously. On Android, this uses a batched int/double buffer protocol with a single JNI call. Other platforms apply the props of each view through the existing synchronous update.',
        expectedReleaseValue: true,
        purpose: 'experimentation',
      },
      ossReleaseStage: 'canary',
    },
    overrideBySynchronousMountPropsAtMountingAndroid: {
      defaultValue: true,
      metadata: {
        dateAdded: '2025-09-04',
        description:
          'Override props at mounting with synchronously mounted (i.e. direct manipulation) props from Native Animated.',
        expectedReleaseValue: true,
        purpose: 'experimentation',
      },
      ossReleaseStage: 'none',
    },
    perfIssuesEnabled: {
      defaultValue: false,
      metadata: {
        dateAdded: '2025-10-24',
        description:
          'Enable reporting Performance Issues (`detail.devtools.performanceIssue`). Displayed in the V2 Performance Monitor and the "Performance Issues" sub-panel in DevTools.',
        expectedReleaseValue: true,
        purpose: 'experimentation',
      },
      ossReleaseStage: 'none',
    },
    perfMonitorV2Enabled: {
      defaultValue: false,
      metadata: {
        dateAdded: '2025-07-16',
        description:
          'Enable the V2 in-app Performance Monitor. This flag is global and should not be changed across React Host lifetimes.',
        expectedReleaseValue: true,
        purpose: 'experimentation',
      },
      ossReleaseStage: 'none',
    },
    preparedTextCacheSize: {
      defaultValue: 1000,
      metadata: {
        description: 'Number cached PreparedLayouts in TextLayoutManager cache',
        expectedReleaseValue: 1000,
        purpose: 'operational',
      },
      ossReleaseStage: 'none',
    },
    preventShadowTreeCommitExhaustion: {
      defaultValue: false,
      metadata: {
        dateAdded: '2025-07-23',
        description:
          'Enables a new mechanism in ShadowTree to prevent problems caused by multiple threads trying to commit concurrently. If a thread tries to commit a few times unsuccessfully, it will acquire a lock and try again.',
        expectedReleaseValue: true,
        purpose: 'experimentation',
      },
      ossReleaseStage: 'experimental',
    },
    redBoxV2Android: {
      defaultValue: false,
      metadata: {
        dateAdded: '2026-03-25',
        description:
          'Use the redesigned RedBox error overlay on Android, styled to match the LogBox visual language.',
        expectedReleaseValue: true,
        purpose: 'experimentation',
      },
      ossReleaseStage: 'none',
    },
    redBoxV2IOS: {
      defaultValue: false,
      metadata: {
        dateAdded: '2026-03-25',
        description:
          'Use the redesigned RedBox error overlay on iOS, styled to match the LogBox visual language.',
        expectedReleaseValue: true,
        purpose: 'experimentation',
      },
      ossReleaseStage: 'none',
    },
    serializeModalPresentationIOS: {
      defaultValue: false,
      metadata: {
        dateAdded: '2026-12-06',
        description:
          'Queue overlapping iOS Modal presentations per presenting view controller until the active modal finishes dismissing.',
        expectedReleaseValue: true,
        purpose: 'experimentation',
      },
      ossReleaseStage: 'canary',
    },
    shouldPressibilityUseW3CPointerEventsForHover: {
      defaultValue: false,
      metadata: {
        description:
          'Function used to enable / disable Pressibility from using W3C Pointer Events for its hover callbacks',
        expectedReleaseValue: true,
        purpose: 'release',
      },
      ossReleaseStage: 'none',
    },
    shouldTriggerResponderTransferOnScrollAndroid: {
      defaultValue: false,
      metadata: {
        dateAdded: '2025-09-30',
        description:
          'Do not emit touchcancel from Android ScrollView, instead native topScroll event will trigger responder transfer and terminate in RN renderer.',
        expectedReleaseValue: true,
        purpose: 'experimentation',
      },
      ossReleaseStage: 'none',
    },
    skipActivityIdentityAssertionOnHostPause: {
      defaultValue: false,
      metadata: {
        dateAdded: '2025-07-15',
        description:
          'Skip activity identity assertion in ReactHostImpl::onHostPause()',
        expectedReleaseValue: true,
        purpose: 'experimentation',
      },
      ossReleaseStage: 'none',
    },
    skipNativePropsForViewManagerWithDelegateAndroid: {
      defaultValue: false,
      metadata: {
        dateAdded: '2026-10-21',
        description:
          'Skip native prop metadata generation on Android for view managers with custom delegates. Requires their components to use static view configs.',
        expectedReleaseValue: true,
        purpose: 'experimentation',
      },
      ossReleaseStage: 'none',
    },
    skipUnchangedChildrenInDifferentiator: {
      defaultValue: false,
      metadata: {
        dateAdded: '2026-10-20',
        description:
          'When a node changes, the differ leaves out its children that are unchanged in both trees instead of describing and comparing them.',
        expectedReleaseValue: true,
        purpose: 'experimentation',
      },
      ossReleaseStage: 'none',
    },
    skipUnhandledImageLoadEventsAndroid: {
      defaultValue: false,
      metadata: {
        dateAdded: '2026-12-06',
        description:
          'When enabled, an Android Image sends only the load events (load start, progress, load, load end, error) that have a JS handler, instead of all of them once any load handler is set.',
        expectedReleaseValue: true,
        purpose: 'experimentation',
      },
      ossReleaseStage: 'none',
    },
    syncAndroidClipBoundsWithOverflow: {
      defaultValue: false,
      metadata: {
        description:
          'Override getClipBounds on Android views to return the padding box when overflow is hidden',
        expectedReleaseValue: true,
        purpose: 'release',
      },
      ossReleaseStage: 'none',
    },
    traceTurboModulePromiseRejectionsOnAndroid: {
      defaultValue: false,
      metadata: {
        description:
          'Enables storing js caller stack when creating promise in native module. This is useful in case of Promise rejection and tracing the cause.',
        expectedReleaseValue: true,
        purpose: 'operational',
      },
      ossReleaseStage: 'none',
    },
    updateRuntimeShadowNodeReferencesOnCommit: {
      defaultValue: false,
      metadata: {
        dateAdded: '2025-04-15',
        description:
          'When enabled, runtime shadow node references will be updated during the commit. This allows running RSNRU from any thread without corrupting the renderer state.',
        expectedReleaseValue: true,
        purpose: 'experimentation',
      },
      ossReleaseStage: 'none',
    },
    updateRuntimeShadowNodeReferencesOnCommitThread: {
      defaultValue: false,
      metadata: {
        dateAdded: '2026-02-11',
        description:
          'When enabled, runtime shadow node references will be updated during the commit only on the allowed thread.',
        expectedReleaseValue: true,
        purpose: 'experimentation',
      },
      ossReleaseStage: 'none',
    },
    useFabricInterop: {
      defaultValue: true,
      metadata: {
        description:
          'Should this application enable the Fabric Interop Layer for Android? If yes, the application will behave so that it can accept non-Fabric components and render them on Fabric. This toggle is controlling extra logic such as custom event dispatching that are needed for the Fabric Interop Layer to work correctly.',
        expectedReleaseValue: false,
        purpose: 'operational',
      },
      ossReleaseStage: 'none',
    },
    useJavaPreparedLayoutCacheAndroid: {
      defaultValue: false,
      metadata: {
        dateAdded: '2026-12-04',
        description:
          'When enabled, PreparedLayout instances are stored in a Java-heap cache keyed by opaque ID (managed by C++ handle lifetime) rather than held via JNI global references.',
        expectedReleaseValue: true,
        purpose: 'experimentation',
      },
      ossReleaseStage: 'none',
    },
    useNativeViewConfigsInBridgelessMode: {
      defaultValue: false,
      metadata: {
        dateAdded: '2024-04-03',
        description:
          'When enabled, the native view configs are used in bridgeless mode.',
        expectedReleaseValue: true,
        purpose: 'experimentation',
      },
      ossReleaseStage: 'canary',
    },
    useNestedScrollViewAndroid: {
      defaultValue: false,
      metadata: {
        dateAdded: '2026-01-16',
        description:
          'When enabled, ReactScrollView will extend NestedScrollView instead of ScrollView on Android for improved nested scrolling support.',
        expectedReleaseValue: true,
        purpose: 'experimentation',
      },
      ossReleaseStage: 'none',
    },
    useSharedAnimatedBackend: {
      dangerouslyExposeInPublicCppHeaders: true,
      defaultValue: false,
      metadata: {
        dateAdded: '2025-08-02',
        description: 'Use shared animation backend in C++ Animated',
        expectedReleaseValue: true,
        purpose: 'experimentation',
      },
      ossReleaseStage: 'canary',
    },
    useTraitHiddenOnAndroid: {
      defaultValue: false,
      metadata: {
        dateAdded: '2025-10-09',
        description: 'Use Trait::hidden on Android',
        expectedReleaseValue: true,
        purpose: 'experimentation',
      },
      ossReleaseStage: 'none',
    },
    useTurboModuleInterop: {
      defaultValue: false,
      metadata: {
        dateAdded: '2024-07-28',
        description:
          'In Bridgeless mode, should legacy NativeModules use the TurboModule system?',
        expectedReleaseValue: true,
        purpose: 'experimentation',
      },
      ossReleaseStage: 'canary',
    },
    useWindowDensityForDisplayMetricsAndroid: {
      defaultValue: false,
      metadata: {
        dateAdded: '2026-10-11',
        description:
          'Keeps the window density in the screen display metrics instead of the physical display density, so text is measured at the density the window renders at.',
        expectedReleaseValue: true,
        purpose: 'experimentation',
      },
      ossReleaseStage: 'none',
    },
    viewCullingOutsetRatio: {
      defaultValue: 0,
      metadata: {
        description:
          'Outset the culling context frame with the provided ratio. The culling context frame size will be outset by width * ratio on the left and right, and height * ratio on the top and bottom.',
        expectedReleaseValue: 0,
        purpose: 'operational',
      },
      ossReleaseStage: 'none',
    },
    viewTransitionEnabled: {
      defaultValue: false,
      metadata: {
        dateAdded: '2026-02-09',
        description:
          'Enable the View Transition API for animating transitions between views.',
        expectedReleaseValue: true,
        purpose: 'experimentation',
      },
      ossReleaseStage: 'none',
    },
    viewTransitionUseHardwareBitmapAndroid: {
      defaultValue: false,
      metadata: {
        dateAdded: '2026-05-04',
        description:
          'Use hardware bitmaps for view transition snapshots on Android.',
        expectedReleaseValue: true,
        purpose: 'experimentation',
      },
      ossReleaseStage: 'none',
    },
    virtualViewPrerenderRatio: {
      defaultValue: 5,
      metadata: {
        description: 'Initial prerender ratio for VirtualView.',
        expectedReleaseValue: 5,
        purpose: 'operational',
      },
      ossReleaseStage: 'none',
    },
  },

  jsOnly: {
    ...testDefinitions.jsOnly,
    animatedDeferStartOfTimingAnimations: {
      defaultValue: false,
      metadata: {
        dateAdded: '2026-05-26',
        description:
          'When enabled, the JS Animated layer defers the start of native-driven timing animations to the first rendered frame and re-anchors timing to prevent skipping initial frames when the UI thread is busy with layout work.',
        expectedReleaseValue: true,
        purpose: 'experimentation',
      },
      ossReleaseStage: 'none',
    },
    animatedForceNativeDriver: {
      defaultValue: false,
      metadata: {
        dateAdded: '2026-06-10',
        description:
          'When enabled, forces `useNativeDriver` to `true` for all Animated animations and events, overriding the config (including an explicit `false`). Has no effect unless the shared animated backend is enabled, which is required to support native driver for all props.',
        expectedReleaseValue: true,
        purpose: 'experimentation',
      },
      ossReleaseStage: 'none',
    },
    animatedKeepListenersOnDetach: {
      defaultValue: true,
      metadata: {
        dateAdded: '2026-08-14',
        description:
          'When enabled, detaching an animated node from the graph retains listeners registered with `addListener` instead of removing them, so an `Animated.Value` that outlives the components using it still notifies them once it is attached again.',
        expectedReleaseValue: true,
        purpose: 'experimentation',
      },
      ossReleaseStage: 'none',
    },
    animatedShouldSyncValueBeforeStartCallback: {
      defaultValue: true,
      metadata: {
        dateAdded: '2026-06-01',
        description:
          'When a useNativeDriver animation completes, syncs the JS-side AnimatedValue with the post-animation value BEFORE invoking the user-supplied start({finished}) callback. Without the flag, the callback observes the pre-animation value, which can cause downstream re-renders to read stale interpolation outputs.',
        expectedReleaseValue: true,
        purpose: 'experimentation',
      },
      ossReleaseStage: 'none',
    },
    deferFlatListFocusChangeRenderUpdate: {
      defaultValue: false,
      metadata: {
        dateAdded: '2025-07-02',
        description:
          'Use the deferred cell render update mechanism for focus change in FlatList.',
        expectedReleaseValue: true,
        purpose: 'experimentation',
      },
      ossReleaseStage: 'none',
    },
    delayPressInInScrollView: {
      defaultValue: false,
      metadata: {
        dateAdded: '2026-11-27',
        description:
          'Delay `onPressIn` of `Pressable` placed inside a `ScrollView`, so press feedback does not show when the touch turns into a scroll.',
        expectedReleaseValue: true,
        purpose: 'experimentation',
      },
      ossReleaseStage: 'none',
    },
    enableStableFabricTextIdentity: {
      defaultValue: false,
      metadata: {
        dateAdded: '2026-12-02',
        description:
          'Preserve Fabric text node identity when the text contents change.',
        expectedReleaseValue: true,
        purpose: 'experimentation',
      },
      ossReleaseStage: 'none',
    },
    enableVirtualizedListDirectionalWindow: {
      defaultValue: false,
      metadata: {
        dateAdded: '2026-12-09',
        description:
          'VirtualizedList splits its window by scroll direction instead of half on each side: with the default windowSize, up to 3 viewports of cells ahead of the scroll direction and 1 behind it; with a windowSize set by the app, its overscan split 3/4 ahead and 1/4 behind. Cells are refilled in chunks, and the scroll range extends past the last measured cell by an estimate of one lead, so that flings do not stop there.',
        expectedReleaseValue: true,
        purpose: 'experimentation',
      },
      ossReleaseStage: 'none',
    },
    externalElementInspectionEnabled: {
      defaultValue: true,
      metadata: {
        dateAdded: '2026-02-04',
        description:
          'Enable the external inspection API for DevTools to communicate with the Inspector overlay.',
        expectedReleaseValue: true,
        purpose: 'experimentation',
      },
      ossReleaseStage: 'none',
    },
    fixCrossOrientationNestedListViewability: {
      defaultValue: false,
      metadata: {
        dateAdded: '2026-09-29',
        description:
          'When enabled, a VirtualizedList nested inside a list of the opposite orientation does not report viewable items while its containing cell is outside the parent viewport.',
        expectedReleaseValue: true,
        purpose: 'experimentation',
      },
      ossReleaseStage: 'none',
    },
    fixVirtualizeListCollapseWindowSize: {
      defaultValue: false,
      metadata: {
        dateAdded: '2024-11-22',
        description:
          'Fixing an edge case where the current window size is not properly calculated with fast scrolling. Window size collapsed to 1 element even if windowSize more than the current amount of elements',
        expectedReleaseValue: true,
        purpose: 'experimentation',
      },
      ossReleaseStage: 'none',
    },
    isLayoutAnimationEnabled: {
      defaultValue: true,
      metadata: {
        description:
          'Function used to enable / disabled Layout Animations in React Native.',
        expectedReleaseValue: true,
        purpose: 'release',
      },
      ossReleaseStage: 'none',
    },
    shouldUseAnimatedObjectForTransform: {
      defaultValue: false,
      metadata: {
        dateAdded: '2024-02-05',
        description:
          'Enables use of AnimatedObject for animating transform values.',
        expectedReleaseValue: true,
        purpose: 'experimentation',
      },
      ossReleaseStage: 'none',
    },
    shouldUseRemoveClippedSubviewsAsDefaultOnIOS: {
      defaultValue: false,
      metadata: {
        dateAdded: '2024-02-05',
        description:
          'removeClippedSubviews prop will be used as the default in FlatList on iOS to match Android',
        expectedReleaseValue: true,
        purpose: 'experimentation',
      },
      ossReleaseStage: 'none',
    },
    shouldUseSetNativePropsInFabric: {
      defaultValue: true,
      metadata: {
        dateAdded: '2024-03-05',
        description: 'Enables use of setNativeProps in JS driven animations.',
        expectedReleaseValue: true,
        purpose: 'experimentation',
      },
      ossReleaseStage: 'none',
    },
  },
};

// Keep it as a CommonJS module so we can easily import it from Node.js
module.exports = definitions;
