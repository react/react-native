/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @format
 */

import {HardwareBackPressEvent} from '../../../Libraries/Utilities/HardwareBackPressEvent';
import {setEventInitTimeStamp} from '../webapis/dom/events/internals/EventInternals';

export type BackPressEventName = 'backPress' | 'hardwareBackPress';
export type BackPressHandler = (
  event: HardwareBackPressEvent,
) => ?boolean | void;

/**
 * Where a host's back presses come from, and what a press that no listener
 * consumes does.
 */
export type BackPressSource = Readonly<{
  /**
   * Calls `onBackPress` for each back press, with the native timestamp when
   * the host sends one. Called once, when `BackHandler` is created.
   */
  subscribe: (
    onBackPress: (nativeEvent: ?{readonly timeStamp?: ?number, ...}) => void,
  ) => unknown,
  /**
   * The host's default back action.
   */
  exitApp: () => void,
  /**
   * What a press walks: 'live' walks the listener list itself, so a listener
   * removed during the press can change which listeners that press calls;
   * 'snapshot' walks a copy taken when the press arrives.
   */
  listeners: 'live' | 'snapshot',
}>;

export type BackHandlerImpl = {
  readonly exitApp: () => void,
  readonly addEventListener: (
    eventName: BackPressEventName,
    handler: BackPressHandler,
  ) => {remove: () => void, ...},
};

export type BackHandlerWithRemoveEventListenerImpl = {
  ...BackHandlerImpl,
  readonly removeEventListener: (
    eventName: BackPressEventName,
    handler: BackPressHandler,
  ) => void,
};

function createListeners(
  source: BackPressSource,
  onUnconsumed: () => void,
): {
  add: (handler: BackPressHandler) => void,
  remove: (handler: BackPressHandler) => void,
} {
  const handlers: Array<BackPressHandler> = [];

  function dispatch(event: HardwareBackPressEvent): boolean {
    if (source.listeners === 'live') {
      for (let i = handlers.length - 1; i >= 0; i--) {
        if (handlers[i]?.(event)) {
          return true;
        }
      }
      return false;
    }
    const snapshot = handlers.slice().reverse();
    for (let i = 0; i < snapshot.length; ++i) {
      if (snapshot[i](event)) {
        return true;
      }
    }
    return false;
  }

  source.subscribe(nativeEvent => {
    const options = {};
    const nativeTimestamp = nativeEvent?.timeStamp;
    if (nativeTimestamp != null) {
      setEventInitTimeStamp(options, nativeTimestamp);
    }
    if (!dispatch(new HardwareBackPressEvent(options))) {
      onUnconsumed();
    }
  });

  return {
    add(handler: BackPressHandler): void {
      if (handlers.indexOf(handler) === -1) {
        handlers.push(handler);
      }
    },
    remove(handler: BackPressHandler): void {
      const index = handlers.indexOf(handler);
      if (index !== -1) {
        handlers.splice(index, 1);
      }
    },
  };
}

/**
 * Shared `BackHandler` behavior over a host's back press source. Listeners
 * run last registered first, a listener that returns true consumes the press,
 * and a press nobody consumes calls `BackHandler.exitApp()`.
 */
export default function createBackHandler(
  source: BackPressSource,
): BackHandlerImpl {
  const listeners = createListeners(source, () => BackHandler.exitApp());
  const BackHandler: BackHandlerImpl = {
    exitApp(): void {
      source.exitApp();
    },
    addEventListener(
      eventName: BackPressEventName,
      handler: BackPressHandler,
    ): {remove: () => void, ...} {
      listeners.add(handler);
      return {remove: (): void => listeners.remove(handler)};
    },
  };
  return BackHandler;
}

/**
 * `createBackHandler`, plus the `removeEventListener` method that Windows'
 * `BackHandler` has always had; subscriptions remove through it.
 */
export function createBackHandlerWithRemoveEventListener(
  source: BackPressSource,
): BackHandlerWithRemoveEventListenerImpl {
  const listeners = createListeners(source, () => BackHandler.exitApp());
  const BackHandler: BackHandlerWithRemoveEventListenerImpl = {
    exitApp(): void {
      source.exitApp();
    },
    addEventListener(
      eventName: BackPressEventName,
      handler: BackPressHandler,
    ): {remove: () => void, ...} {
      listeners.add(handler);
      return {
        remove: (): void => BackHandler.removeEventListener(eventName, handler),
      };
    },
    removeEventListener(
      _eventName: BackPressEventName,
      handler: BackPressHandler,
    ): void {
      listeners.remove(handler);
    },
  };
  return BackHandler;
}
