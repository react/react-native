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

import type {ExceptionData} from '../../../../Libraries/Core/NativeExceptionsManager';

import ExceptionsManager from '../../../../Libraries/Core/ExceptionsManager';
import * as Fantom from '@react-native/fantom';
import * as React from 'react';

it('still reports an uncaught warning-type error as fatal if the decorator fails', () => {
  const error = new Error('uncaught warning-type error');
  Object.defineProperty(error, 'type', {value: 'warn'});
  const decorate = jest.fn(() => {
    throw new Error('decorator failed');
  });
  function BrokenComponent(): null {
    throw error;
  }
  ExceptionsManager.unstable_setExceptionDecorator(decorate);
  try {
    const root = Fantom.createRoot();
    const reports = Fantom.captureNativeErrors(() => {
      Fantom.runTask(() => root.render(<BrokenComponent />));
    });
    expect(decorate).toHaveBeenCalledTimes(1);
    expect(reports).toHaveLength(1);
    expect(reports[0].message).toContain(error.message);
    expect(reports[0].isFatal).toBe(true);
  } finally {
    ExceptionsManager.unstable_setExceptionDecorator(null);
  }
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

function captureConsoleError(callback: () => void): Array<Array<unknown>> {
  const original = console.error;
  const forward = console.error.bind(console);
  const print = jest.fn((...args: Array<unknown>) => forward(...args));
  Object.defineProperty(console, 'error', {value: print});
  try {
    callback();
    return print.mock.calls;
  } finally {
    Object.defineProperty(console, 'error', {value: original});
  }
}

it('prints the original console arguments and reports a formatted diagnostic', () => {
  const args = ['details', 42, true, Symbol('value'), {x: undefined, y: null}];
  const printCalls = captureConsoleError(() => {
    const reports = Fantom.captureNativeErrors(() => {
      Fantom.runTask(() => console.error(...args));
    });
    expect(reports).toHaveLength(1);
    expect(reports[0].isFatal).toBe(false);
    expect(reports[0].message).toContain('details 42 true');
    expect(reports[0].message).toContain('{"y":null}');
    expect(reports[0].stackFrameCount).toBeGreaterThan(0);
  });
  expect(printCalls).toEqual([args]);
});

it('prints warning diagnostics without reporting them as native exceptions', () => {
  const warning = new Error('warning-type diagnostic');
  Object.defineProperty(warning, 'type', {value: 'warn'});
  const circular = {
    toString: () => 'Warning: circular diagnostic',
    self: null as unknown,
  };
  circular.self = circular;
  const printCalls = captureConsoleError(() => {
    const reports = Fantom.captureNativeErrors(() => {
      Fantom.runTask(() => {
        console.error('Warning: diagnostic', 42);
        console.error(warning);
        console.error(circular);
      });
    });
    expect(reports).toEqual([]);
  });
  expect(printCalls).toEqual([
    ['Warning: diagnostic', 42],
    [warning],
    [circular],
  ]);
});

it('does not drop frames from a console error with framesToPop metadata', () => {
  const reports = Fantom.captureNativeErrors(() => {
    Fantom.runTask(() => {
      for (const framesToPop of [0, 1]) {
        const error = new Error('console diagnostic');
        Object.defineProperty(error, 'framesToPop', {value: framesToPop});
        console.error(error);
      }
    });
  });
  expect(reports).toHaveLength(2);
  expect(reports[0].stackFrameCount).toBeGreaterThan(0);
  expect(reports[1].stackFrameCount).toBe(reports[0].stackFrameCount);
});

it('decorates console reports with app metadata and stops decorating when reset', () => {
  const error = new Error('console diagnostic');
  Object.defineProperty(error, ExceptionsManager.decoratedExtraDataKey, {
    value: {reporter: 'app'},
  });
  const decorate = jest.fn((data: ExceptionData): ExceptionData => ({
    ...data,
    message: `Decorated: ${data.message}`,
  }));
  const reports = Fantom.captureNativeErrors(() => {
    Fantom.runTask(() => {
      ExceptionsManager.unstable_setExceptionDecorator(decorate);
      try {
        console.error(error);
      } finally {
        ExceptionsManager.unstable_setExceptionDecorator(null);
      }
      console.error(error);
    });
  });
  expect(decorate).toHaveBeenCalledTimes(1);
  expect(decorate.mock.calls[0][0].extraData?.reporter).toBe('app');
  expect(reports.map(({message, isFatal}) => ({message, isFatal}))).toEqual([
    {message: 'Decorated: Error: console diagnostic', isFatal: false},
    {message: 'Error: console diagnostic', isFatal: false},
  ]);
});

it('does not re-enter a decorator that logs to the console', () => {
  const error = new Error('outer diagnostic');
  const decorate = jest.fn((data: ExceptionData): ExceptionData => {
    console.error('diagnostic from decorator');
    return {...data, message: `Decorated: ${data.message}`};
  });
  ExceptionsManager.unstable_setExceptionDecorator(decorate);
  try {
    const printCalls = captureConsoleError(() => {
      const reports = Fantom.captureNativeErrors(() => {
        Fantom.runTask(() => console.error(error));
      });
      expect(reports.map(({message, isFatal}) => ({message, isFatal}))).toEqual(
        [
          {message: 'console.error: diagnostic from decorator', isFatal: false},
          {message: 'Decorated: Error: outer diagnostic', isFatal: false},
        ],
      );
    });
    expect(decorate).toHaveBeenCalledTimes(1);
    expect(printCalls).toHaveLength(2);
    expect(printCalls).toContainEqual([error]);
    expect(printCalls).toContainEqual(['diagnostic from decorator']);
  } finally {
    ExceptionsManager.unstable_setExceptionDecorator(null);
  }
});

it('keeps reporting the original diagnostic when the decorator throws', () => {
  const error = new Error('console diagnostic');
  const decorate = jest.fn(() => {
    throw new Error('decorator failed');
  });
  ExceptionsManager.unstable_setExceptionDecorator(decorate);
  try {
    const reports = Fantom.captureNativeErrors(() => {
      Fantom.runTask(() => console.error(error));
    });
    expect(decorate).toHaveBeenCalledTimes(1);
    expect(reports.map(({message, isFatal}) => ({message, isFatal}))).toEqual([
      {message: 'Error: console diagnostic', isFatal: false},
    ]);
  } finally {
    ExceptionsManager.unstable_setExceptionDecorator(null);
  }
});

for (const {value, message, hasComponentStack} of [
  {value: 'thrown text', message: 'thrown text', hasComponentStack: true},
  {value: null, message: 'Unspecified error', hasComponentStack: true},
  {
    value: Object.freeze(new Error('frozen render error')),
    message: 'Error: frozen render error',
    hasComponentStack: false,
  },
]) {
  it(`reports a caught render error as nonfatal: ${message}`, () => {
    function BrokenComponent(): null {
      throw value;
    }
    class ErrorBoundary extends React.Component<
      {children: React.Node},
      {failed: boolean},
    > {
      state: {failed: boolean} = {failed: false};

      static getDerivedStateFromError(): {failed: boolean} {
        return {failed: true};
      }

      render(): React.Node {
        return this.state.failed ? null : this.props.children;
      }
    }
    const root = Fantom.createRoot();
    const printCalls = captureConsoleError(() => {
      const reports = Fantom.captureNativeErrors(() => {
        Fantom.runTask(() => {
          root.render(
            <ErrorBoundary>
              <BrokenComponent />
            </ErrorBoundary>,
          );
        });
      });
      expect(reports).toHaveLength(1);
      expect(reports[0].message).toContain(message);
      expect(reports[0].message.includes('This error is located at:')).toBe(
        hasComponentStack,
      );
      expect(reports[0].isFatal).toBe(false);
      expect(reports[0].stackFrameCount).toBeGreaterThan(0);
    });
    expect(printCalls).toHaveLength(1);
    expect(String(printCalls[0][0])).toContain(message);
  });
}
