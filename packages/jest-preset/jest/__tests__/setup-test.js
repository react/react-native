/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict
 * @format
 */

const NativeExceptionsManager = jest.requireMock(
  'react-native/Libraries/Core/NativeExceptionsManager',
).default;

test('NativeAnimatedHelper is a mock', () => {
  const consoleWarn = jest.spyOn(console, 'warn').mockImplementation(() => {});

  try {
    const NativeAnimatedHelper: {
      assertNativeAnimatedModule: () => void,
      nativeEventEmitter: {addListener: () => void},
      shouldUseNativeDriver: () => boolean,
    } = jest.requireMock(
      'react-native/src/private/animated/NativeAnimatedHelper',
    ).default;

    expect(
      jest.isMockFunction(NativeAnimatedHelper.assertNativeAnimatedModule),
    ).toBe(true);
    expect(NativeAnimatedHelper.nativeEventEmitter).toBeDefined();
    expect(
      jest.isMockFunction(NativeAnimatedHelper.shouldUseNativeDriver),
    ).toBe(false);
    expect(consoleWarn).not.toHaveBeenCalled();
  } finally {
    consoleWarn.mockRestore();
  }
});

test('NativeExceptionsManager is a mock', () => {
  expect(jest.isMockFunction(NativeExceptionsManager.reportException)).toBe(
    true,
  );
});

test('native component mocks work with a partial react-native mock', () => {
  jest.isolateModules(() => {
    jest.doMock('react-native', () => ({}));

    expect(() => {
      jest.requireActual<unknown>('../RefreshControlMock');
      jest.requireActual<unknown>('../mocks/RefreshControl');
      jest.requireActual<unknown>('../mocks/ScrollView');
    }).not.toThrow();
  });
});

describe('performance.now', () => {
  beforeEach(() => {
    // The repository enables fake timers globally, which replace
    // `global.performance`. Restore the object that the preset defines.
    jest.useRealTimers();
  });

  afterEach(() => {
    jest.useFakeTimers();
  });

  test('is not a mock, so calls to it are not retained', () => {
    expect(jest.isMockFunction(performance.now)).toBe(false);
  });

  test('returns the current time', () => {
    const before = Date.now();
    const now = performance.now();
    const after = Date.now();

    expect(now).toBeGreaterThanOrEqual(before);
    expect(now).toBeLessThanOrEqual(after);
  });

  test('can be mocked with jest.spyOn', () => {
    const spy = jest.spyOn(performance, 'now').mockReturnValue(42);

    try {
      expect(performance.now()).toBe(42);
      expect(spy).toHaveBeenCalledTimes(1);
    } finally {
      spy.mockRestore();
    }
    expect(jest.isMockFunction(performance.now)).toBe(false);
  });
});
