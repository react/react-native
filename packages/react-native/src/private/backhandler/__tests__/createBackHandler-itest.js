/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @format
 */

import '@react-native/fantom/src/setUpDefaultReactNativeEnvironment';

import type {BackPressHandler, BackPressSource} from '../createBackHandler';

import {HardwareBackPressEvent} from '../../../../Libraries/Utilities/HardwareBackPressEvent';
import createBackHandler, {
  createBackHandlerWithRemoveEventListener,
} from '../createBackHandler';

type NativeBackPress = ?{readonly timeStamp?: ?number, ...};
type Listeners = BackPressSource['listeners'];

function createTestSource(listeners: Listeners): {
  source: BackPressSource,
  press: (nativeEvent?: NativeBackPress) => void,
  exitApp: JestMockFn<ReadonlyArray<unknown>, unknown>,
  subscriptionCount: () => number,
} {
  const callbacks: Array<(nativeEvent: NativeBackPress) => void> = [];
  const exitApp = jest.fn();
  return {
    source: {
      subscribe: onBackPress => {
        callbacks.push(onBackPress);
      },
      exitApp,
      listeners,
    },
    press: (nativeEvent = {timeStamp: 100}) => {
      for (const callback of callbacks.slice()) {
        callback(nativeEvent);
      }
    },
    exitApp,
    subscriptionCount: () => callbacks.length,
  };
}

function recorder(calls: Array<string>) {
  return (
    name: string,
    result: boolean = false,
    effect?: () => void,
  ): BackPressHandler => {
    return () => {
      calls.push(name);
      effect?.();
      return result;
    };
  };
}

