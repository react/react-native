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

import type {I18nManagerConstants} from '../NativeI18nManager';

const mockGetConstants: JestMockFn<[], I18nManagerConstants> = jest.fn();

jest.mock('../NativeI18nManager', () => ({
  __esModule: true,
  default: {
    getConstants: () => mockGetConstants(),
    forceRTL: jest.fn(),
  },
}));

describe('I18nManager', () => {
  beforeEach(() => {
    jest.resetModules();
  });

  it('does not swap left and right styles when native does not send the constant', () => {
    mockGetConstants.mockReturnValue({isRTL: true});
    const I18nManager = require('../I18nManager').default;

    expect(I18nManager.getConstants().doLeftAndRightSwapInRTL).toBe(false);
  });

  it('reads doLeftAndRightSwapInRTL from older native binaries', () => {
    mockGetConstants.mockReturnValue({
      isRTL: true,
      doLeftAndRightSwapInRTL: true,
    });
    const I18nManager = require('../I18nManager').default;

    expect(I18nManager.getConstants().doLeftAndRightSwapInRTL).toBe(true);
  });
});
