/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @fantom_mode dev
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

for (const source of ['render', 'effect']) {
  it(`does not report an uncaught React ${source} error to native with default handling`, () => {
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

it('does not report an ordinary console error to native with default handling', () => {
  const reports = Fantom.captureNativeErrors(() => {
    Fantom.runTask(() => console.error(new Error('console diagnostic')));
  });

  expect(reports).toEqual([]);
});

describe('uncaught task errors', () => {
  const originalErrorHandler = ErrorUtils.getGlobalHandler();

  afterEach(() => {
    ErrorUtils.setGlobalHandler(originalErrorHandler);
  });

  it('continues the microtask checkpoint after an uncaught task error with default handling', () => {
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

describe('console reporting opt-out', () => {
  const originalConsoleError = console.error;
  const testConsole: interface {reportErrorsAsExceptions?: boolean} = console;
  const originalReportErrorsAsExceptions = Object.getOwnPropertyDescriptor(
    testConsole,
    'reportErrorsAsExceptions',
  );

  afterEach(() => {
    Object.defineProperty(console, 'error', {value: originalConsoleError});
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

  it('forwards console output without reporting to native when the app opts out', () => {
    const error = new Error('console output only');
    const forward: (...args: Array<unknown>) => void =
      console.error.bind(console);
    const print = jest.fn((...args: Array<unknown>) => forward(...args));
    Object.defineProperty(console, 'error', {value: print});
    testConsole.reportErrorsAsExceptions = false;

    const reports = Fantom.captureNativeErrors(() => {
      Fantom.runTask(() => console.error(error));
    });

    expect(print.mock.calls).toEqual([[error]]);
    expect(reports).toEqual([]);
  });
});
