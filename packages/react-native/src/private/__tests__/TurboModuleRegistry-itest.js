/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @format
 */

import NativeFantom from '../testing/fantom/specs/NativeFantom';

describe('TurboModuleRegistry', () => {
  it('can call a native module without setting up the React Native environment', () => {
    NativeFantom.validateEmptyMessageQueue();
    expect(global.navigator?.product).not.toBe('ReactNative');
  });
});
