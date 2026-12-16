/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @format
 */

const {
  polyfillGlobal,
} = require('../../../Libraries/Utilities/PolyfillFunctions');

if (__DEV__) {
  if (typeof global.Promise !== 'function') {
    console.error('Promise should exist before setting up timers.');
  }
}

// In bridgeless mode, timers are host functions installed from C++.
polyfillGlobal(
  'queueMicrotask',
  () =>
    require('../webapis/microtasks/specs/NativeMicrotasks').default
      .queueMicrotask,
);

// Shim the immediate APIs via `queueMicrotask` for backward compatibility.
polyfillGlobal(
  'setImmediate',
  () => require('../../../Libraries/Core/Timers/immediateShim').setImmediate,
);
polyfillGlobal(
  'clearImmediate',
  () => require('../../../Libraries/Core/Timers/immediateShim').clearImmediate,
);

polyfillGlobal(
  'requestIdleCallback',
  () =>
    require('../webapis/idlecallbacks/specs/NativeIdleCallbacks').default
      .requestIdleCallback,
);
polyfillGlobal(
  'cancelIdleCallback',
  () =>
    require('../webapis/idlecallbacks/specs/NativeIdleCallbacks').default
      .cancelIdleCallback,
);
