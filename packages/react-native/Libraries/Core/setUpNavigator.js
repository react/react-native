/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @format
 */

'use strict';

import defineLazyObjectProperty from '../Utilities/defineLazyObjectProperty';
import {polyfillGlobal} from '../Utilities/PolyfillFunctions';

defineLazyObjectProperty(globalThis, 'navigator', {
  get: () =>
    require('../../src/private/webapis/html/navigator/Navigator').createNavigator(),
  writable: false,
});

polyfillGlobal(
  'Navigator',
  () => require('../../src/private/webapis/html/navigator/Navigator').default,
);