describe('createBackHandler', () => {
  const allListeners: ReadonlyArray<Listeners> = ['live', 'snapshot'];
  for (const listeners of allListeners) {
    describe(`with ${listeners} listeners`, () => {
      it('subscribes to the source once, when created', () => {
        const {source, subscriptionCount} = createTestSource(listeners);
        createBackHandler(source);
        expect(subscriptionCount()).toBe(1);
      });

      it('calls listeners last registered first', () => {
        const {source, press} = createTestSource(listeners);
        const backHandler = createBackHandler(source);
        const calls: Array<string> = [];
        const make = recorder(calls);
        backHandler.addEventListener('hardwareBackPress', make('A'));
        backHandler.addEventListener('hardwareBackPress', make('B'));
        backHandler.addEventListener('backPress', make('C'));

        press();

        expect(calls).toEqual(['C', 'B', 'A']);
      });

      it('stops at a listener that returns true and skips exitApp', () => {
        const {source, press, exitApp} = createTestSource(listeners);
        const backHandler = createBackHandler(source);
        const calls: Array<string> = [];
        const make = recorder(calls);
        backHandler.addEventListener('hardwareBackPress', make('A'));
        backHandler.addEventListener('hardwareBackPress', make('B', true));
        backHandler.addEventListener('hardwareBackPress', make('C'));

        press();

        expect(calls).toEqual(['C', 'B']);
        expect(exitApp).not.toHaveBeenCalled();
      });

      it('runs exitApp once for a press nobody consumes', () => {
        const {source, press, exitApp} = createTestSource(listeners);
        const backHandler = createBackHandler(source);
        press();
        expect(exitApp).toHaveBeenCalledTimes(1);

        backHandler.addEventListener('hardwareBackPress', () => false);
        press();
        expect(exitApp).toHaveBeenCalledTimes(2);
      });

      it('runs the source default action from exitApp()', () => {
        const {source, exitApp} = createTestSource(listeners);
        createBackHandler(source).exitApp();
        expect(exitApp).toHaveBeenCalledTimes(1);
      });

      it('registers a listener added twice once', () => {
        const {source, press} = createTestSource(listeners);
        const backHandler = createBackHandler(source);
        const calls: Array<string> = [];
        const make = recorder(calls);
        const a = make('A');
        backHandler.addEventListener('hardwareBackPress', a);
        backHandler.addEventListener('hardwareBackPress', make('B'));
        backHandler.addEventListener('hardwareBackPress', a);

        press();

        expect(calls).toEqual(['B', 'A']);
      });

      for (const which of [0, 1]) {
        it(`removes a listener through subscription ${which + 1} of 2`, () => {
          const {source, press, exitApp} = createTestSource(listeners);
          const backHandler = createBackHandler(source);
          const calls: Array<string> = [];
          const a = recorder(calls)('A', true);
          const subscriptions = [
            backHandler.addEventListener('hardwareBackPress', a),
            backHandler.addEventListener('hardwareBackPress', a),
          ];

          subscriptions[which].remove();
          subscriptions[which].remove();
          press();

          expect(calls).toEqual([]);
          expect(exitApp).toHaveBeenCalledTimes(1);
        });
      }

      it('removes a listener with removeEventListener', () => {
        const {source, press} = createTestSource(listeners);
        const backHandler = createBackHandlerWithRemoveEventListener(source);
        const calls: Array<string> = [];
        const a = recorder(calls)('A');
        backHandler.addEventListener('hardwareBackPress', a);

        backHandler.removeEventListener('hardwareBackPress', a);
        press();

        expect(calls).toEqual([]);
      });

      it('moves a listener added again after removal to the top', () => {
        const {source, press} = createTestSource(listeners);
        const backHandler = createBackHandler(source);
        const calls: Array<string> = [];
        const make = recorder(calls);
        const a = make('A');
        const subscription = backHandler.addEventListener(
          'hardwareBackPress',
          a,
        );
        backHandler.addEventListener('hardwareBackPress', make('B'));
        subscription.remove();
        backHandler.addEventListener('hardwareBackPress', a);

        press();

        expect(calls).toEqual(['A', 'B']);
      });

      it('calls a listener added during a press from the next press', () => {
        const {source, press} = createTestSource(listeners);
        const backHandler = createBackHandler(source);
        const calls: Array<string> = [];
        const make = recorder(calls);
        const d = make('D');
        backHandler.addEventListener('hardwareBackPress', make('A'));
        backHandler.addEventListener(
          'hardwareBackPress',
          make('B', false, () => {
            backHandler.addEventListener('hardwareBackPress', d);
          }),
        );

        press();
        press();

        expect(calls).toEqual(['B', 'A', 'D', 'B', 'A']);
      });

      it('lets a listener remove itself during a press', () => {
        const {source, press} = createTestSource(listeners);
        const backHandler = createBackHandler(source);
        const calls: Array<string> = [];
        const make = recorder(calls);
        backHandler.addEventListener('hardwareBackPress', make('A'));
        let subscription: ?{remove: () => void, ...} = null;
        const b = make('B', false, () => subscription?.remove());
        subscription = backHandler.addEventListener('hardwareBackPress', b);
        backHandler.addEventListener('hardwareBackPress', make('C'));

        press();
        press();

        expect(calls).toEqual(['C', 'B', 'A', 'C', 'A']);
      });

      it('stops the press and skips exitApp when a listener throws', () => {
        const {source, press, exitApp} = createTestSource(listeners);
        const backHandler = createBackHandler(source);
        const calls: Array<string> = [];
        const make = recorder(calls);
        backHandler.addEventListener('hardwareBackPress', make('A'));
        backHandler.addEventListener(
          'hardwareBackPress',
          make('B', false, () => {
            throw new Error('listener failed');
          }),
        );

        expect(() => press()).toThrow('listener failed');
        expect(calls).toEqual(['B']);
        expect(exitApp).not.toHaveBeenCalled();
      });

      it('passes the native timestamp, or the time of the press', () => {
        const {source, press} = createTestSource(listeners);
        const backHandler = createBackHandler(source);
        const events: Array<HardwareBackPressEvent> = [];
        backHandler.addEventListener('hardwareBackPress', event => {
          events.push(event);
          return true;
        });

        press({timeStamp: 42});
        press({timeStamp: 0});
        const before = performance.now();
        press(null);
        const after = performance.now();

        expect(events.map(event => event.type)).toEqual([
          'hardwareBackPress',
          'hardwareBackPress',
          'hardwareBackPress',
        ]);
        expect(events[0]).toBeInstanceOf(HardwareBackPressEvent);
        expect(events[0].timeStamp).toBe(42);
        expect(events[1].timeStamp).toBe(0);
        expect(events[2].timeStamp).toBeGreaterThanOrEqual(before);
        expect(events[2].timeStamp).toBeLessThanOrEqual(after);
      });
    });
  }

  describe('removing an earlier listener during a press', () => {
    function pressTwiceRemovingB(
      listeners: Listeners,
    ): [Array<string>, Array<string>] {
      const {source, press} = createTestSource(listeners);
      const backHandler = createBackHandler(source);
      const calls: Array<string> = [];
      const make = recorder(calls);
      backHandler.addEventListener('hardwareBackPress', make('A'));
      const b = backHandler.addEventListener('hardwareBackPress', make('B'));
      backHandler.addEventListener(
        'hardwareBackPress',
        make('C', false, () => b.remove()),
      );
      press();
      const first = calls.splice(0);
      press();
      return [first, calls];
    }

    it('applies to the press under way with live listeners', () => {
      // The live list shifts under the loop, so C runs again and B is skipped,
      // as BackHandler on Android and Windows always did.
      expect(pressTwiceRemovingB('live')).toEqual([
        ['C', 'C', 'A'],
        ['C', 'A'],
      ]);
    });

    it('applies from the next press with snapshot listeners', () => {
      expect(pressTwiceRemovingB('snapshot')).toEqual([
        ['C', 'B', 'A'],
        ['C', 'A'],
      ]);
    });
  });

  describe('calls through the object it returns', () => {
    it('runs a replaced exitApp for a press nobody consumes', () => {
      const {source, press, exitApp} = createTestSource('live');
      const backHandler = createBackHandler(source);
      const replacement = jest.fn();
      Object.defineProperty(backHandler, 'exitApp', {value: replacement});

      press();

      expect(replacement).toHaveBeenCalledTimes(1);
      expect(exitApp).not.toHaveBeenCalled();
    });

    it('removes through removeEventListener when it has one', () => {
      const {source, press} = createTestSource('live');
      const withRemove = createBackHandlerWithRemoveEventListener(source);
      const calls: Array<string> = [];
      const a = recorder(calls)('A', true);
      const subscription = withRemove.addEventListener('hardwareBackPress', a);
      const removeEventListener = jest.fn(withRemove.removeEventListener);
      Object.defineProperty(withRemove, 'removeEventListener', {
        value: removeEventListener,
      });

      subscription.remove();
      press();

      expect(removeEventListener).toHaveBeenCalledWith('hardwareBackPress', a);
      expect(calls).toEqual([]);
    });
  });

  describe('with an alternate source, like a TV remote Menu button', () => {
    // A host that reports remote keys and treats Menu as back, with no
    // native timestamp and no default action.
    function createRemoteSource(): {
      source: BackPressSource,
      key: (eventType: string) => void,
    } {
      const keyListeners: Array<(eventType: string) => void> = [];
      return {
        source: {
          subscribe: onBackPress => {
            keyListeners.push(eventType => {
              if (eventType === 'menu') {
                onBackPress(null);
              }
            });
          },
          exitApp: () => {},
          listeners: 'snapshot',
        },
        key: eventType => {
          for (const listener of keyListeners.slice()) {
            listener(eventType);
          }
        },
      };
    }

    it('dispatches only the keys the source treats as back', () => {
      const {source, key} = createRemoteSource();
      const backHandler = createBackHandler(source);
      const calls: Array<string> = [];
      backHandler.addEventListener(
        'hardwareBackPress',
        recorder(calls)('A', true),
      );

      key('select');
      expect(calls).toEqual([]);

      key('menu');
      expect(calls).toEqual(['A']);
    });

    it('uses the time of the press when the source has no timestamp', () => {
      const {source, key} = createRemoteSource();
      const backHandler = createBackHandler(source);
      let timeStamp: ?number = null;
      backHandler.addEventListener('hardwareBackPress', event => {
        timeStamp = event.timeStamp;
        return true;
      });

      const before = performance.now();
      key('menu');
      const after = performance.now();

      expect(timeStamp).toBeGreaterThanOrEqual(before);
      expect(timeStamp).toBeLessThanOrEqual(after);
    });
  });
});
