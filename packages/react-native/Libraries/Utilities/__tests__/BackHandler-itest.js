/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @fantom_flags enablePredictiveBackAndroid:*
 * @format
 */

import '@react-native/fantom/src/setUpDefaultReactNativeEnvironment';

import * as ReactNativeFeatureFlags from '../../../src/private/featureflags/ReactNativeFeatureFlags';
import {HardwareBackPressEvent} from '../HardwareBackPressEvent';
import {BackHandler, DeviceEventEmitter} from 'react-native';

type BackPressHandler = Parameters<typeof BackHandler.addEventListener>[1];
type HardwareBackPressEventType = Parameters<BackPressHandler>[0];

describe('BackHandler', () => {
  const subscriptions: Array<{remove: () => void, ...}> = [];

  afterEach(() => {
    for (const sub of subscriptions) {
      sub.remove();
    }
    subscriptions.length = 0;
  });

  it('calls handlers in reverse order (LIFO)', () => {
    const callOrder: Array<string> = [];
    const handler1 = (_event: HardwareBackPressEventType) => {
      callOrder.push('first');
      return false;
    };
    const handler2 = (_event: HardwareBackPressEventType) => {
      callOrder.push('second');
      return true;
    };

    subscriptions.push(
      BackHandler.addEventListener('hardwareBackPress', handler1),
    );
    subscriptions.push(
      BackHandler.addEventListener('hardwareBackPress', handler2),
    );

    DeviceEventEmitter.emit('hardwareBackPress', {timeStamp: 100});

    expect(callOrder).toEqual(['second']);
  });

  it('calls all handlers when none return true', () => {
    const callOrder: Array<string> = [];
    const handler1 = (_event: HardwareBackPressEventType) => {
      callOrder.push('first');
      return false;
    };
    const handler2 = (_event: HardwareBackPressEventType) => {
      callOrder.push('second');
      return false;
    };

    subscriptions.push(
      BackHandler.addEventListener('hardwareBackPress', handler1),
    );
    subscriptions.push(
      BackHandler.addEventListener('hardwareBackPress', handler2),
    );

    DeviceEventEmitter.emit('hardwareBackPress', {timeStamp: 100});

    expect(callOrder).toEqual(['second', 'first']);
  });

  it('passes HardwareBackPressEvent to handlers', () => {
    let receivedEvent: ?HardwareBackPressEventType = null;
    const handler = (event: HardwareBackPressEventType) => {
      receivedEvent = event;
      return true;
    };

    subscriptions.push(
      BackHandler.addEventListener('hardwareBackPress', handler),
    );

    DeviceEventEmitter.emit('hardwareBackPress', {timeStamp: 42});

    expect(receivedEvent).toBeInstanceOf(HardwareBackPressEvent);
  });

  it('event has native timestamp as timeStamp', () => {
    let receivedEvent: ?HardwareBackPressEventType = null;
    const handler = (event: HardwareBackPressEventType) => {
      receivedEvent = event;
      return true;
    };

    subscriptions.push(
      BackHandler.addEventListener('hardwareBackPress', handler),
    );

    DeviceEventEmitter.emit('hardwareBackPress', {timeStamp: 42});

    expect(receivedEvent?.timeStamp).toBe(42);
  });

  it('event falls back to performance.now() when no native timestamp', () => {
    let receivedEvent: ?HardwareBackPressEventType = null;
    const handler = (event: HardwareBackPressEventType) => {
      receivedEvent = event;
      return true;
    };

    subscriptions.push(
      BackHandler.addEventListener('hardwareBackPress', handler),
    );

    const before = performance.now();
    DeviceEventEmitter.emit('hardwareBackPress', null);
    const after = performance.now();

    const timeStamp = receivedEvent?.timeStamp;
    expect(timeStamp).not.toBeNull();
    if (timeStamp != null) {
      expect(timeStamp).toBeGreaterThanOrEqual(before);
      expect(timeStamp).toBeLessThanOrEqual(after);
    }
  });

  it('removes handler on subscription.remove()', () => {
    let called = false;
    const handler = (_event: HardwareBackPressEventType) => {
      called = true;
      return true;
    };

    const sub = BackHandler.addEventListener('hardwareBackPress', handler);
    sub.remove();

    DeviceEventEmitter.emit('hardwareBackPress', {timeStamp: 100});

    expect(called).toBe(false);
  });
});

