/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @format
 */

import '@react-native/fantom/src/setUpDefaultReactNativeEnvironment';

import EventEmitter from '../EventEmitter';
import * as Fantom from '@react-native/fantom';

let emptyEmitter: EventEmitter<{topPointerUp: [unknown], '*': [unknown]}>;
let clearedEmitter: EventEmitter<{topPointerUp: [unknown], '*': [unknown]}>;
const payload = {eventName: 'topPointerUp'};

Fantom.unstable_benchmark
  .suite('EventEmitter', {minIterations: 1000})
  .test(
    'emit with no listeners',
    () => {
      emptyEmitter.emit('topPointerUp', payload);
      emptyEmitter.emit('*', payload);
    },
    {
      beforeAll: () => {
        emptyEmitter = new EventEmitter();
      },
    },
  )
  .test(
    'emit after listener added and removed',
    () => {
      clearedEmitter.emit('topPointerUp', payload);
      clearedEmitter.emit('*', payload);
    },
    {
      beforeAll: () => {
        clearedEmitter = new EventEmitter();
        const sub = clearedEmitter.addListener('topPointerUp', () => {});
        sub.remove();
      },
    },
  );
