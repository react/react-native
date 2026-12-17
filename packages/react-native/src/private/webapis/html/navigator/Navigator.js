/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @format
 */

import setWebInterfaceToStringTag from '../../webidl/setWebInterfaceToStringTag';
import withIllegalConstructor from '../../webidl/withIllegalConstructor';

class Navigator {
  product: 'ReactNative' = 'ReactNative';
}

setWebInterfaceToStringTag(Navigator.prototype, 'Navigator');

let userAgent: string | undefined;

Object.defineProperty(Navigator.prototype, 'userAgent', {
  configurable: true,
  enumerable: true,
  get: () => (userAgent ??= getUserAgent()),
  // Keep legacy assignment working until a future breaking release.
  set: function (this: unknown, value: unknown): void {
    if (
      this == null ||
      (typeof this !== 'object' && typeof this !== 'function')
    ) {
      throw new TypeError('Invalid Navigator receiver');
    }
    Object.defineProperty(this, 'userAgent', {
      configurable: true,
      enumerable: true,
      writable: true,
      value,
    });

    if (__DEV__) {
      const warnOnce =
        require('../../../../../Libraries/Utilities/warnOnce').default;
      warnOnce(
        'navigator-userAgent-assignment',
        'Direct assignment to navigator.userAgent is deprecated and will stop working in a future React Native release. ' +
          "To override it, use Object.defineProperty(navigator, 'userAgent', {configurable: true, value: customValue}) instead.",
      );
    }
  },
});

// Native networking retains its platform-specific HTTP User-Agent defaults.
function getUserAgent(): string {
  const ReactNativeVersion =
    require('../../../../../Libraries/Core/ReactNativeVersion').default;
  return `ReactNative/${ReactNativeVersion.getVersionString()}`;
}

export function createNavigator(): Navigator {
  return new Navigator();
}

export default withIllegalConstructor(Navigator) as typeof Navigator;
