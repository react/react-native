/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @format
 */

import type {BackHandlerImpl} from '../../src/private/backhandler/createBackHandler';

import createBackHandler from '../../src/private/backhandler/createBackHandler';
import DeviceEventBackPressSource from '../../src/private/backhandler/DeviceEventBackPressSource';

/**
 * Detects hardware button presses for back navigation and lets you register
 * event listeners for the system's back action. Event subscriptions are called
 * in reverse order (i.e. last registered subscription first). If one
 * subscription returns `true`, earlier subscriptions are not called.
 *
 * @see https://reactnative.dev/docs/backhandler
 * @platform android
 */
const BackHandler: BackHandlerImpl = createBackHandler(
  DeviceEventBackPressSource,
);

export default BackHandler;
