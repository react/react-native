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
import logError from '../logError';

describe('logError', () => {
  let mockConsoleError: JestMockFn<Array<unknown>, void>;

  beforeEach(() => {
    mockConsoleError = jest
      .spyOn(console, 'error')
      .mockImplementation(() => {});
  });

  afterEach(() => jest.restoreAllMocks());

  it('logs error messages to the console', () => {
    logError('This is a log message');

    expect(mockConsoleError).toHaveBeenCalledWith('This is a log message');
  });

  it('logs error messages with multiple arguments to the console', () => {
    const data = 'log';
    logError('This is a', data, 'message');

    expect(mockConsoleError).toHaveBeenCalledWith(
      'This is a',
      'log',
      'message',
    );
  });

  it('logs errors to the console', () => {
    logError(new Error('The error message'));

    expect(mockConsoleError.mock.calls[0][0]).toContain(
      'Error: "The error message".  Stack:',
    );
  });
});
