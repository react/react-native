/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @fantom_flags enableFlushSync:*
 * @flow strict-local
 * @format
 */

import '@react-native/fantom/src/setUpDefaultReactNativeEnvironment';

import type {HostInstance} from 'react-native';

import * as ReactNativeFeatureFlags from '../../../src/private/featureflags/ReactNativeFeatureFlags';
import * as Fantom from '@react-native/fantom';
import nullthrows from 'nullthrows';
import * as React from 'react';
import {createRef, startTransition, useLayoutEffect, useState} from 'react';
import {View, flushSync as maybeFlushSync} from 'react-native';

let log: Array<string> = [];
let setN: (n: number) => void = () => {};
const counterRef = createRef<HostInstance>();

type CounterProps = {onPointerUp?: () => void};

function Counter({onPointerUp}: CounterProps): React.Node {
  const [n, _setN] = useState(0);
  setN = _setN;
  log.push(`render:${n}`);
  useLayoutEffect(() => {
    log.push(`layout:${n}`);
  }, [n]);
  return <View ref={counterRef} onPointerUp={onPointerUp} />;
}

function renderCounter(props?: CounterProps): Fantom.Root {
  const root = Fantom.createRoot();
  Fantom.runTask(() => {
    root.render(<Counter {...props} />);
  });
  expect(log).toEqual(['render:0', 'layout:0']);
  log = [];
  return root;
}

describe('flushSync', () => {
  describe('when disabled', () => {
    (ReactNativeFeatureFlags.enableFlushSync() ? it.skip : it)(
      'is not exported',
      () => {
        expect(maybeFlushSync).toBe(undefined);
      },
    );
  });

  (ReactNativeFeatureFlags.enableFlushSync() ? describe : describe.skip)(
    'when enabled',
    () => {
      let flushSync: NonNullable<typeof maybeFlushSync>;
      beforeEach(() => {
        log = [];
        flushSync = nullthrows(maybeFlushSync);
      });

      it('is exported from react-native', () => {
        expect(typeof maybeFlushSync).toBe('function');
      });

      it('flushes updates synchronously before returning', () => {
        renderCounter();

        Fantom.runTask(() => {
          flushSync(() => setN(1));
          log.push('after');
        });

        expect(log).toEqual(['render:1', 'layout:1', 'after']);
      });

      it('without flushSync, updates are deferred', () => {
        renderCounter();

        Fantom.runTask(() => {
          setN(1);
          log.push('after');
        });

        expect(log).toEqual(['after', 'render:1', 'layout:1']);
      });

      it('opts out of transitions', () => {
        renderCounter();

        Fantom.runTask(() => {
          startTransition(() => {
            flushSync(() => setN(1));
            log.push('after');
          });
        });

        expect(log).toEqual(['render:1', 'layout:1', 'after']);
      });

      it("returns the callback's return value", () => {
        expect(flushSync(() => 42)).toBe(42);
        expect(flushSync()).toBe(undefined);
      });

      it('propagates errors from the callback and still flushes updates', () => {
        renderCounter();

        Fantom.runTask(() => {
          expect(() =>
            flushSync(() => {
              setN(1);
              throw new Error('boom');
            }),
          ).toThrow('boom');
          log.push('after');
        });

        expect(log).toEqual(['render:1', 'layout:1', 'after']);
      });

      it('flushes pending sync work when called without a callback', () => {
        renderCounter({
          onPointerUp: () => {
            setN(1);
            flushSync();
            log.push('after');
          },
        });

        Fantom.dispatchNativeEvent(
          nullthrows(counterRef.current),
          'onPointerUp',
          {x: 0, y: 0},
          {category: Fantom.NativeEventCategory.Discrete},
        );

        expect(log).toEqual(['render:1', 'layout:1', 'after']);
      });

      describe('when called during commit', () => {
        const originalConsoleError = console.error;

        afterEach(() => {
          Object.defineProperty(console, 'error', {
            value: originalConsoleError,
          });
        });

        it('warns and defers the update', () => {
          const consoleErrorSpy = jest.fn();
          Object.defineProperty(console, 'error', {value: consoleErrorSpy});

          let didFlush = false;
          function App(): React.Node {
            useLayoutEffect(() => {
              if (!didFlush) {
                didFlush = true;
                flushSync(() => setN(1));
                log.push('after');
              }
            });
            return <Counter />;
          }

          const root = Fantom.createRoot();
          Fantom.runTask(() => {
            root.render(<App />);
          });

          expect(log).toEqual([
            'render:0',
            'layout:0',
            'after',
            'render:1',
            'layout:1',
          ]);
          if (__DEV__) {
            expect(consoleErrorSpy).toHaveBeenCalledTimes(1);
            expect(consoleErrorSpy.mock.calls[0][0]).toBe(
              'flushSync was called from inside a lifecycle method. React ' +
                'cannot flush when React is already rendering. Consider moving ' +
                'this call to a scheduler task or micro task.',
            );
          } else {
            expect(consoleErrorSpy).not.toHaveBeenCalled();
          }
        });
      });
    },
  );
});
