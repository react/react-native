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

it('continues the microtask checkpoint after an uncaught task error with default handling', () => {
  const error = new Error('uncaught task error');
  const microtask = jest.fn();
  const previousHandler = ErrorUtils.getGlobalHandler();
  ErrorUtils.setGlobalHandler(rnErrorHandler);
  try {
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
  } finally {
    ErrorUtils.setGlobalHandler(previousHandler);
  }
});

it('forwards console output without reporting to native when the app opts out', () => {
  const error = new Error('console output only');
  const originalConsoleError = console.error;
  const forward: (...args: Array<unknown>) => void =
    console.error.bind(console);
  const print = jest.fn((...args: Array<unknown>) => forward(...args));
  // $FlowExpectedError[cannot-write] - Install an app console wrapper.
  console.error = print;
  // $FlowExpectedError[prop-missing] - React Native adds this console option.
  const previous = console.reportErrorsAsExceptions;
  // $FlowExpectedError[prop-missing] - Opt out of native exception reporting.
  console.reportErrorsAsExceptions = false;
  try {
    const reports = Fantom.captureNativeErrors(() => {
      Fantom.runTask(() => console.error(error));
    });

    expect(print.mock.calls).toEqual([[error]]);
    expect(reports).toEqual([]);
  } finally {
    // $FlowExpectedError[cannot-write] - Restore the console method.
    console.error = originalConsoleError;
    // $FlowExpectedError[prop-missing] - Restore the console option.
    console.reportErrorsAsExceptions = previous;
  }
});
