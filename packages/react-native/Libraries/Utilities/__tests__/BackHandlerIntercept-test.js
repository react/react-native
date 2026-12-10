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

// The Android implementation is covered by BackHandler-itest.js. Fantom runs
// as Android, so the iOS implementation is tested here.
describe('BackHandler intercept option (iOS)', () => {
  it('offers the same subscription shape on other platforms', () => {
    // Shared code (RNTesterAppShared passes `intercept` from code that runs on
    // iOS too) calls these methods, so the no-op implementation has to have them.
    // $FlowFixMe[missing-platform-support] Testing the iOS implementation.
    const IOSBackHandler = require('../BackHandler.ios').default;

    const subscription = IOSBackHandler.addEventListener(
      'hardwareBackPress',
      () => true,
      {intercept: true},
    );

    expect(() => subscription.setInterceptEnabled(false)).not.toThrow();
    expect(() => subscription.remove()).not.toThrow();
    expect(() => IOSBackHandler.exitApp()).not.toThrow();
  });
});
