/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @format
 */

import {withFetchSelfSignedCertsForAllTests} from './FetchUtils';
import {
  createAndConnectTarget,
  sendFromDebuggerToTarget,
  sendFromTargetToDebugger,
} from './InspectorProtocolUtils';
import {withAbortSignalForEachTest} from './ResourceUtils';
import {
  serveStaticJson,
  serveStaticText,
  withServerForEachTest,
} from './ServerUtils';
import {createHash} from 'node:crypto';
import until from 'wait-for-expect';

// WebSocket is unreliable when using fake timers.
jest.useRealTimers();

jest.setTimeout(10000);

const fetchSpy: JestMockFn<
  Parameters<typeof fetch>,
  ReturnType<typeof fetch>,
> = jest.spyOn(globalThis, 'fetch');

describe.each(['HTTP', 'HTTPS'])(
  'inspector proxy CDP rewriting hacks over %s',
  protocol => {
    // Inspector proxy tests are using a self-signed certificate for HTTPS tests.
    if (protocol === 'HTTPS') {
      withFetchSelfSignedCertsForAllTests(fetchSpy);
    }

    const serverRef = withServerForEachTest({
      logger: undefined,
      secure: protocol === 'HTTPS',
    });

    const autoCleanup = withAbortSignalForEachTest();
    afterEach(() => {
      jest.clearAllMocks();
    });

    test('source map fetching in Debugger.scriptParsed', async () => {
      serverRef.app.use(
        '/source-map',
        serveStaticJson({
          version: 3,
          // Mojibake insurance.
          file: '\u2757.js',
        }),
      );
      const {device, debugger_} = await createAndConnectTarget(
        serverRef,
        autoCleanup.signal,
        {
          app: 'bar-app',
          id: 'page1',
          title: 'bar-title',
        },
      );
      try {
        const scriptParsedMessage = await sendFromTargetToDebugger(
          device,
          debugger_,
          'page1',
          {
            method: 'Debugger.scriptParsed',
            params: {
              sourceMapURL: `${serverRef.serverBaseUrl}/source-map`,
            },
          },
        );
        expect(scriptParsedMessage.params.sourceMapURL).toEqual(
          `${serverRef.serverBaseUrl}/source-map`,
        );
      } finally {
        device.close();
        debugger_.close();
      }
    });

    test('discovers the sibling map only for opted-in dev server bundles', async () => {
      const host = '10.0.2.2:8080';
      const origin = `${protocol.toLowerCase()}://${host}`;
      const {device, debugger_} = await createAndConnectTarget(
        serverRef,
        autoCleanup.signal,
        {app: 'bar-app', id: 'page1', title: 'bar-title'},
        {deviceHostHeader: host},
      );
      try {
        const query =
          '?platform=android&unstable_sourceMap=true&revision=abc%2Fdef';
        const path = '/dir.bundle/index.android.bundle';
        const url = origin + path + query;
        const script = await sendFromTargetToDebugger(
          device,
          debugger_,
          'page1',
          {method: 'Debugger.scriptParsed', params: {scriptId: '42', url}},
        );
        expect(script.params).toEqual({
          scriptId: '42',
          url: serverRef.serverBaseUrl + path + query,
          sourceMapURL:
            serverRef.serverBaseUrl + '/dir.bundle/index.android.map' + query,
        });
        debugger_.handle.mockClear();
        const explicit = await sendFromTargetToDebugger(
          device,
          debugger_,
          'page1',
          {
            method: 'Debugger.scriptParsed',
            params: {url, sourceMapURL: origin + '/custom.map'},
          },
        );
        expect(explicit.params.sourceMapURL).toBe(
          serverRef.serverBaseUrl + '/custom.map',
        );
        for (const otherUrl of [
          origin + path,
          origin + path + '?unstable_sourceMap=false',
          origin + '/file.js' + query,
          'https://other.example/index.bundle' + query,
        ]) {
          debugger_.handle.mockClear();
          const other = await sendFromTargetToDebugger(
            device,
            debugger_,
            'page1',
            {method: 'Debugger.scriptParsed', params: {url: otherUrl}},
          );
          expect(other.params).not.toHaveProperty('sourceMapURL');
        }
      } finally {
        device.close();
        debugger_.close();
      }
    });

    test('async source map fetching does not reorder events', async () => {
      serverRef.app.use(
        '/source-map',
        serveStaticJson({
          version: 3,
          // Mojibake insurance.
          file: '\u2757.js',
        }),
      );
      const {device, debugger_} = await createAndConnectTarget(
        serverRef,
        autoCleanup.signal,
        {
          app: 'bar-app',
          id: 'page1',
          title: 'bar-title',
        },
      );
      try {
        await Promise.all([
          sendFromTargetToDebugger(device, debugger_, 'page1', {
            method: 'Debugger.scriptParsed',
            params: {
              sourceMapURL: `${serverRef.serverBaseUrl}/source-map`,
            },
          }),
          sendFromTargetToDebugger(device, debugger_, 'page1', {
            method: 'Debugger.aSubsequentEvent',
          }),
        ]);
        expect(debugger_.handle).toHaveBeenNthCalledWith(1, {
          method: 'Debugger.scriptParsed',
          params: {
            sourceMapURL: `${serverRef.serverBaseUrl}/source-map`,
          },
        });
        expect(debugger_.handle).toHaveBeenNthCalledWith(2, {
          method: 'Debugger.aSubsequentEvent',
        });
      } finally {
        device.close();
        debugger_.close();
      }
    });

    test("does not rewrite urls in Debugger.scriptParsed that don't match the device connection host", async () => {
      serverRef.app.use('/source-map', serveStaticJson({version: 3}));
      const {device, debugger_} = await createAndConnectTarget(
        serverRef,
        autoCleanup.signal,
        {
          app: 'bar-app',
          id: 'page1',
          title: 'bar-title',
        },
        {
          deviceHostHeader: '192.168.0.123:' + serverRef.port,
        },
      );
      try {
        const sourceMapURL = `${protocol.toLowerCase()}://127.0.0.1:${
          serverRef.port
        }/source-map`;
        const scriptParsedMessage = await sendFromTargetToDebugger(
          device,
          debugger_,
          'page1',
          {
            method: 'Debugger.scriptParsed',
            params: {
              sourceMapURL,
            },
          },
        );
        expect(scriptParsedMessage.params.sourceMapURL).toEqual(
          `${protocol.toLowerCase()}://127.0.0.1:${serverRef.port}/source-map`,
        );
      } finally {
        device.close();
        debugger_.close();
      }
    });

    describe.each(['10.0.2.2:8080', '[::1]', 'example.com:2000'])(
      '%s aliasing to and from localhost',
      sourceHost => {
        test('Debugger.scriptParsed - in source map fetching', async () => {
          serverRef.app.use('/source-map', serveStaticJson({version: 3}));
          const {device, debugger_} = await createAndConnectTarget(
            serverRef,
            autoCleanup.signal,
            {
              app: 'bar-app',
              id: 'page1',
              title: 'bar-title',
            },
            {
              deviceHostHeader: sourceHost,
            },
          );
          try {
            const scriptParsedMessage = await sendFromTargetToDebugger(
              device,
              debugger_,
              'page1',
              {
                method: 'Debugger.scriptParsed',
                params: {
                  sourceMapURL: `${protocol.toLowerCase()}://${sourceHost}/source-map`,
                },
              },
            );
            expect(scriptParsedMessage.params.sourceMapURL).toEqual(
              `${serverRef.serverBaseUrl}/source-map`,
            );
          } finally {
            device.close();
            debugger_.close();
          }
        });

        test('Runtime.consoleAPICalled - in location resolutions', async () => {
          const {device, debugger_} = await createAndConnectTarget(
            serverRef,
            autoCleanup.signal,
            {
              app: 'bar-app',
              id: 'page1',
              title: 'bar-title',
            },
            {
              deviceHostHeader: sourceHost,
            },
          );
          try {
            const consoleMessage = await sendFromTargetToDebugger(
              device,
              debugger_,
              'page1',
              {
                method: 'Runtime.consoleAPICalled',
                params: {
                  stackTrace: {
                    callFrames: [
                      {
                        url: `${protocol.toLowerCase()}://${sourceHost}/bundleFile:1:2`,
                        field2: 'aaa',
                      },
                      {
                        url: `${protocol.toLowerCase()}://${sourceHost}/bundleFile:5:4`,
                        field3: 'bbb',
                      },
                    ],
                  },
                },
              },
            );
            expect(consoleMessage.params.stackTrace.callFrames).toEqual([
              {url: `${serverRef.serverBaseUrl}/bundleFile:1:2`, field2: 'aaa'},
              {url: `${serverRef.serverBaseUrl}/bundleFile:5:4`, field3: 'bbb'},
            ]);
          } finally {
            device.close();
            debugger_.close();
          }
        });

        test('in Debugger.setBreakpointByUrl', async () => {
          const {device, debugger_} = await createAndConnectTarget(
            serverRef,
            autoCleanup.signal,
            {
              app: 'bar-app',
              id: 'page1',
              title: 'bar-title',
            },
            {
              debuggerHeaders: {
                Host: 'localhost:' + serverRef.port,
                Origin: 'http://localhost:8081',
              },
              deviceHostHeader: sourceHost,
            },
          );
          try {
            const scriptParsedMessage = await sendFromTargetToDebugger(
              device,
              debugger_,
              'page1',
              {
                method: 'Debugger.scriptParsed',
                params: {
                  url: `${protocol.toLowerCase()}://${sourceHost}/some/file.js`,
                },
              },
            );
            expect(scriptParsedMessage.params.url).toEqual(
              `${protocol.toLowerCase()}://localhost:${
                serverRef.port
              }/some/file.js`,
            );

            const setBreakpointByUrlMessage = await sendFromDebuggerToTarget(
              debugger_,
              device,
              'page1',
              {
                id: 100,
                method: 'Debugger.setBreakpointByUrl',
                params: {
                  lineNumber: 1,
                  url: `${protocol.toLowerCase()}://localhost:${
                    serverRef.port
                  }/some/file.js`,
                },
              },
            );
            expect(setBreakpointByUrlMessage.params.url).toEqual(
              `${protocol.toLowerCase()}://${sourceHost}/some/file.js`,
            );

            const setBreakpointByUrlRegexMessage =
              await sendFromDebuggerToTarget(debugger_, device, 'page1', {
                id: 200,
                method: 'Debugger.setBreakpointByUrl',
                params: {
                  lineNumber: 1,
                  urlRegex: `localhost:${serverRef.port}|example.com:2000`,
                },
              });

            // urlRegex rewriting is restricted to specific Android IPs that
            // are well-known to route to the host. In this case we only
            // replace hostname - longstanding behaviour.
            if (sourceHost === '10.0.2.2:8080') {
              expect(setBreakpointByUrlRegexMessage.params.urlRegex).toEqual(
                `10\\.0\\.2\\.2:${serverRef.port}|example.com:2000`,
              );
            } else {
              // Otherwise expect no change.
              expect(setBreakpointByUrlRegexMessage.params.urlRegex).toEqual(
                `localhost:${serverRef.port}|example.com:2000`,
              );
            }
          } finally {
            device.close();
            debugger_.close();
          }
        });

        describe('Network.loadNetworkResource', () => {
          test('should respond with an error without forwarding to the client', async () => {
            const {device, debugger_} = await createAndConnectTarget(
              serverRef,
              autoCleanup.signal,
              {
                app: 'bar-app',
                id: 'page1',
                title: 'bar-title',
              },
              {
                deviceHostHeader: sourceHost,
              },
            );
            try {
              const response = await debugger_.sendAndGetResponse({
                id: 1,
                method: 'Network.loadNetworkResource',
                params: {
                  url: 'http://example.com',
                },
              });
              expect(response.result).toEqual(
                expect.objectContaining({
                  error: {
                    code: -32601,
                    message:
                      '[inspector-proxy]: Page lacks nativeSourceCodeFetching capability.',
                  },
                }),
              );
            } finally {
              device.close();
              debugger_.close();
            }
          });
        });
      },
    );

    test('rewrites alphanumeric script IDs to file:// URIs', async () => {
      const {device, debugger_} = await createAndConnectTarget(
        serverRef,
        autoCleanup.signal,
        {
          app: 'bar-app',
          id: 'page1',
          title: 'bar-title',
        },
        {
          deviceHostHeader: '127.0.0.1:' + serverRef.port,
        },
      );
      try {
        const scriptParsedMessage = await sendFromTargetToDebugger(
          device,
          debugger_,
          'page1',
          {
            method: 'Debugger.scriptParsed',
            params: {
              url: 'abcde12345',
            },
          },
        );
        expect(scriptParsedMessage.params.url).toBe('file://abcde12345');
      } finally {
        device.close();
        debugger_.close();
      }
    });

    describe('Debugger.getScriptSource', () => {
      test('fetches source from server', async () => {
        serverRef.app.use('/source', serveStaticText('foo'));
        const {device, debugger_} = await createAndConnectTarget(
          serverRef,
          autoCleanup.signal,
          {
            app: 'bar-app',
            id: 'page1',
            title: 'bar-title',
          },
        );
        try {
          await sendFromTargetToDebugger(device, debugger_, 'page1', {
            method: 'Debugger.scriptParsed',
            params: {
              scriptId: 'script1',
              url: `${serverRef.serverBaseUrl}/source`,
              startLine: 0,
              endLine: 0,
              startColumn: 0,
              endColumn: 0,
              hash: createHash('sha256').update('foo').digest('hex'),
            },
          });
          const response = await debugger_.sendAndGetResponse({
            id: 1,
            method: 'Debugger.getScriptSource',
            params: {
              scriptId: 'script1',
            },
          });
          expect(response.result).toEqual(
            expect.objectContaining({scriptSource: 'foo'}),
          );
          // The device does not receive the getScriptSource request, since it
          // is handled by the proxy.
          expect(device.wrappedEventParsed).not.toBeCalledWith({
            pageId: 'page1',
            wrappedEvent: expect.objectContaining({
              method: 'Debugger.getScriptSource',
            }),
          });
        } finally {
          device.close();
          debugger_.close();
        }
      });

      test('forwards to the target for a url the proxy cannot fetch', async () => {
        const {device, debugger_, sessionId} = await createAndConnectTarget(
          serverRef,
          autoCleanup.signal,
          {
            app: 'bar-app',
            id: 'page1',
            title: 'bar-title',
          },
        );

        try {
          await sendFromTargetToDebugger(device, debugger_, 'page1', {
            method: 'Debugger.scriptParsed',
            params: {
              scriptId: 'script1',
              url: '__fixtures__/mock-source-file.txt',
              startLine: 0,
              endLine: 0,
              startColumn: 0,
              endColumn: 0,
              hash: createHash('sha256').update('').digest('hex'),
            },
          });
          const message = {
            id: 1,
            method: 'Debugger.getScriptSource',
            params: {
              scriptId: 'script1',
            },
          };
          await sendFromDebuggerToTarget(debugger_, device, 'page1', message, {
            sessionId,
          });

          // The proxy only fetches HTTP(S) urls itself, so rather than failing
          // it hands the request to the target.
          expect(device.wrappedEventParsed).toBeCalledWith({
            pageId: 'page1',
            sessionId,
            wrappedEvent: message,
          });
        } finally {
          device.close();
          debugger_.close();
        }
      });

      test('forwards to the target for a script with no url', async () => {
        const {device, debugger_, sessionId} = await createAndConnectTarget(
          serverRef,
          autoCleanup.signal,
          {
            app: 'bar-app',
            id: 'page1',
            title: 'bar-title',
          },
        );

        try {
          // Targets report an empty url for code they compiled from a debugger
          // expression, such as code typed into the DevTools console.
          await sendFromTargetToDebugger(device, debugger_, 'page1', {
            method: 'Debugger.scriptParsed',
            params: {
              scriptId: 'script1',
              url: '',
            },
          });
          const message = {
            id: 1,
            method: 'Debugger.getScriptSource',
            params: {
              scriptId: 'script1',
            },
          };
          await sendFromDebuggerToTarget(debugger_, device, 'page1', message, {
            sessionId,
          });
          expect(device.wrappedEventParsed).toBeCalledWith({
            pageId: 'page1',
            sessionId,
            wrappedEvent: message,
          });

          // The target answers, and the proxy relays that back to the debugger.
          const response = {id: 1, result: {scriptSource: 'debugger;'}};
          device.sendWrappedEvent('page1', response);
          await until(() =>
            expect(debugger_.handle).toBeCalledWith(
              expect.objectContaining(response),
            ),
          );
        } finally {
          device.close();
          debugger_.close();
        }
      });
    });

    describe("disabled when target has 'nativeSourceCodeFetching' capability flag", () => {
      const pageDescription = {
        app: 'bar-app',
        id: 'page1',
        title: 'bar-title',
        capabilities: {
          nativeSourceCodeFetching: true,
        },
      };

      describe('Debugger.scriptParsed', () => {
        test('should forward event directly to client (does not rewrite sourceMapURL host)', async () => {
          const {device, debugger_} = await createAndConnectTarget(
            serverRef,
            autoCleanup.signal,
            pageDescription,
          );
          try {
            const message = {
              method: 'Debugger.scriptParsed',
              params: {
                sourceMapURL: `${protocol.toLowerCase()}://10.0.2.2:${
                  serverRef.port
                }/source-map`,
              },
            };
            await sendFromTargetToDebugger(device, debugger_, 'page1', message);

            expect(debugger_.handle).toBeCalledWith(message);
            debugger_.handle.mockClear();
            const bundle = {
              method: 'Debugger.scriptParsed',
              params: {
                url:
                  serverRef.serverBaseUrl +
                  '/index.bundle?unstable_sourceMap=true',
              },
            };
            await sendFromTargetToDebugger(device, debugger_, 'page1', bundle);
            expect(debugger_.handle).toBeCalledWith(bundle);
          } finally {
            device.close();
            debugger_.close();
          }
        });
      });

      describe('Debugger.getScriptSource', () => {
        test('should forward request directly to device (does not read source from disk in proxy)', async () => {
          const {device, debugger_, sessionId} = await createAndConnectTarget(
            serverRef,
            autoCleanup.signal,
            pageDescription,
          );
          try {
            const message = {
              id: 1,
              method: 'Debugger.getScriptSource',
              params: {
                scriptId: 'script1',
              },
            };
            await sendFromDebuggerToTarget(
              debugger_,
              device,
              'page1',
              message,
              {sessionId},
            );

            expect(device.wrappedEventParsed).toBeCalledWith({
              pageId: 'page1',
              sessionId,
              wrappedEvent: message,
            });
          } finally {
            device.close();
            debugger_.close();
          }
        });
      });

      describe('Network.loadNetworkResource', () => {
        test('should forward event directly to client (does not rewrite url host)', async () => {
          const {device, debugger_, sessionId} = await createAndConnectTarget(
            serverRef,
            autoCleanup.signal,
            pageDescription,
          );
          try {
            const message = {
              id: 1,
              method: 'Network.loadNetworkResource',
              params: {
                url: `${protocol.toLowerCase()}://10.0.2.2:${serverRef.port}`,
              },
            };
            await sendFromDebuggerToTarget(
              debugger_,
              device,
              'page1',
              message,
              {sessionId},
            );
            expect(device.wrappedEventParsed).toBeCalledWith(
              expect.objectContaining({
                pageId: 'page1',
                wrappedEvent: message,
              }),
            );
          } finally {
            device.close();
            debugger_.close();
          }
        });
      });
    });
  },
);