// These cases cover the parts of the `intercept` option that are visible
// through the public API: it must not change which handlers run, or how often.
// The request BackHandler sends to native is covered by the next describe.
describe('BackHandler intercept option', () => {
  const subscriptions: Array<{remove: () => void, ...}> = [];

  afterEach(() => {
    for (const sub of subscriptions) {
      sub.remove();
    }
    subscriptions.length = 0;
  });

  it('calls a handler added with intercept', () => {
    let called = false;
    const handler = (_event: HardwareBackPressEventType) => {
      called = true;
      return true;
    };

    subscriptions.push(
      BackHandler.addEventListener('hardwareBackPress', handler, {
        intercept: true,
      }),
    );

    DeviceEventEmitter.emit('hardwareBackPress', {timeStamp: 100});

    expect(called).toBe(true);
  });

  it('keeps reverse order across listeners with and without intercept', () => {
    const callOrder: Array<string> = [];
    const handler1 = (_event: HardwareBackPressEventType) => {
      callOrder.push('first');
      return false;
    };
    const handler2 = (_event: HardwareBackPressEventType) => {
      callOrder.push('second');
      return false;
    };
    const handler3 = (_event: HardwareBackPressEventType) => {
      callOrder.push('third');
      return false;
    };

    subscriptions.push(
      BackHandler.addEventListener('hardwareBackPress', handler1, {
        intercept: true,
      }),
    );
    subscriptions.push(
      BackHandler.addEventListener('hardwareBackPress', handler2),
    );
    subscriptions.push(
      BackHandler.addEventListener('hardwareBackPress', handler3, {
        intercept: true,
      }),
    );

    DeviceEventEmitter.emit('hardwareBackPress', {timeStamp: 100});

    expect(callOrder).toEqual(['third', 'second', 'first']);
  });

  it('runs the same handlers after setInterceptEnabled', () => {
    const callOrder: Array<string> = [];
    const intercepting = BackHandler.addEventListener(
      'hardwareBackPress',
      (_event: HardwareBackPressEventType) => {
        callOrder.push('intercepting');
        return false;
      },
      {intercept: true},
    );
    const plain = BackHandler.addEventListener(
      'hardwareBackPress',
      (_event: HardwareBackPressEventType) => {
        callOrder.push('plain');
        return false;
      },
    );
    subscriptions.push(intercepting, plain);

    intercepting.setInterceptEnabled(false);
    plain.setInterceptEnabled(true);
    DeviceEventEmitter.emit('hardwareBackPress', {timeStamp: 100});

    intercepting.setInterceptEnabled(true);
    plain.setInterceptEnabled(false);
    DeviceEventEmitter.emit('hardwareBackPress', {timeStamp: 200});

    expect(callOrder).toEqual([
      'plain',
      'intercepting',
      'plain',
      'intercepting',
    ]);
  });

  it('does not bring back a removed listener on setInterceptEnabled', () => {
    let called = false;
    const subscription = BackHandler.addEventListener(
      'hardwareBackPress',
      (_event: HardwareBackPressEventType) => {
        called = true;
        return true;
      },
    );
    subscription.remove();

    subscription.setInterceptEnabled(true);
    DeviceEventEmitter.emit('hardwareBackPress', {timeStamp: 100});

    expect(called).toBe(false);
  });

  it('calls the same handler once when added twice', () => {
    let calls = 0;
    const handler = (_event: HardwareBackPressEventType) => {
      calls++;
      return false;
    };

    subscriptions.push(
      BackHandler.addEventListener('hardwareBackPress', handler),
    );
    subscriptions.push(
      BackHandler.addEventListener('hardwareBackPress', handler, {
        intercept: true,
      }),
    );

    DeviceEventEmitter.emit('hardwareBackPress', {timeStamp: 100});

    expect(calls).toBe(1);
  });
});

