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

import base64ToArrayBuffer from '../base64ToArrayBuffer';
import binaryToBase64 from '../binaryToBase64';
import * as Fantom from '@react-native/fantom';
import base64 from 'base64-js';

const suite = Fantom.unstable_benchmark.suite('base64', {
  minIterations: 5,
  minWarmupIterations: 1,
});

for (const [name, size] of [
  ['1 KB', 1024],
  ['64 KB', 64 * 1024],
  ['1 MB', 1024 * 1024],
  ['8 MB', 8 * 1024 * 1024],
]) {
  const bytes = new Uint8Array(size).map((_, i) => i * 31);
  const text = base64.fromByteArray(bytes);

  suite
    .test(`encode ${name}, base64-js`, () => {
      base64.fromByteArray(bytes);
    })
    .test(`encode ${name}, binaryToBase64`, () => {
      binaryToBase64(bytes);
    })
    .test(`decode ${name}, base64-js`, () => {
      base64.toByteArray(text);
    })
    .test(`decode ${name}, base64ToArrayBuffer`, () => {
      base64ToArrayBuffer(text);
    });
}
