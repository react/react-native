/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @format
 */

import 'react-native/setup-env';

import {renderLogBox} from './fantomHelpers';
import * as Fantom from '@react-native/fantom';
import setUpFantomEnvironment from '@react-native/fantom/src/setUpFantomEnvironment';
import * as React from 'react';
import {useEffect} from 'react';
import {LogBox, Text, View} from 'react-native';

setUpFantomEnvironment();

// If a test uses this, it should have a component frame.
// This is a bug we'll fix in a followup.
const BUG_WITH_COMPONENT_FRAMES: [] = [];

// Disable the logic to make sure that LogBox is not installed in tests.
Fantom.setLogBoxCheckEnabled(false);

describe('LogBox', () => {
  let defaultConsoleError: typeof console.error;

  beforeAll(() => {
    LogBox.install();
    defaultConsoleError = console.error;
  });

  beforeEach(() => {
    LogBox.install();
    LogBox.clearAllLogs();
    LogBox.ignoreAllLogs(false);
  });

  afterEach(() => {
    // $FlowExpectedError[cannot-write] - Restore the console if a test wrapped it.
    console.error = defaultConsoleError;
  });

  function installForwardingConsoleError(): JestMockFn<Array<unknown>, void> {
    const forward: (...args: Array<unknown>) => void =
      console.error.bind(console);
    const print = jest.fn((...args: Array<unknown>) => forward(...args));
    // $FlowExpectedError[cannot-write] - Install an app console wrapper.
    console.error = print;
    // $FlowExpectedError[prop-missing] - Name the wrapper in stack traces.
    console.error.displayName = 'MockConsoleErrorForTesting';
    return print;
  }

  // These UI checks should not depend on the logging wrappers' stack frames.
  function getInspectorSummary(logBox: ReturnType<typeof renderLogBox>) {
    const ui = logBox.getInspectorUI();
    delete ui?.stackFrames;
    return ui;
  }

  type ErrorState = {hasError: boolean};
  type ErrorProps = {children: React.Node};
  class ErrorBoundary extends React.Component<ErrorProps, ErrorState> {
    state: ErrorState = {hasError: false};

    static getDerivedStateFromError(error: Error): ErrorState {
      // Update state so the next render will show the fallback UI.
      return {hasError: true};
    }

    render(): React.Node {
      if (this.state.hasError) {
        return <Text>Error</Text>;
      }
      return this.props.children;
    }
  }

  describe('Error display and interactions', () => {
    describe('when the app opts out of reporting console errors as exceptions', () => {
      let previous: boolean | void;

      beforeEach(() => {
        // $FlowExpectedError[prop-missing] - React Native adds this console option.
        previous = console.reportErrorsAsExceptions;
        // $FlowExpectedError[prop-missing] - Opt out of native exception reporting.
        console.reportErrorsAsExceptions = false;
      });

      afterEach(() => {
        // $FlowExpectedError[prop-missing] - Restore the console option.
        console.reportErrorsAsExceptions = previous;
      });

      it('prints console errors without adding them to LogBox', () => {
        const mockError = installForwardingConsoleError();
        const logBox = renderLogBox(<View />);
        Fantom.runTask(() => {
          console.error('Console only: %s', 'HIT');
        });
        expect(mockError).toHaveBeenCalledWith('Console only: %s', 'HIT');
        expect(logBox.isOpen()).toBe(false);
        expect(logBox.getNotificationUI()).toBe(null);
      });
    });

    it('does not render LogBox if there are no errors', () => {
      const logBox = renderLogBox(<View />);

      expect(logBox.isOpen()).toBe(false);
      expect(logBox.getInspectorUI()).toBe(null);
      expect(logBox.getNotificationUI()).toBe(null);
    });

    it('shows a soft error, and can dismiss the notification', () => {
      function TestComponent() {
        console.error('HIT');
        return null;
      }
      const logBox = renderLogBox(<TestComponent />);

      // Console error should not pop a dialog.
      expect(logBox.isOpen()).toBe(false);
      expect(logBox.getNotificationUI()).toEqual({
        count: '!',
        message: 'HIT',
      });

      // Dismiss
      logBox.dimissNotification();

      // All logs should be cleared.
      expect(logBox.getInspectorUI()).toBe(null);
      expect(logBox.getNotificationUI()).toBe(null);
    });

    it('shows a console wrapper failure in the inspector and still forwards later diagnostics', () => {
      const print = installForwardingConsoleError();
      const logBox = renderLogBox(null);
      const failure = new Error('app stack getter failed');
      const value = Object.defineProperty({}, 'stack', {
        get() {
          throw failure;
        },
      });

      Fantom.runTask(() => {
        console.error(value);
        console.error('diagnostic after the failed report');
      });

      expect(print.mock.calls).toEqual([
        [value],
        [failure],
        ['diagnostic after the failed report'],
      ]);
      expect(logBox.isOpen()).toBe(true);
      expect(logBox.getInspectorUI()?.message).toContain(failure.message);
    });

    it('reports a throwing warning filter without trying to capture the warning again', () => {
      const logBox = renderLogBox(null);
      const failure = new Error('warning conversion failed');
      const toJSON = jest.fn(() => 'warning should not be captured');
      const warning = {
        toString() {
          throw failure;
        },
        toJSON,
      };

      Fantom.runTask(() => console.warn(warning));

      expect(toJSON).not.toHaveBeenCalled();
      expect(logBox.getInspectorUI()?.message).toContain(failure.message);
      expect(logBox.getInspectorUI()?.header).toBe('Log 1 of 1');
    });

    it('dedupes soft errors', () => {
      function TestComponent() {
        // Important! There should be two idential logs.
        console.error('HIT');
        console.error('HIT');
        return null;
      }
      const logBox = renderLogBox(<TestComponent />);

      // There should only be one notification.
      expect(logBox.isOpen()).toBe(false);
      expect(logBox.getNotificationUI()).toEqual({
        count: '!',
        message: 'HIT',
      });
    });

    it('show a notification, opens it, and dismisses', () => {
      function TestComponent() {
        console.error('HIT');
        return null;
      }
      const logBox = renderLogBox(<TestComponent />);

      // Console error should not pop a dialog.
      expect(logBox.isOpen()).toBe(false);
      expect(logBox.getNotificationUI()).toEqual({
        count: '!',
        message: 'HIT',
      });

      // Open LogBox.
      logBox.openNotification();

      expect(logBox.isOpen()).toBe(true);
      expect(getInspectorSummary(logBox)).toEqual({
        header: 'Log 1 of 1',
        title: 'Console Error',
        message: 'HIT',
        componentStackFrames: BUG_WITH_COMPONENT_FRAMES,
        isDismissable: true,
      });

      // Dismiss LogBox.
      logBox.dismissInspector();

      // All logs should be cleared.
      expect(logBox.getInspectorUI()).toBe(null);
      expect(logBox.getNotificationUI()).toBe(null);
    });

    it('shows a notification, opens it, and minimizes', () => {
      function TestComponent() {
        console.error('HIT');
        return null;
      }
      const logBox = renderLogBox(<TestComponent />);

      // Console error should not pop a dialog.
      expect(logBox.isOpen()).toBe(false);
      expect(logBox.getNotificationUI()).toEqual({
        count: '!',
        message: 'HIT',
      });

      // Open LogBox.
      logBox.openNotification();

      expect(logBox.isOpen()).toBe(true);
      expect(getInspectorSummary(logBox)).toEqual({
        header: 'Log 1 of 1',
        title: 'Console Error',
        message: 'HIT',
        componentStackFrames: BUG_WITH_COMPONENT_FRAMES,
        isDismissable: true,
      });

      // Minimize LogBox.
      logBox.mimimizeInspector();

      // Inspector should be closed, but notification is still there.
      expect(logBox.getInspectorUI()).toBe(null);
      expect(logBox.isOpen()).toBe(false);
      expect(logBox.getNotificationUI()).toEqual({
        count: '!',
        message: 'HIT',
      });
    });

    it('shows multiple errors, opens, navigates, minimizes, and dismisses', () => {
      function TestComponent() {
        console.error('HIT in render');
        useEffect(() => {
          console.error('HIT in effect');
        });
        return null;
      }
      const logBox = renderLogBox(<TestComponent />);

      // Console error should not pop a dialog.
      expect(logBox.isOpen()).toBe(false);
      expect(logBox.getNotificationUI()).toEqual({
        count: '2',
        message: 'HIT in effect',
      });

      // Open LogBox.
      logBox.openNotification();

      // Should show the most recent error.
      expect(logBox.isOpen()).toBe(true);
      expect(getInspectorSummary(logBox)).toEqual({
        header: 'Log 2 of 2',
        title: 'Console Error',
        message: 'HIT in effect',
        componentStackFrames: BUG_WITH_COMPONENT_FRAMES,
        isDismissable: true,
      });

      // Navigate to the next error, which is 1 of 2.
      logBox.nextLog();
      expect(getInspectorSummary(logBox)).toEqual({
        header: 'Log 1 of 2',
        title: 'Console Error',
        message: 'HIT in render',
        componentStackFrames: BUG_WITH_COMPONENT_FRAMES,
        isDismissable: true,
      });

      // Navigate to the previous error, which is 2 of 2.
      logBox.nextLog();
      expect(getInspectorSummary(logBox)).toEqual({
        header: 'Log 2 of 2',
        title: 'Console Error',
        message: 'HIT in effect',
        componentStackFrames: BUG_WITH_COMPONENT_FRAMES,
        isDismissable: true,
      });

      // Minimize, there should still be 2 logs.
      logBox.mimimizeInspector();
      expect(logBox.getInspectorUI()).toBe(null);
      expect(logBox.isOpen()).toBe(false);
      expect(logBox.getNotificationUI()).toEqual({
        count: '2',
        message: 'HIT in effect',
      });

      // Open, and dismiss one. There should still be one.
      logBox.openNotification();
      logBox.dismissInspector();
      expect(getInspectorSummary(logBox)).toEqual({
        header: 'Log 1 of 1',
        title: 'Console Error',
        message: 'HIT in render',
        componentStackFrames: BUG_WITH_COMPONENT_FRAMES,
        isDismissable: true,
      });

      // Dismiss, and there should be no logs.
      logBox.dimissNotification();
      expect(logBox.getInspectorUI()).toBe(null);
      expect(logBox.getNotificationUI()).toBe(null);
    });
  });

  describe('LogBox.uninstall and LogBox.isInstalled()', () => {
    it('keeps forwarding console errors to an app wrapper across uninstall and reinstall', () => {
      const mockError = installForwardingConsoleError();
      const logBox = renderLogBox(<View />);

      LogBox.uninstall();
      Fantom.runTask(() => console.error('While uninstalled'));
      expect(mockError).toHaveBeenCalledWith('While uninstalled');
      expect(logBox.getNotificationUI()).toBe(null);

      LogBox.install();
      Fantom.runTask(() => console.error('After reinstall'));
      expect(mockError).toHaveBeenCalledWith('After reinstall');
      expect(logBox.getNotificationUI()).toEqual({
        count: '!',
        message: 'After reinstall',
      });
    });

    it('does not render console errors after uninstall', () => {
      function TestComponent() {
        console.error('HIT');
        return null;
      }
      expect(LogBox.isInstalled()).toBe(true);

      // Uninstall and render
      LogBox.uninstall();
      expect(LogBox.isInstalled()).toBe(false);
      let logBox = renderLogBox(<TestComponent />);

      // Should be no logs.
      expect(logBox.isOpen()).toBe(false);
      expect(logBox.getInspectorUI()).toBe(null);
      expect(logBox.getNotificationUI()).toBe(null);

      // Install and render again
      LogBox.install();
      expect(LogBox.isInstalled()).toBe(true);
      logBox = renderLogBox(<TestComponent />);

      // Should be a log.
      expect(logBox.isOpen()).toBe(false);
      expect(logBox.getNotificationUI()).toEqual({
        count: '!',
        message: 'HIT',
      });
    });

    it('does not render thrown errors after uninstall', () => {
      function TestComponent() {
        throw new Error('HIT');
      }
      expect(LogBox.isInstalled()).toBe(true);

      // Uninstall and render
      LogBox.uninstall();
      expect(LogBox.isInstalled()).toBe(false);
      let logBox = renderLogBox(<TestComponent />);

      // Should be no logs.
      expect(logBox.isOpen()).toBe(false);
      expect(logBox.getInspectorUI()).toBe(null);
      expect(logBox.getNotificationUI()).toBe(null);

      // Install and render again
      LogBox.install();
      expect(LogBox.isInstalled()).toBe(true);
      logBox = renderLogBox(<TestComponent />);

      // Should pop a dialog.
      expect(logBox.isOpen()).toBe(true);
      expect(logBox.getInspectorUI()).toEqual({
        header: 'Log 1 of 1',
        title: 'Render Error',
        message: 'HIT',
        stackFrames: ['TestComponent'],
        componentStackFrames: ['<TestComponent />', '<View />', '<View />'],
        isDismissable: true,
      });

      logBox.nextLog();
    });
  });

  describe('LogBox.ignoreAllLogs', () => {
    it('ignores console errors after ignoreAllLogs', () => {
      function TestComponent() {
        console.error('HIT');
        return null;
      }

      // Uninstall and render
      LogBox.ignoreAllLogs();
      let logBox = renderLogBox(<TestComponent />);

      expect(logBox.isOpen()).toBe(false);
      expect(logBox.getInspectorUI()).toBe(null);
      expect(logBox.getNotificationUI()).toBe(null);

      // Reset and render again
      LogBox.ignoreAllLogs(false);
      expect(LogBox.isInstalled()).toBe(true);
      logBox = renderLogBox(<TestComponent />);
      expect(logBox.isOpen()).toBe(false);
      expect(logBox.getNotificationUI()).toEqual({
        count: '!',
        message: 'HIT',
      });
    });

    it('does not ignore thrown errors after ignoreAllLogs', () => {
      function TestComponent() {
        throw new Error('HIT');
      }

      LogBox.ignoreAllLogs();
      let logBox = renderLogBox(<TestComponent />);

      expect(logBox.isOpen()).toBe(true);
      expect(logBox.getInspectorUI()).toEqual({
        header: 'Log 1 of 1',
        title: 'Render Error',
        message: 'HIT',
        stackFrames: ['TestComponent'],
        componentStackFrames: ['<TestComponent />', '<View />', '<View />'],
        isDismissable: true,
      });

      logBox.nextLog();
    });
  });

  describe('LogBox.ignoreLogs', () => {
    it('ignores console errors after ignoreLogs (string)', () => {
      function TestComponent() {
        console.error('HIT - should be ignored (string)');
        console.error('HIT - should be ignored (regex)');
        return null;
      }

      // Ignore logs and render
      LogBox.ignoreLogs([
        'HIT - should be ignored (string)',
        /HIT - should be ignored/,
      ]);
      let logBox = renderLogBox(<TestComponent />);

      // Should be no logs.
      expect(logBox.isOpen()).toBe(false);
      expect(logBox.getInspectorUI()).toBe(null);
      expect(logBox.getNotificationUI()).toBe(null);
    });

    it('ignores console errors after ignoreLogs (regex)', () => {
      function TestComponent() {
        console.error('HIT - should be ignored (regex)');
        return null;
      }

      // Ignore logs and render
      LogBox.ignoreLogs([/HIT - should be ignored/]);
      let logBox = renderLogBox(<TestComponent />);

      // Should be no logs.
      expect(logBox.isOpen()).toBe(false);
      expect(logBox.getInspectorUI()).toBe(null);
      expect(logBox.getNotificationUI()).toBe(null);
    });

    it('ignores thrown errors after ignoreLogs (string)', () => {
      function TestComponent() {
        throw new Error('THROW - should be ignored (string)');
      }

      // Ignore logs and render
      LogBox.ignoreLogs(['THROW - should be ignored (string)']);
      let logBox = renderLogBox(<TestComponent />);

      // Should be no logs.
      expect(logBox.isOpen()).toBe(false);
      expect(logBox.getInspectorUI()).toBe(null);
      expect(logBox.getNotificationUI()).toBe(null);
    });

    it('ignores thrown errors after ignoreLogs (regex)', () => {
      function TestComponent() {
        throw new Error('THROW - should be ignored (regex)');
      }

      // Ignore logs and render.
      LogBox.ignoreLogs([/THROW - should be ignored/]);
      let logBox = renderLogBox(<TestComponent />);

      // Should be no logs.
      expect(logBox.isOpen()).toBe(false);
      expect(logBox.getInspectorUI()).toBe(null);
      expect(logBox.getNotificationUI()).toBe(null);
    });
  });

  describe('LogBox.clearAllLogs', () => {
    it('clears soft errors and thrown errors after clearAllLogs', () => {
      function TestComponent() {
        console.error('HIT');
        throw new Error('THROW');
      }

      // Render with soft error and thrown error.
      const logBox = renderLogBox(<TestComponent />);

      // Should show both.
      // Note: this should only have 2 logs, but a bug renders an extra log.
      expect(logBox.isOpen()).toBe(true);
      expect(logBox.getNotificationUI()).toBe(null);
      expect(logBox.getInspectorUI()).toEqual({
        header: 'Log 2 of 2',
        title: 'Render Error',
        message: 'THROW',
        stackFrames: ['TestComponent'],
        componentStackFrames: ['<TestComponent />', '<View />', '<View />'],
        isDismissable: true,
      });

      // Clear all logs.
      Fantom.runTask(() => {
        LogBox.clearAllLogs();
      });

      // Should be no logs.
      expect(logBox.isOpen()).toBe(false);
      expect(logBox.getInspectorUI()).toBe(null);
      expect(logBox.getNotificationUI()).toBe(null);
    });
  });

  describe('LogBox.addLog and LogBox.addException', () => {
    it('adds a log with the new Stack component stack format', () => {
      const logBox = renderLogBox(<View />);

      // Should be no logs.
      expect(logBox.isOpen()).toBe(false);
      expect(logBox.getNotificationUI()).toBe(null);
      expect(logBox.getInspectorUI()).toBe(null);

      // Add a log with the new Stack format.
      Fantom.runTask(() => {
        LogBox.addLog({
          level: 'error',
          category: 'HIT',
          message: {
            content: 'HIT',
            substitutions: [],
          },
          stack: 'at TestComponent',
          componentStack: [
            {
              methodName: 'TestComponent',
              lineNumber: 1,
              column: 1,
              file: 'file.js',
              collapse: false,
            },
          ],
        });
      });

      // Should show the log.
      expect(logBox.getNotificationUI()).toEqual({
        count: '!',
        message: 'HIT',
      });
    });

    it('adds a log with the legacy ComponentStack format (backward compatibility)', () => {
      const logBox = renderLogBox(<View />);

      // Should be no logs.
      expect(logBox.isOpen()).toBe(false);
      expect(logBox.getNotificationUI()).toBe(null);
      expect(logBox.getInspectorUI()).toBe(null);

      // Add a log with the legacy ComponentStack format.
      // This format is deprecated but should still work for backward compatibility.
      Fantom.runTask(() => {
        LogBox.addLog({
          level: 'error',
          category: 'HIT',
          message: {
            content: 'HIT',
            substitutions: [],
          },
          stack: 'at TestComponent',
          componentStack: [
            // $FlowExpectedError[incompatible-type] - this is the legacy format
            {
              content: 'TestComponent',
              location: {
                row: 1,
                column: 1,
              },
              fileName: 'file.js',
              collapse: false,
            },
          ],
        });
      });

      // Should show the log.
      expect(logBox.getNotificationUI()).toEqual({
        count: '!',
        message: 'HIT',
      });
    });

    it('adds a log and an exception', () => {
      const logBox = renderLogBox(<View />);

      // Should be no logs.
      expect(logBox.isOpen()).toBe(false);
      expect(logBox.getNotificationUI()).toBe(null);
      expect(logBox.getInspectorUI()).toBe(null);

      // Add a log and an exception.
      Fantom.runTask(() => {
        LogBox.addLog({
          level: 'error',
          category: 'HIT',
          message: {
            content: 'HIT',
            substitutions: [],
          },
          stack: 'at TestComponent',
          componentStack: [
            {
              methodName: 'TestComponent',
              lineNumber: 1,
              column: 1,
              file: 'file.js',
              collapse: false,
            },
          ],
        });
        LogBox.addException({
          message: 'THROW',
          originalMessage: 'THROW',
          isComponentError: false,
          name: 'Throw',
          componentStack: '    at TestComponent',
          stack: [
            {
              column: 1,
              file: 'file.js',
              lineNumber: 1,
              methodName: 'TestComponent',
              collapse: false,
            },
          ],
          id: 1,
          isFatal: false,
        });
      });

      // Should show both.
      expect(logBox.getNotificationUI()).toEqual({
        count: '2',
        message: 'THROW',
      });
    });
  });

  describe('Display for different types of errors', () => {
    it('shows a console error in render', () => {
      function TestComponent() {
        console.error('HIT in render');
        return null;
      }

      const logBox = renderLogBox(<TestComponent />);

      // Console error should not pop a dialog.
      expect(logBox.isOpen()).toBe(false);
      expect(logBox.getNotificationUI()).toEqual({
        count: '!',
        message: 'HIT in render',
      });

      // Open LogBox.
      logBox.openNotification();

      // Should show the error.
      expect(logBox.isOpen()).toBe(true);
      expect(getInspectorSummary(logBox)).toEqual({
        header: 'Log 1 of 1',
        title: 'Console Error',
        message: 'HIT in render',
        componentStackFrames: BUG_WITH_COMPONENT_FRAMES,
        isDismissable: true,
      });
    });

    it('shows a soft error in an effect', () => {
      function TestComponent() {
        useEffect(() => {
          console.error('HIT in effect');
        });
        return null;
      }
      const logBox = renderLogBox(<TestComponent />);

      // Console error should not pop a dialog.
      expect(logBox.isOpen()).toBe(false);
      expect(logBox.getNotificationUI()).toEqual({
        count: '!',
        message: 'HIT in effect',
      });

      // Open LogBox.
      logBox.openNotification();

      // Should show the error.
      expect(logBox.isOpen()).toBe(true);
      expect(getInspectorSummary(logBox)).toEqual({
        header: 'Log 1 of 1',
        title: 'Console Error',
        message: 'HIT in effect',
        componentStackFrames: BUG_WITH_COMPONENT_FRAMES,
        isDismissable: true,
      });
    });

    it('shows an uncaught error in render', () => {
      function TestComponent() {
        throw new Error('THROWN in render');
      }
      const logBox = renderLogBox(<TestComponent />);

      // Uncaught errors pop a dialog.
      expect(logBox.isOpen()).toBe(true);
      expect(logBox.getInspectorUI()).toEqual({
        header: 'Log 1 of 1',
        title: 'Render Error',
        message: 'THROWN in render',
        componentStackFrames: ['<TestComponent />', '<View />', '<View />'],
        stackFrames: ['TestComponent'],
        isDismissable: true,
      });
    });

    it('shows an uncaught error in an effect', () => {
      function TestComponent() {
        useEffect(() => {
          throw new Error('THROWN in effect');
        });
        return null;
      }
      const logBox = renderLogBox(<TestComponent />);

      // Uncaught errors pop a dialog.
      expect(logBox.isOpen()).toBe(true);
      expect(logBox.getInspectorUI()).toEqual({
        header: 'Log 1 of 1',
        title: 'Render Error',
        message: 'THROWN in effect',
        componentStackFrames: ['<TestComponent />', '<View />', '<View />'],
        stackFrames: ['anonymous'],
        isDismissable: true,
      });
    });

    it('shows a caught error in render', () => {
      function TestComponent() {
        throw new Error('THROWN in render');
      }
      const logBox = renderLogBox(
        <ErrorBoundary>
          <TestComponent />
        </ErrorBoundary>,
      );

      // Caught errors pop a dialog.
      expect(logBox.isOpen()).toBe(true);
      expect(logBox.getInspectorUI()).toEqual({
        header: 'Log 1 of 1',
        title: 'Render Error',
        message: 'THROWN in render',
        componentStackFrames: [
          '<TestComponent />',
          '<ErrorBoundary />',
          '<View />',
        ],
        stackFrames: ['TestComponent'],
        isDismissable: true,
      });
    });

    it('shows a caught error in an effect', () => {
      function TestComponent() {
        useEffect(() => {
          throw new Error('THROWN in effect');
        });
        return null;
      }
      const logBox = renderLogBox(
        <ErrorBoundary>
          <TestComponent />
        </ErrorBoundary>,
      );

      // Caught errors pop a dialog.
      expect(logBox.isOpen()).toBe(true);
      expect(logBox.getInspectorUI()).toEqual({
        header: 'Log 1 of 1',
        title: 'Render Error',
        message: 'THROWN in effect',
        componentStackFrames: [
          '<TestComponent />',
          '<ErrorBoundary />',
          '<View />',
        ],
        stackFrames: ['anonymous'],
        isDismissable: true,
      });
    });

    it('shows a recoverable error in render as a warning', () => {
      let rendered = false;
      function TestComponent() {
        if (!rendered) {
          rendered = true;
          throw new Error('THROWN in render');
        }
        return null;
      }
      const logBox = renderLogBox(
        <ErrorBoundary>
          <TestComponent />
        </ErrorBoundary>,
      );

      // Recoverable errors do not pop a dialog.
      expect(logBox.isOpen()).toBe(false);
      expect(logBox.getNotificationUI()).toEqual({
        count: '!',
        message: global.__FUSEBOX_HAS_FULL_CONSOLE_SUPPORT__
          ? 'Open debugger to view warnings.'
          : 'There was an error during concurrent rendering but React was able to recover by instead synchronously rendering the entire root.',
      });
    });

    it('shows a key error (with interpolation)', () => {
      function TestComponent() {
        return [1, 2].map(i => <Text>{i}</Text>);
      }
      const logBox = renderLogBox(<TestComponent />);

      // Recoverable errors do not pop a dialog.
      expect(logBox.isOpen()).toBe(false);
      expect(logBox.getNotificationUI()).toEqual({
        count: '!',
        message:
          'Each child in a list should have a unique "key" prop.' +
          '\n\nCheck the top-level render call using <TestComponent>. ' +
          'It was passed a child from TestComponent. ' +
          'See https://react.dev/link/warning-keys for more information.',
      });

      // Open LogBox.
      logBox.openNotification();

      // Should show the error.
      expect(logBox.isOpen()).toBe(true);
      const ui = logBox.getInspectorUI();
      delete ui?.stackFrames; // too big to show
      expect(ui).toEqual({
        header: 'Log 1 of 1',
        // This seems like a bug, should be "Render Error".
        title: 'Console Error',
        message:
          'Each child in a list should have a unique "key" prop.' +
          '\n\nCheck the top-level render call using <TestComponent>. ' +
          'It was passed a child from TestComponent. ' +
          'See https://react.dev/link/warning-keys for more information.',
        componentStackFrames: ['<anonymous />', '<TestComponent />'],
        isDismissable: true,
      });
    });

    it('shows a fragment error (with interpolation)', () => {
      function TestComponent() {
        return (
          // $FlowExpectedError[incompatible-type]
          <React.Fragment invalid="foo">
            <Text>Bar</Text>
          </React.Fragment>
        );
      }
      const logBox = renderLogBox(<TestComponent />);

      // Recoverable errors do not pop a dialog.
      expect(logBox.isOpen()).toBe(false);
      expect(logBox.getNotificationUI()).toEqual({
        count: '!',
        message:
          'Invalid prop `invalid` supplied to `React.Fragment`. React.Fragment can only have `key`, `ref`, and `children` props.',
      });

      // Open LogBox.
      logBox.openNotification();

      // Should show the error.
      expect(logBox.isOpen()).toBe(true);
      const ui = logBox.getInspectorUI();
      delete ui?.stackFrames; // too big to show
      expect(ui).toEqual({
        header: 'Log 1 of 1',
        // This seems like a bug, should be "Render Error".
        title: 'Console Error',
        message:
          'Invalid prop `invalid` supplied to `React.Fragment`. React.Fragment can only have `key`, `ref`, and `children` props.',
        componentStackFrames: ['<TestComponent />'],
        isDismissable: true,
      });
    });
  });
});
