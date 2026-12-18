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

import typeof RCTNetworkingType from '../RCTNetworking';

const invariant = require('invariant');

const mockSendRequest = jest.fn();
const mockAbortRequest = jest.fn();
const mockClearCookies = jest.fn();

jest.mock('../NativeNetworkingAndroid', () => ({
  __esModule: true,
  default: {
    sendRequest: mockSendRequest,
    abortRequest: mockAbortRequest,
    clearCookies: mockClearCookies,
    addListener: jest.fn(),
    removeListeners: jest.fn(),
  },
}));

function loadAndroidNetworking(): RCTNetworkingType {
  let networking: ?RCTNetworkingType = null;
  jest.isolateModules(() => {
    // $FlowFixMe[missing-platform-support]
    networking = require('../RCTNetworking.android').default;
  });
  invariant(networking != null, 'Expected RCTNetworking.android to load');
  return networking;
}

function sendTestRequest(networking: RCTNetworkingType): number {
  let assignedRequestId: ?number = null;
  networking.sendRequest(
    'GET',
    undefined,
    'https://example.com/resource',
    {},
    null,
    'text',
    false,
    0,
    requestId => {
      assignedRequestId = requestId;
    },
    false,
  );
  invariant(assignedRequestId != null, 'Expected callback to receive id');
  return assignedRequestId;
}

describe('RCTNetworking.android', () => {
  afterEach(() => {
    jest.restoreAllMocks();
    mockSendRequest.mockClear();
    mockAbortRequest.mockClear();
    mockClearCookies.mockClear();
  });

  it('does not restart request IDs at 1 across reloaded JS runtimes', () => {
    const randomSpy = jest.spyOn(Math, 'random');

    randomSpy.mockReturnValueOnce(0.25);
    const firstRuntime = loadAndroidNetworking();
    const firstId = sendTestRequest(firstRuntime);

    randomSpy.mockReturnValueOnce(0.75);
    const reloadedRuntime = loadAndroidNetworking();
    const reloadedId = sendTestRequest(reloadedRuntime);

    expect(firstId).toBeGreaterThanOrEqual(1);
    expect(firstId).toBeLessThanOrEqual(0x7fffffff);
    expect(reloadedId).toBeGreaterThanOrEqual(1);
    expect(reloadedId).toBeLessThanOrEqual(0x7fffffff);
    expect(reloadedId).not.toBe(firstId);
    expect(reloadedId).not.toBe(1);
    expect(mockSendRequest).toHaveBeenNthCalledWith(
      1,
      'GET',
      'https://example.com/resource',
      firstId,
      [],
      expect.any(Object),
      'text',
      false,
      0,
      false,
    );
    expect(mockSendRequest).toHaveBeenNthCalledWith(
      2,
      'GET',
      'https://example.com/resource',
      reloadedId,
      [],
      expect.any(Object),
      'text',
      false,
      0,
      false,
    );
  });

  it('increments sequentially and wraps at MAX_INT without returning 0', () => {
    // 0.9999999999999999 * 0x7fffffff floors to 0x7ffffffe; + 1 => 0x7fffffff
    jest.spyOn(Math, 'random').mockReturnValue(0.9999999999999999);
    const networking = loadAndroidNetworking();

    const id1 = sendTestRequest(networking);
    const id2 = sendTestRequest(networking);
    const id3 = sendTestRequest(networking);

    expect(id1).toBe(0x7fffffff);
    expect(id2).toBe(1);
    expect(id3).toBe(2);
  });

  it('never generates 0 when Math.random returns 0', () => {
    jest.spyOn(Math, 'random').mockReturnValue(0);
    const networking = loadAndroidNetworking();

    const id1 = sendTestRequest(networking);
    const id2 = sendTestRequest(networking);

    expect(id1).toBe(1);
    expect(id2).toBe(2);
  });
});
