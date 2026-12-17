/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @format
 */

import type {BackPressSource} from './createBackHandler';

import RCTDeviceEventEmitter from '../../../Libraries/EventEmitter/RCTDeviceEventEmitter';
import NativeDeviceEventManager from '../../../Libraries/NativeModules/specs/NativeDeviceEventManager';

/**
 * Back presses that native sends as the `hardwareBackPress` device event,
 * with `DeviceEventManager` running the default back action.
 */
const DeviceEventBackPressSource: BackPressSource = {
  subscribe: onBackPress =>
    RCTDeviceEventEmitter.addListener('hardwareBackPress', onBackPress),
  exitApp(): void {
    if (!NativeDeviceEventManager) {
      return;
    }
    NativeDeviceEventManager.invokeDefaultBackPressHandler();
  },
  listeners: 'live',
};

export default DeviceEventBackPressSource;
