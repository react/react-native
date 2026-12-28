/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @format
 */

import EventTarget from '../webapis/dom/events/EventTarget';
import {
  EVENT_TARGET_GET_DECLARATIVE_LISTENER_KEY,
  EVENT_TARGET_GET_THE_PARENT_KEY,
  INTERNAL_DISPATCH_METHOD_KEY,
} from '../webapis/dom/events/internals/EventTargetInternals';

let initialized = false;

/**
 * Makes the global object (a.k.a. `globalThis`, `window`, `self`) an instance
 * of `EventTarget`, so that user code can register listeners on `window` for
 * spec-compliant events like `error`, `unhandledrejection` and
 * `rejectionhandled`.
 */
export default function setUpWindowAsEventTarget(): void {
  if (initialized) {
    return;
  }

  initialized = true;

  installWindowEventTarget();
}

function installWindowEventTarget(): void {
  try {
    Object.setPrototypeOf(globalThis, EventTarget.prototype);
    return;
  } catch (error: unknown) {
    if (!(error instanceof TypeError)) {
      throw error;
    }
    // In Hermes the global can have an immutable prototype.
  }

  for (const key of [
    'addEventListener',
    'removeEventListener',
    'dispatchEvent',
    EVENT_TARGET_GET_DECLARATIVE_LISTENER_KEY,
    EVENT_TARGET_GET_THE_PARENT_KEY,
    INTERNAL_DISPATCH_METHOD_KEY,
  ]) {
    const descriptor = Object.getOwnPropertyDescriptor(
      EventTarget.prototype,
      key,
    );
    if (descriptor != null) {
      Object.defineProperty(globalThis, key, descriptor);
    }
  }

  Object.defineProperty(EventTarget, Symbol.hasInstance, {
    configurable: true,
    value: function (this: typeof EventTarget, value: unknown): boolean {
      return (
        (this === EventTarget && value === globalThis) ||
        (value instanceof Object && this.prototype.isPrototypeOf(value))
      );
    },
  });
}
