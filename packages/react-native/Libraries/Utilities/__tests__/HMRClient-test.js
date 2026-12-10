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

const mockSend = jest.fn();

jest.mock('metro-runtime/src/modules/HMRClient', () =>
  jest.fn(() => ({disable: jest.fn(), on: jest.fn(), send: mockSend})),
);
jest.mock('../../NativeModules/specs/NativeSourceCode', () => ({
  __esModule: true,
  default: {getConstants: () => ({scriptURL: 'http://localhost/index.bundle'})},
}));

beforeEach(() => {
  jest.resetModules();
});

test.each([
  // Android passes the scheme's default port when the bundle URL has none
  [80, 'http://localhost/a.bundle', true],
  // iOS passes no port when the bundle URL has none
  [null, 'http://localhost:8082/a.bundle', false],
])(
  'with setup() port %s, registerBundle(%s) registers: %s',
  (port, requestUrl, expected) => {
    const HMRClient = require('../HMRClient').default;
    // $FlowFixMe[incompatible-type] iOS passes null when there is no port
    HMRClient.setup('ios', 'index.bundle', 'localhost', port, false);
    mockSend.mockClear();

    HMRClient.registerBundle(requestUrl);

    expect(mockSend).toHaveBeenCalledTimes(expected ? 1 : 0);
  },
);
