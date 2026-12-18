/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @fantom_mode dev
 * @fantom_hermes_variant hermes
 * @flow strict-local
 * @format
 */

import '@react-native/fantom/src/setUpDefaultReactNativeEnvironment';

import * as React from 'react';

const ErrorUtils = global.ErrorUtils;
const {rnErrorHandler, Fantom} = (() => {
  // Save RN's handler before Fantom installs its legacy error interceptor.
  const handler = ErrorUtils.getGlobalHandler();
  return {rnErrorHandler: handler, Fantom: require('@react-native/fantom')};
})();

describe('Promise rejection diagnostics', () => {
  const originalError = console.error;
  const originalWarn = console.warn;
  let timers: ?ReturnType<typeof Fantom.installTimerMock>;
  let print: JestMockFn<Array<unknown>, void>;
  let warn: JestMockFn<Array<unknown>, void>;

  beforeEach(() => {
    timers = Fantom.installTimerMock();
    print = jest.fn((..._args: Array<unknown>) => {});
    warn = jest.fn((..._args: Array<unknown>) => {});
    Object.defineProperty(console, 'error', {value: print});
    Object.defineProperty(console, 'warn', {value: warn});
  });

  afterEach(() => {
    Object.defineProperty(console, 'error', {value: originalError});
    Object.defineProperty(console, 'warn', {value: originalWarn});
    const mock = timers;
    timers = null;
    mock?.uninstall();
  });

  it('uses the existing grace periods and warns only for rejections handled after reporting', () => {
    const quick = Promise.reject(new TypeError('quick diagnostic'));
    const slow = Promise.reject(new Error('slow diagnostic'));
    timers?.advanceTimersByTime(99);
    expect(print).not.toHaveBeenCalled();
    timers?.advanceTimersByTime(1);
    expect(print).toHaveBeenCalledTimes(1);
    void quick.catch(() => {});
    expect(warn).toHaveBeenCalledTimes(1);
    timers?.advanceTimersByTime(1899);
    expect(print).toHaveBeenCalledTimes(1);
    timers?.advanceTimersByTime(1);
    expect(print).toHaveBeenCalledTimes(2);
    void slow.catch(() => {});
    expect(warn).toHaveBeenCalledTimes(2);
  });

  it('does not print or warn if a handler is attached before the grace period expires', () => {
    const promise = Promise.reject(new TypeError('handled early'));
    timers?.advanceTimersByTime(99);
    void promise.catch(() => {});
    timers?.runAllTimers();
    expect(print).not.toHaveBeenCalled();
    expect(warn).not.toHaveBeenCalled();
  });
});

describe('React errors', () => {
  describe('with default handling', () => {
    for (const source of ['render', 'effect']) {
      it(`does not report an uncaught ${source} error to native`, () => {
        const error = new Error(`${source} error`);
        function BrokenComponent(): null {
          React.useEffect(() => {
            if (source === 'effect') {
              throw error;
            }
          }, []);
          if (source === 'render') {
            throw error;
          }
          return null;
        }
        const root = Fantom.createRoot();

        const reports = Fantom.captureNativeErrors(() => {
          Fantom.runTask(() => root.render(<BrokenComponent />));
        });

        expect(reports).toEqual([]);
      });
    }
  });
});

describe('console.error', () => {
  it('does not report an ordinary error to native by default', () => {
    const reports = Fantom.captureNativeErrors(() => {
      Fantom.runTask(() => console.error(new Error('console diagnostic')));
    });

    expect(reports).toEqual([]);
  });

  describe('when native reporting is disabled', () => {
    const testConsole: interface {reportErrorsAsExceptions?: boolean} = console;
    const originalReportErrorsAsExceptions = Object.getOwnPropertyDescriptor(
      testConsole,
      'reportErrorsAsExceptions',
    );

    afterEach(() => {
      jest.restoreAllMocks();
      if (originalReportErrorsAsExceptions == null) {
        delete testConsole.reportErrorsAsExceptions;
      } else {
        Object.defineProperty(
          testConsole,
          'reportErrorsAsExceptions',
          originalReportErrorsAsExceptions,
        );
      }
    });

    it('forwards output without reporting to native', () => {
      const error = new Error('console output only');
      const print = jest.spyOn(console, 'error');
      testConsole.reportErrorsAsExceptions = false;

      const reports = Fantom.captureNativeErrors(() => {
        Fantom.runTask(() => console.error(error));
      });

      expect(print.mock.calls).toEqual([[error]]);
      expect(reports).toEqual([]);
    });
  });
});

describe('ErrorUtils.setGlobalHandler', () => {
  const originalErrorHandler = ErrorUtils.getGlobalHandler();

  afterEach(() => {
    ErrorUtils.setGlobalHandler(originalErrorHandler);
  });

  it('continues the microtask checkpoint after an uncaught task error', () => {
    const error = new Error('uncaught task error');
    const microtask = jest.fn();
    ErrorUtils.setGlobalHandler(rnErrorHandler);
    const reports = Fantom.captureNativeErrors(() => {
      try {
        Fantom.runTask(() => {
          queueMicrotask(microtask);
          throw error;
        });
      } catch (reported: unknown) {
        // Fantom can rethrow the original error after the checkpoint finishes.
        expect(reported).toBe(error);
      }
    });

    expect(reports).toEqual([]);
    expect(microtask).toHaveBeenCalledTimes(1);
  });
});
