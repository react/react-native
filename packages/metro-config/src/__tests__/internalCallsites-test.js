/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @format
 */

const INTERNAL_CALLSITES_PATTERNS = require('../internalCallsites.json');

const internalCallsites = new RegExp(INTERNAL_CALLSITES_PATTERNS.join('|'));

describe('internalCallsites', () => {
  test.each([
    '/app/node_modules/react/cjs/react-jsx-dev-runtime.development.js',
    '/app/node_modules/react/cjs/react-jsx-runtime.development.js',
    '/app/node_modules/react/cjs/react.development.js',
  ])('matches the React frame %s', file => {
    expect(internalCallsites.test(file)).toBe(true);
  });

  test.each([
    '/app/App.js',
    '/app/src/react/Button.js',
    '/app/node_modules/react-native-foo/index.js',
    '/app/node_modules/preact/dist/preact.js',
  ])('does not match %s', file => {
    expect(internalCallsites.test(file)).toBe(false);
  });
});
