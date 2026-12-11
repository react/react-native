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

const ErrorUtils = global.ErrorUtils;
const {rnErrorHandler, Fantom} = (() => {
  // Save RN's handler before Fantom installs its legacy error interceptor.
  const handler = ErrorUtils.getGlobalHandler();
  return {rnErrorHandler: handler, Fantom: require('@react-native/fantom')};
})();

let originalHandler: typeof rnErrorHandler;

beforeEach(() => {
  originalHandler = ErrorUtils.getGlobalHandler();
});

afterEach(() => {
  ErrorUtils.setGlobalHandler(originalHandler);
  ExceptionsManager.unstable_setExceptionDecorator(null);
});

describe('when an app installs its own ErrorUtils handler', () => {
  it('receives explicit and guarded soft errors without default reporting when it does not forward', () => {
    const explicit = new Error('explicit soft report');
    const caught = new Error('guarded soft report');
    const handler = jest.fn();
    ErrorUtils.setGlobalHandler(handler);

    const reports = Fantom.captureNativeErrors(() => {
      Fantom.runTask(() => {
        ErrorUtils.reportError(explicit);
        expect(
          ErrorUtils.applyWithGuard(() => {
            throw caught;
          }),
        ).toBe(null);
      });
    });

    expect(handler.mock.calls).toEqual([
      [explicit, false],
      [caught, false],
    ]);
    expect(reports).toEqual([]);
  });

  it('receives an uncaught task error before queued microtasks', () => {
    const error = new Error('uncaught task error');
    const ran: Array<string> = [];
    const handler = jest.fn(() => {
      ran.push('app error handler');
    });
    ErrorUtils.setGlobalHandler(handler);

    Fantom.runTask(() => {
      queueMicrotask(() => ran.push('microtask'));
      throw error;
    });

    expect(handler.mock.calls).toEqual([[error, true]]);
    expect(ran).toEqual(['app error handler', 'microtask']);
  });
});

it('uses app metadata and decoration when reporting a soft error', () => {
  const error = new TypeError('soft error');
  // $FlowExpectedError[prop-missing] - React Native reads this extra data.
  error[ExceptionsManager.decoratedExtraDataKey] = {reporter: 'app'};
  ErrorUtils.setGlobalHandler(rnErrorHandler);
  const decorate = jest.fn((data: ExceptionData): ExceptionData => ({
    ...data,
    message: `${data.message} [decorated]`,
  }));
  ExceptionsManager.unstable_setExceptionDecorator(decorate);

  const reports = Fantom.captureNativeErrors(() => {
    Fantom.runTask(() => ErrorUtils.reportError(error));
  });

  expect(decorate).toHaveBeenCalledTimes(1);
  expect(decorate.mock.calls[0][0].extraData?.reporter).toBe('app');
  expect(reports.map(({message, isFatal}) => ({message, isFatal}))).toEqual([
    {message: 'TypeError: soft error [decorated]', isFatal: false},
  ]);
  expect(reports[0].stackFrameCount).toBeGreaterThan(0);
});

it('uses the default report when a custom handler forwards an annotated fatal error', () => {
  const error = new Error('original error');
  const handler = jest.fn((value: unknown, isFatal: boolean) => {
    if (value instanceof Error) {
      value.message = 'error with app context';
    }
    rnErrorHandler(value, isFatal);
  });
  ErrorUtils.setGlobalHandler(handler);
  const reports = Fantom.captureNativeErrors(() => {
    Fantom.runTask(() => ErrorUtils.reportFatalError(error));
  });
  expect(handler.mock.calls).toEqual([[error, true]]);
  expect(reports.map(({message, isFatal}) => ({message, isFatal}))).toEqual([
    {message: 'Error: error with app context', isFatal: true},
  ]);
});
