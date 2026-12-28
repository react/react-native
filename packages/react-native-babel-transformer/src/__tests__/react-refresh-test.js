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

const generate = require('@babel/generator').default;
const path = require('node:path');

const PROJECT_ROOT = path.sep === '/' ? '/my/project' : 'C:\\my\\project';

// `Inner` uses a hook and isn't exported. `Outer` is exported.
const SRC = `
import {useState} from 'react';
function Inner() {
  const [n] = useState(0);
  return n;
}
export default function Outer() {
  return <Inner />;
}
`;

// The transformer memoizes its resolved Babel config in a module-level
// closure, so a fresh module instance is required for every distinct config.
beforeEach(() => {
  jest.resetModules();
});

function transformToCode({dev, hot}: {dev: boolean, hot?: boolean}): string {
  const {transform} = require('../index.js');
  const {ast} = transform({
    filename: path.join(PROJECT_ROOT, 'App.js'),
    src: SRC,
    plugins: [],
    options: {
      dev,
      enableBabelRuntime: false,
      enableBabelRCLookup: false,
      globalPrefix: '__metro__',
      ...(hot != null ? {hot} : null),
      minify: false,
      platform: 'ios',
      publicPath: 'test',
      projectRoot: PROJECT_ROOT,
    },
  });
  return generate(ast).code;
}

test('registers components and hook signatures for Fast Refresh in development', () => {
  // Metro passes no `hot` option.
  const code = transformToCode({dev: true});
  // Both components are registered, including the one that isn't exported,
  // and the hook is signed.
  expect(code).toMatch(/\$RefreshReg\$\(\w+, "Inner"\)/);
  expect(code).toMatch(/\$RefreshReg\$\(\w+, "Outer"\)/);
  expect(code).toContain('$RefreshSig$()');
});

test.each([
  ['in production', false, undefined],
  ['with hot: false', true, false],
])('does not add the Fast Refresh transform %s', (_name, dev, hot) => {
  const code = transformToCode({dev, hot});
  expect(code).not.toContain('$RefreshReg$');
  expect(code).not.toContain('$RefreshSig$');
});
