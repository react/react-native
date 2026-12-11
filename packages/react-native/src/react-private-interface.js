/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @format
 */

'use strict';

// ----------------------------------------------------------------------------
// react-native/react-private-interface
//
// This is a private entry point allowing React to require React Native
// internals. These APIs should ONLY be used by first party React internals and
// are not part of our public API.
//
// IMPORTANT: Keep this file in sync with react-private-interface.js.flow.
// ----------------------------------------------------------------------------

import typeof BatchedBridge from '../Libraries/BatchedBridge/BatchedBridge';
import typeof RawEventEmitter from '../Libraries/Core/RawEventEmitter';
import typeof ReactFiberErrorDialog from '../Libraries/Core/ReactFiberErrorDialog';
import type {Spec as FabricUIManager} from '../Libraries/ReactNative/FabricUIManager';
import typeof {
  createPublicInstance,
  createPublicRootInstance,
  createPublicTextInstance,
  getInternalInstanceHandleFromPublicInstance,
  getNativeTagFromPublicInstance,
  getNodeFromPublicInstance,
} from '../Libraries/ReactNative/ReactFabricPublicInstance/ReactFabricPublicInstance';
import typeof {
  create as createAttributePayload,
  diff as diffAttributePayloads,
} from '../Libraries/ReactNative/ReactFabricPublicInstance/ReactNativeAttributePayload';
import typeof * as ReactNativeViewConfigRegistry from '../Libraries/Renderer/shims/ReactNativeViewConfigRegistry';
import typeof deepFreezeAndThrowOnMutationInDev from '../Libraries/Utilities/deepFreezeAndThrowOnMutationInDev';
import typeof * as ReactNativeFeatureFlags from './private/featureflags/ReactNativeFeatureFlags';
import typeof dispatchNativeEvent from './private/renderer/events/dispatchNativeEvent';

import defineLazyObjectProperty from '../Libraries/Utilities/defineLazyObjectProperty';

export type {PublicRootInstance} from '../Libraries/ReactNative/ReactFabricPublicInstance/ReactFabricPublicInstance';
export type PublicTextInstance = ReturnType<createPublicTextInstance>;

type ReactNativeFeatureFlagsForReact = {
  ...ReactNativeFeatureFlags,
  enableNativeEventTargetEventDispatching: () => boolean,
};

const reactPrivateInterface = {};

defineLazyObjectProperty(reactPrivateInterface, 'BatchedBridge', {
  get: (): BatchedBridge =>
    require('../Libraries/BatchedBridge/BatchedBridge').default,
});
defineLazyObjectProperty(reactPrivateInterface, 'ReactNativeFeatureFlags', {
  get: (): ReactNativeFeatureFlagsForReact => ({
    ...require('./private/featureflags/ReactNativeFeatureFlags'),
    // Removed from React Native (always enabled) but still read by the
    // vendored React renderer.
    enableNativeEventTargetEventDispatching: () => true,
  }),
});
defineLazyObjectProperty(
  reactPrivateInterface,
  'ReactNativeViewConfigRegistry',
  {
    get: (): ReactNativeViewConfigRegistry =>
      require('../Libraries/Renderer/shims/ReactNativeViewConfigRegistry'),
  },
);
// Stays a getter because it is null until native setup installs it
Object.defineProperty(reactPrivateInterface, 'fabricUIManager', {
  configurable: true,
  enumerable: true,
  get: (): ?FabricUIManager =>
    require('../Libraries/ReactNative/FabricUIManager').getFabricUIManager(),
});
defineLazyObjectProperty(
  reactPrivateInterface,
  'deepFreezeAndThrowOnMutationInDev',
  {
    get: (): deepFreezeAndThrowOnMutationInDev<{...} | Array<unknown>> =>
      require('../Libraries/Utilities/deepFreezeAndThrowOnMutationInDev')
        .default,
  },
);
defineLazyObjectProperty(reactPrivateInterface, 'ReactFiberErrorDialog', {
  get: (): ReactFiberErrorDialog =>
    require('../Libraries/Core/ReactFiberErrorDialog').default,
});
defineLazyObjectProperty(reactPrivateInterface, 'RawEventEmitter', {
  get: (): RawEventEmitter =>
    require('../Libraries/Core/RawEventEmitter').default,
});
defineLazyObjectProperty(reactPrivateInterface, 'createAttributePayload', {
  get: (): createAttributePayload =>
    require('../Libraries/ReactNative/ReactFabricPublicInstance/ReactNativeAttributePayload')
      .create,
});
defineLazyObjectProperty(reactPrivateInterface, 'diffAttributePayloads', {
  get: (): diffAttributePayloads =>
    require('../Libraries/ReactNative/ReactFabricPublicInstance/ReactNativeAttributePayload')
      .diff,
});
defineLazyObjectProperty(reactPrivateInterface, 'createPublicRootInstance', {
  get: (): createPublicRootInstance =>
    require('../Libraries/ReactNative/ReactFabricPublicInstance/ReactFabricPublicInstance')
      .createPublicRootInstance,
});
defineLazyObjectProperty(reactPrivateInterface, 'createPublicInstance', {
  get: (): createPublicInstance =>
    require('../Libraries/ReactNative/ReactFabricPublicInstance/ReactFabricPublicInstance')
      .createPublicInstance,
});
defineLazyObjectProperty(reactPrivateInterface, 'createPublicTextInstance', {
  get: (): createPublicTextInstance =>
    require('../Libraries/ReactNative/ReactFabricPublicInstance/ReactFabricPublicInstance')
      .createPublicTextInstance,
});
defineLazyObjectProperty(
  reactPrivateInterface,
  'getNativeTagFromPublicInstance',
  {
    get: (): getNativeTagFromPublicInstance =>
      require('../Libraries/ReactNative/ReactFabricPublicInstance/ReactFabricPublicInstance')
        .getNativeTagFromPublicInstance,
  },
);
defineLazyObjectProperty(reactPrivateInterface, 'getNodeFromPublicInstance', {
  get: (): getNodeFromPublicInstance =>
    require('../Libraries/ReactNative/ReactFabricPublicInstance/ReactFabricPublicInstance')
      .getNodeFromPublicInstance,
});
defineLazyObjectProperty(
  reactPrivateInterface,
  'getInternalInstanceHandleFromPublicInstance',
  {
    get: (): getInternalInstanceHandleFromPublicInstance =>
      require('../Libraries/ReactNative/ReactFabricPublicInstance/ReactFabricPublicInstance')
        .getInternalInstanceHandleFromPublicInstance,
  },
);
defineLazyObjectProperty(reactPrivateInterface, 'dispatchNativeEvent', {
  get: (): dispatchNativeEvent =>
    require('./private/renderer/events/dispatchNativeEvent').default,
});

// eslint-disable-next-line @react-native/monorepo/no-commonjs-exports
module.exports = reactPrivateInterface;
