/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @format
 */

import type {EventConfig} from '../../../Libraries/Animated/AnimatedEvent';
import type {AnimationConfig} from '../../../Libraries/Animated/animations/Animation';
import type {
  AnimatedNodeConfig,
  EventMapping,
} from '../../../Libraries/Animated/NativeAnimatedModule';
import type {Node} from '../../../Libraries/Renderer/shims/ReactNativeTypes';

import NativeAnimatedModule from '../../../Libraries/Animated/NativeAnimatedModule';
import NativeEventEmitter from '../../../Libraries/EventEmitter/NativeEventEmitter';
import Platform from '../../../Libraries/Utilities/Platform';
import * as ReactNativeFeatureFlags from '../featureflags/ReactNativeFeatureFlags';
import invariant from 'invariant';
import nullthrows from 'nullthrows';

let __nativeAnimatedNodeTagCount = 1; /* used for animated nodes */
let __nativeAnimationIdCount = 1; /* used for started animations */

let nativeEventEmitter;

const queue: Array<() => void> = [];
let flushQueueVersion = 0;

// Schedules a flush after the current batch, replacing any pending flush.
function scheduleQueueFlush(): void {
  if (process.env.NODE_ENV === 'test') {
    // TODO: T275950736 - remove this path once Jest tests no longer depend on
    // flushing synchronously.
    API.flushQueue();
  } else {
    const flushVersion = ++flushQueueVersion;
    queueMicrotask(() => {
      if (flushVersion === flushQueueVersion) {
        API.flushQueue();
      }
    });
  }
}

function createNativeOperations(): NonNullable<typeof NativeAnimatedModule> {
  const methodNames = [
    'createAnimatedNode',
    'updateAnimatedNodeConfig',
    'getValue',
    'startListeningToAnimatedNodeValue',
    'stopListeningToAnimatedNodeValue',
    'connectAnimatedNodes',
    'disconnectAnimatedNodes',
    'startAnimatingNode',
    'stopAnimation',
    'setAnimatedNodeValue',
    'setAnimatedNodeOffset',
    'flattenAnimatedNodeOffset',
    'extractAnimatedNodeOffset',
    'connectAnimatedNodeToView',
    'disconnectAnimatedNodeFromView',
    'restoreDefaultValues',
    'dropAnimatedNode',
    'addAnimatedEventToView',
    'removeAnimatedEventFromView',
    'addListener',
    'removeListener',
  ];
  if (
    //eslint-disable-next-line
    ReactNativeFeatureFlags.useSharedAnimatedBackend() &&
    NativeAnimatedModule?.connectAnimatedNodeToShadowNodeFamily != null
  ) {
    methodNames.push('connectAnimatedNodeToShadowNodeFamily');
  }
  const nativeOperations: {
    [key: Values<typeof methodNames>]: (
      ...rest: ReadonlyArray<unknown>
    ) => void,
  } = {};
  for (let ii = 0, length = methodNames.length; ii < length; ii++) {
    const methodName = methodNames[ii];
    nativeOperations[methodName] = (...args) => {
      /* $FlowFixMe[prop-missing] Natural Inference rollout. See
       * https://fburl.com/workplace/6291gfvu */
      const method = nullthrows(NativeAnimatedModule)[methodName];
      queue.push(() => method(...args));
      // A non-empty queue already has a flush scheduled.
      if (queue.length === 1) {
        scheduleQueueFlush();
      }
    };
  }
  // $FlowExpectedError[incompatible-type] - Dynamism.
  return nativeOperations;
}

const NativeOperations = createNativeOperations();

/**
 * Wrappers around NativeAnimatedModule to provide flow and autocomplete support for
 * the native module methods, and automatic queue management
 */
