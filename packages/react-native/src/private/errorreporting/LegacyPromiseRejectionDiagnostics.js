/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict
 * @format
 */

import ExceptionsManager from '../../../Libraries/Core/ExceptionsManager';

export function warnRejectionHandled(id: number): void {
  const warning =
    `Promise rejection handled (id: ${id})\n` +
    'This means you can ignore any previous messages of the form ' +
    `"Uncaught (in promise, id: ${id})"`;
  console.warn(warning);
}

export function reportUnhandledRejection(id: number, rejection: unknown): void {
  let message: string;

  if (rejection === undefined) {
    message = '';
  } else if (
    /* $FlowFixMe[invalid-this-arg] Error exposed after fixing this typing
     * unsoundness in flow */
    Object.prototype.toString.call(rejection) === '[object Error]'
  ) {
    /* $FlowFixMe[invalid-this-arg] Error exposed after fixing this typing
     * unsoundness in flow */
    message = Error.prototype.toString.call(rejection);
  } else {
    try {
      message = require('pretty-format').format(rejection);
    } catch {
      message =
        typeof rejection === 'string'
          ? rejection
          : JSON.stringify(rejection as $FlowFixMe);
    }
  }

  ExceptionsManager.handleException(
    new Error(
      `Uncaught (in promise, id: ${id})${message ? `: "${message}"` : ''}`,
      {
        cause: rejection,
      },
    ),
    false /* isFatal */,
  );
}

// Hermes reports state changes immediately; React Native owns the grace
// period for legacy development diagnostics.
export function enableHermesPromiseRejectionDiagnostics(): void {
  const entries = new WeakMap<
    Promise<unknown>,
    {timeout: ReturnType<typeof setTimeout> | null, id: number | null},
  >();
  let nextId = 0;
  global.HermesInternal?.enablePromiseRejectionTracker?.({
    onReject(promise: Promise<unknown>, reason: unknown) {
      const delay =
        reason instanceof ReferenceError ||
        reason instanceof TypeError ||
        reason instanceof RangeError
          ? 100
          : 2000;
      const timeout = setTimeout(() => {
        const entry = entries.get(promise);
        if (entry == null) {
          return;
        }
        const id = nextId++;
        entry.timeout = null;
        entry.id = id;
        reportUnhandledRejection(id, reason);
      }, delay);
      entries.set(promise, {timeout, id: null});
    },
    onHandle(promise: Promise<unknown>) {
      const entry = entries.get(promise);
      if (entry == null) {
        return;
      }
      entries.delete(promise);
      if (entry.timeout != null) {
        clearTimeout(entry.timeout);
      } else if (entry.id != null) {
        warnRejectionHandled(entry.id);
      }
    },
  });
}
