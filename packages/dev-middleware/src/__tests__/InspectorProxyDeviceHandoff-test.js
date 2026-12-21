/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @format
 */

import type {
  GetPagesResponse,
  JsonPagesListResponse,
} from '../inspector-proxy/types';

import {WS_CLOSE_REASON} from '../inspector-proxy/Device';
import {fetchJson} from './FetchUtils';
import {createDebuggerMock} from './InspectorDebuggerUtils';
import {DeviceMock, createDeviceMock} from './InspectorDeviceUtils';
import {sendFromDebuggerToTarget} from './InspectorProtocolUtils';
import {withAbortSignalForEachTest} from './ResourceUtils';
import {withServerForEachTest} from './ServerUtils';
import until from 'wait-for-expect';

// WebSocket is unreliable when using fake timers.
jest.useRealTimers();

jest.setTimeout(10000);

const PAGE_DEFAULTS = {
  app: 'bar-app',
  id: 'page1',
  title: 'bar-title',
  description: 'bar-description',
};

// Must match PAGES_POLLING_INTERVAL in `Device.js`.
const PAGES_POLLING_INTERVAL_MS = 1000;

describe('inspector-proxy device socket handoff', () => {
  const serverRef = withServerForEachTest({
    logger: undefined,
  });
  const autoCleanup = withAbortSignalForEachTest();
  afterEach(() => {
    jest.clearAllMocks();
  });

  test('device ID collision with no debugger connected', async () => {
    let device1, device2;
    try {
      ({device: device1} = await connectDevice(
        '/inspector/device?device=device&name=foo&app=bar',
        [
          {
            ...PAGE_DEFAULTS,
            description: 'bar-description',
          },
        ],
      ));

      ({device: device2} = await connectDevice(
        '/inspector/device?device=device&name=foo&app=bar',
        [
          {
            ...PAGE_DEFAULTS,
            description: 'bar-description-updated',
          },
        ],
      ));

      // There's no debugger-->page connection to disconnect.
      expect(device1.disconnect).not.toBeCalled();

      // NOTE: It seems arbitrary that we don't close device1's socket here,
      // but that is the current behavior.
      expect(device1.socket.readyState).toBe(/* OPEN */ 1);
    } finally {
      device1?.close();
      device2?.close();
    }
  });

  test('device ID collision with a debugger connected', async () => {
    let device1, device2, debugger_, webSocketDebuggerUrl;
    try {
      ({
        device: device1,
        pageList: [{webSocketDebuggerUrl}],
      } = await connectDevice(
        '/inspector/device?device=device&name=foo&app=bar',
        [
          {
            ...PAGE_DEFAULTS,
            description: 'bar-description',
          },
        ],
      ));

      debugger_ = await createDebuggerMock(
        webSocketDebuggerUrl,
        autoCleanup.signal,
      );

      ({device: device2} = await connectDevice(
        '/inspector/device?device=device&name=foo&app=bar',
        [
          {
            ...PAGE_DEFAULTS,
            description: 'bar-description-updated',
          },
        ],
      ));

      // Even having handed off the debugger connection to device2, we don't
      // send a `disconnect` event for it to device1. We may want to change
      // this behavior in the future.
      expect(device1.disconnect).not.toBeCalled();

      expect([
        // CLOSING
        3,
        // CLOSED
        4,
      ]).toContain(device1.socket.readyState);

      // We can successfully send a message from the debugger to device2, even
      // though the initial debugger connection was to device1.
      device1.wrappedEventParsed.mockClear();
      const receivedByDevice2 = await sendFromDebuggerToTarget(
        debugger_,
        device2,
        'page1',
        {
          method: 'Console.enable',
          id: 0,
        },
      );
      expect(receivedByDevice2).toEqual({
        method: 'Console.enable',
        id: 0,
      });
      expect(device1.wrappedEventParsed).not.toBeCalled();
    } finally {
      device1?.close();
      device2?.close();
      debugger_?.close();
    }
  });

  test('device ID collision with multiple debuggers connected restores all connections', async () => {
    let device1, device2, debugger1, debugger2, webSocketDebuggerUrl;
    try {
      ({
        device: device1,
        pageList: [{webSocketDebuggerUrl}],
      } = await connectDevice(
        '/inspector/device?device=device&name=foo&app=bar',
        [
          {
            ...PAGE_DEFAULTS,
            description: 'bar-description',
          },
        ],
      ));

      // Connect two debuggers to the same page
      debugger1 = await createDebuggerMock(
        webSocketDebuggerUrl,
        autoCleanup.signal,
      );
      await until(() => expect(device1.connect).toBeCalledTimes(1));

      debugger2 = await createDebuggerMock(
        webSocketDebuggerUrl,
        autoCleanup.signal,
      );
      await until(() => expect(device1.connect).toBeCalledTimes(2));

      // Both debuggers should be open
      expect(debugger1.socket.readyState).toBe(1); // OPEN
      expect(debugger2.socket.readyState).toBe(1); // OPEN

      // Now simulate device ID collision (device reconnects with same ID)
      ({device: device2} = await connectDevice(
        '/inspector/device?device=device&name=foo&app=bar',
        [
          {
            ...PAGE_DEFAULTS,
            description: 'bar-description-updated',
          },
        ],
      ));

      // Device1 socket should be closed
      expect([3, 4]).toContain(device1.socket.readyState);

      // Both debugger sockets should still be open (handed off to device2)
      expect(debugger1.socket.readyState).toBe(1); // OPEN
      expect(debugger2.socket.readyState).toBe(1); // OPEN

      // Device2 should have received connect events for both debuggers
      await until(() => expect(device2.connect).toBeCalledTimes(2));

      // Both debuggers should be able to send messages to device2
      device1.wrappedEventParsed.mockClear();

      const receivedByDevice2FromDebugger1 = await sendFromDebuggerToTarget(
        debugger1,
        device2,
        'page1',
        {
          method: 'Runtime.enable',
          id: 1,
        },
      );
      expect(receivedByDevice2FromDebugger1).toEqual({
        method: 'Runtime.enable',
        id: 1,
      });

      const receivedByDevice2FromDebugger2 = await sendFromDebuggerToTarget(
        debugger2,
        device2,
        'page1',
        {
          method: 'Debugger.enable',
          id: 2,
        },
      );
      expect(receivedByDevice2FromDebugger2).toEqual({
        method: 'Debugger.enable',
        id: 2,
      });

      // Messages should not have been received by device1
      expect(device1.wrappedEventParsed).not.toBeCalled();

      // Verify the two messages to device2 have different session IDs
      const wrappedCalls = device2.wrappedEventParsed.mock.calls;
      expect(wrappedCalls).toHaveLength(2);
      expect(wrappedCalls[0][0].sessionId).not.toEqual(
        wrappedCalls[1][0].sessionId,
      );
    } finally {
      device1?.close();
      device2?.close();
      debugger1?.close();
      debugger2?.close();
    }
  });

  test('device ID collision clears the previous pages polling interval', async () => {
    const setIntervalSpy = jest.spyOn(globalThis, 'setInterval');
    const clearIntervalSpy = jest.spyOn(globalThis, 'clearInterval');
    let device1, device2;
    try {
      ({device: device1} = await connectDevice(
        '/inspector/device?device=device&name=foo&app=bar',
        [
          {
            ...PAGE_DEFAULTS,
            description: 'bar-description',
          },
        ],
      ));

      const pollingIntervals = setIntervalSpy.mock.calls.flatMap(
        (call, index) =>
          call[1] === PAGES_POLLING_INTERVAL_MS
            ? [setIntervalSpy.mock.results[index].value]
            : [],
      );
      expect(pollingIntervals).toHaveLength(1);

      ({device: device2} = await connectDevice(
        '/inspector/device?device=device&name=foo&app=bar',
        [
          {
            ...PAGE_DEFAULTS,
            description: 'bar-description-updated',
          },
        ],
      ));

      for (const intervalId of pollingIntervals) {
        expect(clearIntervalSpy).toBeCalledWith(intervalId);
      }
    } finally {
      device1?.close();
      device2?.close();
      setIntervalSpy.mockRestore();
      clearIntervalSpy.mockRestore();
    }
  });

  test("debugger handed off to a device that rejects the page with 'nativePageReloads' is disconnected", async () => {
    let device1, device2, debugger_, webSocketDebuggerUrl;
    try {
      ({
        device: device1,
        pageList: [{webSocketDebuggerUrl}],
      } = await connectDevice(
        '/inspector/device?device=device&name=foo&app=bar',
        [
          {
            ...PAGE_DEFAULTS,
            capabilities: {
              nativePageReloads: true,
            },
          },
        ],
      ));

      const connectedDebugger = await createDebuggerMock(
        webSocketDebuggerUrl,
        autoCleanup.signal,
      );
      debugger_ = connectedDebugger;
      await until(() => expect(device1.connect).toBeCalled());
      const debuggerClosed = new Promise<{code: number, reason: string}>(
        resolve =>
          connectedDebugger.socket.once(
            'close',
            (code: number, reason: Buffer) =>
              resolve({code, reason: reason.toString()}),
          ),
      );

      // The reconnecting device no longer has page1, so it rejects the
      // handed-off session.
      const rejectingDevice = new DeviceMock(
        serverRef.serverBaseWsUrl +
          '/inspector/device?device=device&name=foo&app=bar',
        autoCleanup.signal,
      );
      device2 = rejectingDevice;
      rejectingDevice.connect.mockImplementation(({payload}) =>
        rejectingDevice.send({event: 'disconnect', payload}),
      );
      await rejectingDevice.ready();

      await until(() => expect(rejectingDevice.connect).toBeCalled());
      expect(await debuggerClosed).toEqual({
        code: 1000,
        reason: WS_CLOSE_REASON.PAGE_REMOVED,
      });
    } finally {
      device1?.close();
      device2?.close();
      debugger_?.close();
    }
  });

  test.each([
    ['app', 'name'],
    ['name', 'app'],
  ])(
    'device ID collision with no debugger connected, same %s and differing %s',
    async (sameParam, differingParam) => {
      let device1, device2, debugger_, webSocketDebuggerUrl;
      try {
        ({device: device1} = await connectDevice(
          `/inspector/device?device=device&${sameParam}=foo&${differingParam}=bar`,
          [
            {
              ...PAGE_DEFAULTS,
              description: 'bar-description',
            },
          ],
        ));

        ({
          device: device2,
          pageList: [{webSocketDebuggerUrl}],
        } = await connectDevice(
          `/inspector/device?device=device&${sameParam}=foo&${differingParam}=BAZ`,
          [
            {
              ...PAGE_DEFAULTS,
              description: 'bar-description-updated',
            },
          ],
        ));

        expect([
          // CLOSING
          3,
          // CLOSED
          4,
        ]).toContain(device1.socket.readyState);

        // Terminated debugger connections must not be handed off to device2.
        expect(device2.connect).not.toBeCalled();

        debugger_ = await createDebuggerMock(
          webSocketDebuggerUrl,
          autoCleanup.signal,
        );

        device1.wrappedEventParsed.mockClear();
        const receivedByDevice2 = await sendFromDebuggerToTarget(
          debugger_,
          device2,
          'page1',
          {
            method: 'Console.enable',
            id: 0,
          },
        );
        expect(receivedByDevice2).toEqual({
          method: 'Console.enable',
          id: 0,
        });
        expect(device1.wrappedEventParsed).not.toBeCalled();
      } finally {
        device1?.close();
        device2?.close();
        debugger_?.close();
      }
    },
  );

  test.each([
    ['app', 'name'],
    ['name', 'app'],
  ])(
    'device ID collision with a debugger connected, same %s and differing %s',
    async (sameParam, differingParam) => {
      let device1, device2, debugger_, webSocketDebuggerUrl;
      try {
        ({
          device: device1,
          pageList: [{webSocketDebuggerUrl}],
        } = await connectDevice(
          `/inspector/device?device=device&${sameParam}=foo&${differingParam}=bar`,
          [
            {
              ...PAGE_DEFAULTS,
              description: 'bar-description',
            },
          ],
        ));
        debugger_ = await createDebuggerMock(
          webSocketDebuggerUrl,
          autoCleanup.signal,
        );
        ({
          device: device2,
          pageList: [{webSocketDebuggerUrl}],
        } = await connectDevice(
          `/inspector/device?device=device&${sameParam}=foo&${differingParam}=BAZ`,
          [
            {
              ...PAGE_DEFAULTS,
              description: 'bar-description-updated',
            },
          ],
        ));

        expect([
          // CLOSING
          3,
          // CLOSED
          4,
        ]).toContain(debugger_.socket.readyState);

        // NOTE: It seems arbitrary that we don't send a `disconnect` message to
        // device1.
        expect(device1.disconnect).not.toBeCalled();

        expect([
          // CLOSING
          3,
          // CLOSED
          4,
        ]).toContain(device1.socket.readyState);

        // Terminated debugger connections must not be handed off to device2.
        expect(device2.connect).not.toBeCalled();

        debugger_ = await createDebuggerMock(
          webSocketDebuggerUrl,
          autoCleanup.signal,
        );
        device1.wrappedEventParsed.mockClear();
        const receivedByDevice2 = await sendFromDebuggerToTarget(
          debugger_,
          device2,
          'page1',
          {
            method: 'Console.enable',
            id: 0,
          },
        );
        expect(receivedByDevice2).toEqual({
          method: 'Console.enable',
          id: 0,
        });
        expect(device1.wrappedEventParsed).not.toBeCalled();
      } finally {
        device1?.close();
        device2?.close();
        debugger_?.close();
      }
    },
  );

  // Helper function to create a DeviceMock and wait for its pages to be
  // reported by /json.
  async function connectDevice(
    wsUrlPath: string,
    pageListSpec: GetPagesResponse['payload'],
  ): Promise<{
    device: DeviceMock,
    pageList: JsonPagesListResponse,
  }> {
    let device;
    try {
      device = await createDeviceMock(
        serverRef.serverBaseWsUrl + wsUrlPath,
        autoCleanup.signal,
      );
      device.getPages.mockImplementation(() => pageListSpec);
      let pageList: JsonPagesListResponse = [];
      await until(async () => {
        pageList = (await fetchJson(
          `${serverRef.serverBaseUrl}/json`,
          // $FlowFixMe[unclear-type]
        )) as any;
        expect(pageList).toEqual(
          expect.arrayContaining(
            pageListSpec.map(pageSpec =>
              expect.objectContaining({
                description: pageSpec.description ?? pageSpec.app,
                id: expect.stringContaining(pageSpec.id),
                title: pageSpec.title,
              }),
            ),
          ),
        );
      });
      return {
        device,
        pageList,
      };
    } catch (e) {
      device?.close();
      throw e;
    }
  }
});