const API = {
  addAnimatedEventToView(
    viewTag: number,
    eventName: string,
    eventMapping: EventMapping,
  ) {
    NativeOperations.addAnimatedEventToView(viewTag, eventName, eventMapping);
  },
  connectAnimatedNodes(parentTag: number, childTag: number): void {
    NativeOperations.connectAnimatedNodes(parentTag, childTag);
  },
  connectAnimatedNodeToShadowNodeFamily(
    nodeTag: number,
    shadowNode: Node,
  ): void {
    NativeOperations.connectAnimatedNodeToShadowNodeFamily?.(
      nodeTag,
      shadowNode,
    );
  },
  releaseAnimatedProps(
    shadowNode: Node,
    props: {[key: string]: unknown},
  ): void {
    // Not batched: it has to land before the React commit.
    NativeAnimatedModule?.releaseAnimatedProps?.(shadowNode, props);
  },
  connectAnimatedNodeToView(nodeTag: number, viewTag: number): void {
    NativeOperations.connectAnimatedNodeToView(nodeTag, viewTag);
  },
  createAnimatedNode(tag: number, config: AnimatedNodeConfig): void {
    if (config.disableBatchingForNativeCreate) {
      NativeAnimatedModule?.createAnimatedNode(tag, config);
    } else {
      NativeOperations.createAnimatedNode(tag, config);
    }
  },
  disconnectAnimatedNodeFromView(nodeTag: number, viewTag: number): void {
    NativeOperations.disconnectAnimatedNodeFromView(nodeTag, viewTag);
  },
  disconnectAnimatedNodes(parentTag: number, childTag: number): void {
    NativeOperations.disconnectAnimatedNodes(parentTag, childTag);
  },
  dropAnimatedNode(tag: number): void {
    NativeOperations.dropAnimatedNode(tag);
  },
  extractAnimatedNodeOffset(nodeTag: number): void {
    NativeOperations.extractAnimatedNodeOffset(nodeTag);
  },
  flattenAnimatedNodeOffset(nodeTag: number): void {
    NativeOperations.flattenAnimatedNodeOffset(nodeTag);
  },
  flushQueue(): void {
    invariant(NativeAnimatedModule, 'Native animated module is not available');
    flushQueueVersion++;

    if (queue.length === 0) {
      return;
    }

    NativeAnimatedModule?.startOperationBatch?.();

    for (let q = 0, l = queue.length; q < l; q++) {
      queue[q]();
    }
    queue.length = 0;

    NativeAnimatedModule?.finishOperationBatch?.();
  },
  getValue: ((tag, saveValueCallback) => {
    NativeOperations.getValue(tag, saveValueCallback);
  }) as NonNullable<typeof NativeAnimatedModule>['getValue'],
  removeAnimatedEventFromView(
    viewTag: number,
    eventName: string,
    animatedNodeTag: number,
  ) {
    NativeOperations.removeAnimatedEventFromView(
      viewTag,
      eventName,
      animatedNodeTag,
    );
  },
  restoreDefaultValues(nodeTag: number): void {
    NativeOperations.restoreDefaultValues?.(nodeTag);
  },
  setAnimatedNodeOffset(nodeTag: number, offset: number): void {
    NativeOperations.setAnimatedNodeOffset(nodeTag, offset);
  },
  setAnimatedNodeValue(nodeTag: number, value: number): void {
    NativeOperations.setAnimatedNodeValue(nodeTag, value);
  },
  startAnimatingNode: ((animationId, nodeTag, config, endCallback) => {
    NativeOperations.startAnimatingNode(
      animationId,
      nodeTag,
      config,
      endCallback,
    );
  }) as NonNullable<typeof NativeAnimatedModule>['startAnimatingNode'],
  startListeningToAnimatedNodeValue(tag: number): void {
    NativeOperations.startListeningToAnimatedNodeValue(tag);
  },
  stopAnimation(animationId: number) {
    NativeOperations.stopAnimation(animationId);
  },
  stopListeningToAnimatedNodeValue(tag: number): void {
    NativeOperations.stopListeningToAnimatedNodeValue(tag);
  },
  updateAnimatedNodeConfig(tag: number, config: AnimatedNodeConfig): void {
    NativeOperations.updateAnimatedNodeConfig?.(tag, config);
  },
};

function generateNewNodeTag(): number {
  return __nativeAnimatedNodeTagCount++;
}

function generateNewAnimationId(): number {
  return __nativeAnimationIdCount++;
}

function assertNativeAnimatedModule(): void {
  invariant(NativeAnimatedModule, 'Native animated module is not available');
}

let _warnedMissingNativeAnimated = false;

// Whether the native driver should be forced on for every animation, overriding
// the config (including an explicit `useNativeDriver: false`). This is only safe
// when the shared animated backend is enabled — that backend is what makes every
// prop drivable natively. Forcing native without it would break animations of
// props the legacy native driver doesn't support.
function isNativeDriverForced(): boolean {
  return (
    ReactNativeFeatureFlags.animatedForceNativeDriver() &&
    // eslint-disable-next-line
    ReactNativeFeatureFlags.useSharedAnimatedBackend()
  );
}

function shouldUseNativeDriver(
  config: Readonly<{...AnimationConfig, ...}> | EventConfig<unknown>,
): boolean {
  const forceNativeDriver = isNativeDriverForced();

  if (config.useNativeDriver == null && !forceNativeDriver) {
    console.warn(
      'Animated: `useNativeDriver` was not specified. This is a required ' +
        'option and must be explicitly set to `true` or `false`',
    );
  }

  const useNativeDriver = forceNativeDriver || config.useNativeDriver === true;

  if (useNativeDriver === true && !NativeAnimatedModule) {
    if (process.env.NODE_ENV !== 'test') {
      if (!_warnedMissingNativeAnimated) {
        console.warn(
          'Animated: `useNativeDriver` is not supported because the native ' +
            'animated module is missing. Falling back to JS-based animation. To ' +
            'resolve this, add `RCTAnimation` module to this app, or remove ' +
            '`useNativeDriver`. ' +
            'Make sure to run `bundle exec pod install` first. Read more about autolinking: https://github.com/react-native-community/cli/blob/master/docs/autolinking.md',
        );
        _warnedMissingNativeAnimated = true;
      }
    }
    return false;
  }

  return useNativeDriver;
}

function transformDataType(value: number | string): number | string {
  // Change the string type to number type so we can reuse the same logic in
  // iOS and Android platform
  if (typeof value !== 'string') {
    return value;
  }

  // Normalize degrees and radians to a number expressed in radians
  if (value.endsWith('deg')) {
    const degrees = parseFloat(value) || 0;
    return (degrees * Math.PI) / 180.0;
  } else if (value.endsWith('rad')) {
    return parseFloat(value) || 0;
  } else {
    return value;
  }
}

export default {
  API,
  assertNativeAnimatedModule,
  generateNewAnimationId,
  generateNewNodeTag,
  isNativeDriverForced,
  // $FlowExpectedError[unsafe-getters-setters] - unsafe getter lint suppression
  get nativeEventEmitter(): NativeEventEmitter {
    if (!nativeEventEmitter) {
      nativeEventEmitter = new NativeEventEmitter(
        // T88715063: NativeEventEmitter only used this parameter on iOS. Now it uses it on all platforms, so this code was modified automatically to preserve its behavior
        // If you want to use the native module on other platforms, please remove this condition and test its behavior
        Platform.OS !== 'ios' ? null : NativeAnimatedModule,
      );
    }
    return nativeEventEmitter;
  },
  shouldUseNativeDriver,
  transformDataType,
};
