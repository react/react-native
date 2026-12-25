/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @format
 */

// Jest rather than Fantom: these need a fresh module registry per JS runtime
// and a stand-in for `DeviceEventManager`, which Fantom does not provide.

import typeof RCTDeviceEventEmitterType from '../../../../Libraries/EventEmitter/RCTDeviceEventEmitter';
import type {BackHandlerImpl} from '../createBackHandler';

const invariant = require('invariant');

const mockInvokeDefaultBackPressHandler = jest.fn();

jest.mock(
  '../../../../Libraries/NativeModules/specs/NativeDeviceEventManager',
  () => ({
    __esModule: true,
    default: {
      invokeDefaultBackPressHandler: mockInvokeDefaultBackPressHandler,
    },
  }),
);

type Runtime = {
  backHandler: BackHandlerImpl,
  RCTDeviceEventEmitter: RCTDeviceEventEmitterType,
};

// Each call loads the modules as a new JS runtime does, such as after a
// reload, and builds BackHandler the way the Android and Windows hosts do.
function startRuntime(): Runtime {
  let runtime: ?Runtime = null;
  jest.isolateModules(() => {
    const createBackHandler = require('../createBackHandler').default;
    runtime = {
      backHandler: createBackHandler(
        require('../DeviceEventBackPressSource').default,
      ),
      RCTDeviceEventEmitter:
        require('../../../../Libraries/EventEmitter/RCTDeviceEventEmitter')
          .default,
    };
  });
  invariant(runtime != null, 'Expected modules to load');
  return runtime;
}

describe('DeviceEventBackPressSource', () => {
  beforeEach(() => {
    mockInvokeDefaultBackPressHandler.mockClear();
  });

  it('runs the native default action when no handler consumes a press', () => {
    const {backHandler, RCTDeviceEventEmitter} = startRuntime();
    const subscription = backHandler.addEventListener(
      'hardwareBackPress',
      () => false,
    );

    RCTDeviceEventEmitter.emit('hardwareBackPress', {timeStamp: 1});
    subscription.remove();
    RCTDeviceEventEmitter.emit('hardwareBackPress', {timeStamp: 2});

    expect(mockInvokeDefaultBackPressHandler).toHaveBeenCalledTimes(2);
  });

  it('does not run the native default action for a consumed press', () => {
    const {backHandler, RCTDeviceEventEmitter} = startRuntime();
    backHandler.addEventListener('hardwareBackPress', () => true);

    RCTDeviceEventEmitter.emit('hardwareBackPress', {timeStamp: 1});

    expect(mockInvokeDefaultBackPressHandler).not.toHaveBeenCalled();
  });

  it('runs the native default action from exitApp()', () => {
    startRuntime().backHandler.exitApp();
    expect(mockInvokeDefaultBackPressHandler).toHaveBeenCalledTimes(1);
  });

  it('starts a reloaded runtime with one subscription and no handlers', () => {
    const before = startRuntime();
    const beforeHandler = jest.fn(() => true);
    before.backHandler.addEventListener('hardwareBackPress', beforeHandler);

    const after = startRuntime();
    expect(after.RCTDeviceEventEmitter.listenerCount('hardwareBackPress')).toBe(
      1,
    );
    const afterHandler = jest.fn(() => false);
    after.backHandler.addEventListener('hardwareBackPress', afterHandler);
    after.RCTDeviceEventEmitter.emit('hardwareBackPress', {timeStamp: 1});

    expect(after.RCTDeviceEventEmitter.listenerCount('hardwareBackPress')).toBe(
      1,
    );
    expect(beforeHandler).not.toHaveBeenCalled();
    expect(afterHandler).toHaveBeenCalledTimes(1);
    expect(mockInvokeDefaultBackPressHandler).toHaveBeenCalledTimes(1);
  });
});
