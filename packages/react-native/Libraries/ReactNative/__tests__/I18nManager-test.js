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
const mockForceRTL: JestMockFn<[boolean], ?boolean> = jest.fn();

jest.mock('../NativeI18nManager', () => ({
  __esModule: true,
  default: {
    getConstants: () => mockGetConstants(),
    forceRTL: (forceRTL: boolean) => mockForceRTL(forceRTL),
  },
}));

describe('I18nManager', () => {
  beforeEach(() => {
    jest.resetModules();
    mockGetConstants.mockReset();
    mockForceRTL.mockReset();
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

  it('updates isRTL when forceRTL returns a boolean', () => {
    mockGetConstants.mockReturnValue({isRTL: false});
    mockForceRTL.mockImplementation(forceRTL => forceRTL);
    const I18nManager = require('../I18nManager').default;

    I18nManager.forceRTL(true);

    expect(mockForceRTL).toHaveBeenCalledWith(true);
    expect(mockGetConstants).toHaveBeenCalledTimes(1);
    expect(I18nManager.isRTL).toBe(true);
    expect(I18nManager.getConstants()).toEqual({
      doLeftAndRightSwapInRTL: false,
      isRTL: true,
    });
  });

  it('keeps isRTL when forceRTL returns nothing on older native binaries', () => {
    mockGetConstants.mockReturnValue({isRTL: false});
    mockForceRTL.mockReturnValue(undefined);
    const I18nManager = require('../I18nManager').default;

    I18nManager.forceRTL(true);

    expect(mockForceRTL).toHaveBeenCalledWith(true);
    expect(I18nManager.isRTL).toBe(false);
  });
});
