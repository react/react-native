/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @fantom_mode opt
 * @flow strict-local
 * @format
 */

import '@react-native/fantom/src/setUpDefaultReactNativeEnvironment';

import * as Fantom from '@react-native/fantom';
import * as React from 'react';

it('reports an uncaught React render error as fatal with default handling', () => {
  const error = new Error('render error');
  function BrokenComponent(): null {
    throw error;
  }
  const root = Fantom.createRoot();

  const reports = Fantom.captureNativeErrors(() => {
    Fantom.runTask(() => root.render(<BrokenComponent />));
  });

  expect(reports).toHaveLength(1);
  expect(reports[0].message).toContain(error.message);
  expect(reports[0].isFatal).toBe(true);
});

it('reports an ordinary console error as nonfatal with default handling', () => {
  const reports = Fantom.captureNativeErrors(() => {
    Fantom.runTask(() => console.error(new Error('console diagnostic')));
  });

  expect(reports.map(({message, isFatal}) => ({message, isFatal}))).toEqual([
    {message: 'Error: console diagnostic', isFatal: false},
  ]);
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