// Fantom has no DeviceEventManager native module, so the request BackHandler
// sends to native is observed by replacing the (real) spec module's export
// instead of using jest.mock. BackHandler reads the export on every call.
describe('BackHandler intercept request', () => {
  const spec = require('../../NativeModules/specs/NativeDeviceEventManager');
  const originalModule = spec.default;
  const subscriptions: Array<{remove: () => void, ...}> = [];

  let setInterceptEnabled: JestMockFn<[boolean], void>;
  let invokeDefaultBackPressHandler: JestMockFn<[], void>;

  function setNativeModule(module: typeof originalModule): void {
    // $FlowFixMe[cannot-write]
    spec.default = module;
  }

  beforeEach(() => {
    setInterceptEnabled = jest.fn();
    invokeDefaultBackPressHandler = jest.fn();
    setNativeModule({invokeDefaultBackPressHandler, setInterceptEnabled});
  });

  afterEach(() => {
    for (const sub of subscriptions) {
      sub.remove();
    }
    subscriptions.length = 0;
    setNativeModule(originalModule);
  });

  function add(
    handler: BackPressHandler,
    options?: {intercept?: boolean},
  ): ReturnType<typeof BackHandler.addEventListener> {
    const subscription = BackHandler.addEventListener(
      'hardwareBackPress',
      handler,
      options,
    );
    subscriptions.push(subscription);
    return subscription;
  }

  // The requests sent since `from`, as the values passed to native.
  function requestsSince(from: number): Array<boolean> {
    return setInterceptEnabled.mock.calls.slice(from).map(args => args[0]);
  }

  function pressBack(): void {
    DeviceEventEmitter.emit('hardwareBackPress', {timeStamp: 1});
  }

  it('survives a native build without the new method', () => {
    // Apps on a React Native version whose DeviceEventManager predates this
    // option still run this JavaScript. The spec types the method optional.
    setNativeModule({invokeDefaultBackPressHandler});
    const subscription = add(() => true, {intercept: true});

    expect(() => subscription.setInterceptEnabled(false)).not.toThrow();
    expect(() => subscription.remove()).not.toThrow();
  });

  if (ReactNativeFeatureFlags.enablePredictiveBackAndroid()) {
    it('does not ask for back while no listener passes the option', () => {
      add(() => true);

      expect(setInterceptEnabled).toHaveBeenLastCalledWith(false);
    });

    it('asks for back while a listener passes intercept: true', () => {
      add(() => true, {intercept: true});

      expect(setInterceptEnabled).toHaveBeenLastCalledWith(true);
    });

    it('stops asking only once the last listener that asked is gone', () => {
      const first = add(() => true, {intercept: true});
      const second = add(() => true, {intercept: true});

      first.remove();
      expect(setInterceptEnabled).toHaveBeenLastCalledWith(true);

      second.remove();
      expect(setInterceptEnabled).toHaveBeenLastCalledWith(false);
    });

    it('asks for back while at least one of several listeners asks', () => {
      add(() => true);
      const asking = add(() => true, {intercept: true});

      expect(setInterceptEnabled).toHaveBeenLastCalledWith(true);

      asking.remove();
      expect(setInterceptEnabled).toHaveBeenLastCalledWith(false);
    });

    it('re-sends the request on every listener change, so a lost native state is repaired', () => {
      // Native code (a navigation library, or another activity resuming) may
      // have changed the callback since JavaScript last asked. Re-sending the
      // same value is what brings it back in line.
      add(() => true, {intercept: true});
      const from = setInterceptEnabled.mock.calls.length;

      const unrelated = add(() => false);
      expect(requestsSince(from)).toEqual([true]);

      unrelated.remove();
      expect(setInterceptEnabled).toHaveBeenLastCalledWith(true);
    });

    it('applies setInterceptEnabled from the subscription', () => {
      const subscription = add(() => true);

      subscription.setInterceptEnabled(true);
      expect(setInterceptEnabled).toHaveBeenLastCalledWith(true);

      subscription.setInterceptEnabled(false);
      expect(setInterceptEnabled).toHaveBeenLastCalledWith(false);
    });

    it('does not let a removed listener ask for back again', () => {
      const subscription = add(() => true, {intercept: true});
      expect(setInterceptEnabled).toHaveBeenLastCalledWith(true);

      subscription.remove();
      // The removal re-counts the listeners that are left, so it says off.
      expect(setInterceptEnabled).toHaveBeenLastCalledWith(false);

      const from = setInterceptEnabled.mock.calls.length;
      subscription.setInterceptEnabled(true);

      // A dropped listener can't turn interception back on: the value still
      // comes from the listeners that remain, and no `true` is sent.
      expect(requestsSince(from).includes(true)).toBe(false);
    });

    it('reuses the listener when the same handler is added again', () => {
      const handler = () => true;
      add(handler, {intercept: true});
      // Adding the same handler again must not start a second request, and
      // without `intercept` it must not change the existing one.
      const second = add(handler);

      expect(setInterceptEnabled).toHaveBeenLastCalledWith(true);

      // Both subscriptions share one listener, so removing either one removes
      // the listener that asked for interception.
      second.remove();
      expect(setInterceptEnabled).toHaveBeenLastCalledWith(false);
    });

    it('sends one request per change, not one per listener asking', () => {
      add(() => true, {intercept: true});
      const from = setInterceptEnabled.mock.calls.length;

      add(() => true, {intercept: true});

      expect(requestsSince(from)).toEqual([true]);
    });

    it('does not exit the app when a listener handles the press', () => {
      // The dispatch loop has to stop at the listener that handled back. Losing
      // that return would run the listeners and then exit the app behind them.
      add(() => true, {intercept: true});

      pressBack();

      expect(invokeDefaultBackPressHandler).not.toHaveBeenCalled();
    });

    it('exits the app when no listener handles the press', () => {
      add(() => false, {intercept: true});

      pressBack();

      expect(invokeDefaultBackPressHandler).toHaveBeenCalledTimes(1);
    });

    // Deliberately not asserting what re-registering the same handler with an
    // explicit `intercept: false` does. That branch only changes anything when
    // the entry is reused, which is the shared-handler case listed under
    // Alternatives as a limitation of keying listeners by handler, so any test
    // of it would lock in that collision. The branch is therefore covered by
    // `true`, and intentionally not by `false`.

    it('keeps the other listeners when one subscription is removed twice', () => {
      // Removals arrive as pairs in real apps (an effect cleanup plus an
      // unmount cleanup, or a Strict Mode double invoke). The second call has
      // a stale index for its own entry, and dropping that guard would cut a
      // listener out that is still registered.
      let keepMeCalls = 0;
      const doomed = add(() => false, {intercept: true});
      add(() => {
        keepMeCalls++;
        return true;
      });

      doomed.remove();
      doomed.remove();

      pressBack();

      expect(keepMeCalls).toBe(1);
    });
  }

  if (!ReactNativeFeatureFlags.enablePredictiveBackAndroid()) {
    it('still asks when a listener passes intercept: true', () => {
      add(() => true, {intercept: true});

      expect(setInterceptEnabled).toHaveBeenLastCalledWith(true);
    });

    it('sends nothing while the flag is off and no listener asks', () => {
      // Apps on today's behaviour must not start getting a native call on every
      // listener change. Without this, the assertions below that look for the
      // absence of `true` would also pass on a module that sent nothing at all.
      add(() => true);
      add(() => false);

      expect(setInterceptEnabled).not.toHaveBeenCalled();
    });

    it('keeps counting the listeners while the flag is off', () => {
      const asking = add(() => true, {intercept: true});
      add(() => true);

      asking.remove();
      const from = setInterceptEnabled.mock.calls.length;

      // Whatever it sends while the flag is off, it must not claim back is
      // wanted after the last listener that wanted it is gone.
      add(() => true);
      expect(requestsSince(from).includes(true)).toBe(false);
    });
  }
});
