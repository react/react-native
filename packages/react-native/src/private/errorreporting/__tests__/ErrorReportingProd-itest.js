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

const originalConsoleError = console.error;

function restoreConsoleError(): void {
  Object.defineProperty(console, 'error', {value: originalConsoleError});
}

function mockConsoleError(): JestMockFn<Array<unknown>, void> {
  const forward: (...args: Array<unknown>) => void =
    console.error.bind(console);
  const print = jest.fn((...args: Array<unknown>) => forward(...args));
  Object.defineProperty(console, 'error', {value: print});
  return print;
}

describe('console.error', () => {
  describe('with default handling', () => {
    it('reports an ordinary error as nonfatal', () => {
      const reports = Fantom.captureNativeErrors(() => {
        Fantom.runTask(() => console.error(new Error('console diagnostic')));
      });

      expect(reports.map(({message, isFatal}) => ({message, isFatal}))).toEqual(
        [{message: 'Error: console diagnostic', isFatal: false}],
      );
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
  });

  describe('when capturing console output', () => {
    afterEach(restoreConsoleError);

    describe('when native reporting is disabled', () => {
      const testConsole: interface {reportErrorsAsExceptions?: boolean} =
        console;
      const originalReportErrorsAsExceptions = Object.getOwnPropertyDescriptor(
        testConsole,
        'reportErrorsAsExceptions',
      );

      afterEach(() => {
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
        const print = mockConsoleError();
        testConsole.reportErrorsAsExceptions = false;

        const reports = Fantom.captureNativeErrors(() => {
          Fantom.runTask(() => console.error(error));
        });

        expect(print.mock.calls).toEqual([[error]]);
        expect(reports).toEqual([]);
      });
    });

    it('prints the original console arguments and reports a formatted diagnostic', () => {
      const args = [
        'details',
        42,
        true,
        Symbol('value'),
        {x: undefined, y: null},
      ];
      const print = mockConsoleError();
      const reports = Fantom.captureNativeErrors(() => {
        Fantom.runTask(() => console.error(...args));
      });
      expect(reports).toHaveLength(1);
      expect(reports[0].isFatal).toBe(false);
      expect(reports[0].message).toContain('details 42 true');
      expect(reports[0].message).toContain('{"y":null}');
      expect(reports[0].stackFrameCount).toBeGreaterThan(0);
      expect(print.mock.calls).toEqual([args]);
    });

    it('prints warning diagnostics without reporting them as native exceptions', () => {
      const warning = new Error('warning-type diagnostic');
      Object.defineProperty(warning, 'type', {value: 'warn'});
      const circular = {
        toString: () => 'Warning: circular diagnostic',
        self: null as unknown,
      };
      circular.self = circular;
      const print = mockConsoleError();
      const reports = Fantom.captureNativeErrors(() => {
        Fantom.runTask(() => {
          console.error('Warning: diagnostic', 42);
          console.error(warning);
          console.error(circular);
        });
      });
      expect(reports).toEqual([]);
      expect(print.mock.calls).toEqual([
        ['Warning: diagnostic', 42],
        [warning],
        [circular],
      ]);
    });
  });
});

describe('ExceptionsManager.unstable_setExceptionDecorator', () => {
  afterEach(() => {
    ExceptionsManager.unstable_setExceptionDecorator(null);
  });

  describe('when the decorator throws', () => {
    it('still reports the original diagnostic', () => {
      const error = new Error('console diagnostic');
      const decorate = jest.fn(() => {
        throw new Error('decorator failed');
      });
      ExceptionsManager.unstable_setExceptionDecorator(decorate);
      const reports = Fantom.captureNativeErrors(() => {
        Fantom.runTask(() => console.error(error));
      });
      expect(decorate).toHaveBeenCalledTimes(1);
      expect(reports.map(({message, isFatal}) => ({message, isFatal}))).toEqual(
        [{message: 'Error: console diagnostic', isFatal: false}],
      );
    });

    it('still reports an uncaught warning-type error as fatal', () => {
      const error = new Error('uncaught warning-type error');
      Object.defineProperty(error, 'type', {value: 'warn'});
      const decorate = jest.fn(() => {
        throw new Error('decorator failed');
      });
      function BrokenComponent(): null {
        throw error;
      }
      ExceptionsManager.unstable_setExceptionDecorator(decorate);
      const root = Fantom.createRoot();
      const reports = Fantom.captureNativeErrors(() => {
        Fantom.runTask(() => root.render(<BrokenComponent />));
      });
      expect(decorate).toHaveBeenCalledTimes(1);
      expect(reports).toHaveLength(1);
      expect(reports[0].message).toContain(error.message);
      expect(reports[0].isFatal).toBe(true);
    });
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
        console.error(error);
        ExceptionsManager.unstable_setExceptionDecorator(null);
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

  describe('when the decorator logs to the console', () => {
    afterEach(restoreConsoleError);

    it('does not re-enter the decorator', () => {
      const error = new Error('outer diagnostic');
      const decorate = jest.fn((data: ExceptionData): ExceptionData => {
        console.error('diagnostic from decorator');
        return {...data, message: `Decorated: ${data.message}`};
      });
      ExceptionsManager.unstable_setExceptionDecorator(decorate);
      const print = mockConsoleError();
      const reports = Fantom.captureNativeErrors(() => {
        Fantom.runTask(() => console.error(error));
      });
      expect(reports.map(({message, isFatal}) => ({message, isFatal}))).toEqual(
        [{message: 'Decorated: Error: outer diagnostic', isFatal: false}],
      );
      expect(decorate).toHaveBeenCalledTimes(1);
      expect(print.mock.calls).toHaveLength(2);
      expect(print.mock.calls).toContainEqual([error]);
      expect(print.mock.calls).toContainEqual(['diagnostic from decorator']);
    });
  });
});

describe('caught render errors', () => {
  afterEach(restoreConsoleError);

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
      const print = mockConsoleError();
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
      expect(print.mock.calls).toHaveLength(1);
      expect(String(print.mock.calls[0][0])).toContain(message);
    });
  }
});
