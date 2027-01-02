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

jest.unmock('../Vibration');
jest.mock('../NativeVibration', () => ({
  __esModule: true,
  default: {vibrate: jest.fn()},
}));

const NativeVibration = require('../NativeVibration').default;
const Vibration = require('../Vibration').default;

describe('Vibration (iOS)', () => {
  it('does not revive a cancelled pattern when a new one is started', () => {
    jest.useFakeTimers();

    Vibration.vibrate([1000, 1000], true);
    Vibration.cancel();
    Vibration.vibrate([400, 800]);
    jest.advanceTimersByTime(10000);

    expect(NativeVibration.vibrate).toHaveBeenCalledTimes(2);
  });
});
