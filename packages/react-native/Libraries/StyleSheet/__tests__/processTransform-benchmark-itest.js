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

import processTransform from '../processTransform';
import * as Fantom from '@react-native/fantom';

const CSS_TRANSFORM =
  'translateX(10px) translateY(20%) scale(1.5) rotate(45deg)';

Fantom.unstable_benchmark
  .suite('processTransform', {minIterations: 1000})
  .test('parse CSS transform string', () => {
    processTransform(CSS_TRANSFORM);
  });
