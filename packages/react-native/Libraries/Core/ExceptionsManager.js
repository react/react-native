/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict
 * @format
 */

'use strict';

import type {ExtendedError} from './ExtendedError';

import {reportExceptionData} from '../../src/private/errorreporting/ErrorReporter';
import {
  decoratedExtraDataKey,
  getExceptionData,
  unstable_setExceptionDecorator,
} from '../../src/private/errorreporting/ExceptionData';
import SyntheticError from '../../src/private/errorreporting/SyntheticError';

export {SyntheticError};

/**
 * Handles the developer-visible aspect of errors and exceptions
 */
function reportException(
  e: ExtendedError,
  isFatal: boolean,
  reportToConsole: boolean, // only true when coming from handleException; the error has not yet been logged
) {
  const data = getExceptionData(e, isFatal);

  if (reportToConsole) {
    // we feed back into console.error, to make sure any methods that are
    // monkey patched on top of console.error are called when coming from
    // handleException
    console.error(e);
  }

  if (__DEV__) {
    // reportToConsole is only true when coming from handleException,
    // and the error has not yet been logged. If it's false, then it was
    // reported to LogBox in reactConsoleErrorHandler, and we don't need to.
    if (reportToConsole) {
      const LogBox = require('../LogBox/LogBox').default;
      LogBox.addException({
        ...data,
        isComponentError: !!e.isComponentError,
      });
    }
  } else if (isFatal || e.type !== 'warn') {
    const NativeExceptionsManager =
      require('./NativeExceptionsManager').default;
    if (NativeExceptionsManager) {
      if (isFatal) {
        if (global.RN$hasHandledFatalException?.()) {
          return;
        }
        global.RN$notifyOfFatalException?.();
      }
      reportExceptionData(data);
    }
  }
}

declare var console: {
  error: (...data: ReadonlyArray<unknown>) => void,
  _errorOriginal: (...data: ReadonlyArray<unknown>) => void,
  reportErrorsAsExceptions?: boolean,
  ...
};

// If we trigger console.error _from_ handleException,
// we do want to make sure that console.error doesn't trigger error reporting again
let inExceptionHandler = false;

/**
 * Logs exceptions to the (native) console and displays them
 */
function handleException(e: unknown, isFatal: boolean) {
  // TODO(T196834299): We should really use a c++ turbomodule for this
  const reportToConsole = true;
  if (
    !global.RN$handleException ||
    !global.RN$handleException(e, isFatal, reportToConsole)
  ) {
    let error: Error;
    if (e instanceof Error) {
      error = e;
    } else {
      // Workaround for reporting errors caused by `throw 'some string'`
      // Unfortunately there is no way to figure out the stacktrace in this
      // case, so if you ended up here trying to trace an error, look for
      // `throw '<error message>'` somewhere in your codebase.
      // $FlowFixMe[incompatible-type]
      error = new SyntheticError(e);
    }
    const wasInExceptionHandler = inExceptionHandler;
    try {
      inExceptionHandler = true;
      // $FlowFixMe[incompatible-type]
      reportException(error, isFatal, reportToConsole);
    } finally {
      inExceptionHandler = wasInExceptionHandler;
    }
  }
}

let inConsoleError = false;

/* $FlowFixMe[missing-local-annot] The type annotation(s) required by Flow's
 * LTI update could not be added via codemod */
function reactConsoleErrorHandler(...args) {
  // bubble up to any original handlers
  console._errorOriginal(...args);
  // Forward nested calls without re-entering exception reporting in this wrapper.
  if (inConsoleError) {
    return;
  }
  inConsoleError = true;
  try {
    if (console.reportErrorsAsExceptions === false) {
      return;
    }
    if (inExceptionHandler || global.RN$inExceptionHandler?.()) {
      // The fundamental trick here is that are multiple entry point to logging errors:
      // (see D19743075 for more background)
      //
      // 1. An uncaught exception being caught by the global handler
      // 2. An error being logged throw console.error
      //
      // However, console.error is monkey patched multiple times: by this module, and by the
      // DevTools setup that sends messages to Metro.
      // The patching order cannot be relied upon.
      //
      // So, some scenarios that are handled by this flag:
      //
      // Logging an error:
      // 1. console.error called from user code
      // 2. (possibly) arrives _first_ at DevTool handler, send to Metro
      // 3. Bubbles to here
      // 4. goes into report Exception.
      // 5. should not trigger console.error again, to avoid looping / logging twice
      // 6. should still bubble up to original console
      //    (which might either be console.log, or the DevTools handler in case it patched _earlier_ and (2) didn't happen)
      //
      // Throwing an uncaught exception:
      // 1. exception thrown
      // 2. picked up by handleException
      // 3. should be sent to console.error (not console._errorOriginal, as DevTools might have patched _later_ and it needs to send it to Metro)
      // 4. that _might_ bubble again to the `reactConsoleErrorHandle` defined here
      //    -> should not handle exception _again_, to avoid looping / showing twice (this code branch)
      // 5. should still bubble up to original console (which might either be console.log, or the DevTools handler in case that one patched _earlier_)
      return;
    }

    let error;

    const firstArg = args[0];
    if (firstArg?.stack) {
      // reportException will console.error this with high enough fidelity.
      error = firstArg;
    } else {
      const stringifySafe = require('../Utilities/stringifySafe').default;
      const message = args
        .map(arg => (typeof arg === 'string' ? arg : stringifySafe(arg)))
        .join(' ');

      error = new SyntheticError(message);
      error.name = 'console.error';
    }

    const isFatal = false;
    const reportToConsole = false;
    if (
      !global.RN$handleException ||
      !global.RN$handleException(error, isFatal, reportToConsole)
    ) {
      if (__DEV__) {
        // If we're not reporting to the console in reportException,
        // we need to report it as a console.error here.
        /* $FlowFixMe[constant-condition] Error discovered during Constant
         * Condition roll out. See https://fburl.com/workplace/1v97vimq. */
        if (!reportToConsole) {
          require('../LogBox/LogBox').default.addConsoleLog('error', ...args);
        }
      }
      if (
        typeof error.message === 'string' &&
        error.message.startsWith('Warning: ')
      ) {
        // React warnings use console.error so that a stack trace is shown, but
        // we don't (currently) want these to report to native.
        // Note: We can probably remove this, but would be a breaking change
        // if the warning module is still used somewhere.
        // Logic duplicated in polyfills/console.js
        return;
      }
      reportException(
        // $FlowFixMe[incompatible-type]
        error,
        isFatal,
        reportToConsole,
      );
    }
  } catch (error: unknown) {
    const reportConsoleWrapperError =
      require('../../src/private/errorreporting/reportConsoleWrapperError').default;
    reportConsoleWrapperError(error);
  } finally {
    inConsoleError = false;
  }
}

/**
 * Shows a redbox with stacktrace for all console.error messages.  Disable by
 * setting `console.reportErrorsAsExceptions = false;` in your app.
 */
function installConsoleErrorReporter() {
  if (console._errorOriginal) {
    return; // already installed
  }
  // Flow doesn't like it when you set arbitrary values on a global object
  console._errorOriginal = console.error.bind(console);
  console.error = reactConsoleErrorHandler;
}

const ExceptionsManager = {
  decoratedExtraDataKey,
  handleException,
  installConsoleErrorReporter,
  SyntheticError, // <- for backwards compatibility
  unstable_setExceptionDecorator,
};

export default ExceptionsManager;
