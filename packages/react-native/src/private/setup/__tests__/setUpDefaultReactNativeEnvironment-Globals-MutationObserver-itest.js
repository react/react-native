/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @fantom_flags enableMutationObserverByDefault:*
 * @flow strict-local
 * @format
 * @oncall react_native
 */

import '@react-native/fantom/src/setUpDefaultReactNativeEnvironment';

import {ReactNativeFeatureFlags} from 'react-native/react-private-interface';

declare var MutationRecord: unknown;

// TODO: Merge into `setUpDefaultReactNativeEnvironment-Globals-itest.js` once
// the `enableMutationObserverByDefault` feature flag is cleaned up and the
// MutationObserver globals are exposed unconditionally.
describe('setUpDefaultReactNativeEnvironment (MutationObserver globals)', () => {
  if (ReactNativeFeatureFlags.enableMutationObserverByDefault()) {
    describe('when enableMutationObserverByDefault is enabled', () => {
      it('should define the Web interface brands on their prototypes', () => {
        for (const [name, constructor] of Object.entries({
          MutationObserver,
          MutationRecord,
        })) {
          const prototype = Object.getOwnPropertyDescriptor(
            constructor,
            'prototype',
          )?.value;
          expect(
            Object.getOwnPropertyDescriptor(prototype, Symbol.toStringTag),
          ).toEqual({
            configurable: true,
            enumerable: false,
            value: name,
            writable: false,
          });
        }
      });

      it('should provide MutationObserver', () => {
        expect(typeof MutationObserver).toBe('function');
      });

      it('should provide MutationRecord', () => {
        expect(typeof MutationRecord).toBe('function');
        expect(
          Object.getOwnPropertyDescriptor(
            Object.getOwnPropertyDescriptor(MutationRecord, 'prototype')?.value,
            'constructor',
          )?.value,
        ).toBe(MutationRecord);
      });
    });
  } else {
    describe('when enableMutationObserverByDefault is disabled', () => {
      it('should not provide MutationObserver', () => {
        expect(typeof MutationObserver).toBe('undefined');
      });

      it('should not provide MutationRecord', () => {
        expect(typeof MutationRecord).toBe('undefined');
      });
    });
  }
});
