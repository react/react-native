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

// $FlowExpectedError[untyped-import] - Preset is untyped
const preset = require('../index');
const babel = require('@babel/core');
const vm = require('node:vm');

const JS_SRC = `
import defer * as ns from './dep';
export function read() {
  return ns.value;
}
export function escape() {
  return ns;
}
`;

// Type-only imports of the deferred module are removed, so they must not make
// it eager.
const TS_SRC = `
import defer * as ns from './dep';
import type {Value} from './dep';
import {type Namespace} from './dep';
export function read(): Value {
  return ns.value;
}
export function escape(): Namespace {
  return ns;
}
`;

function transform(
  filename: string,
  src: string,
  {experimentalImportSupport}: {experimentalImportSupport: boolean},
): string {
  const result = babel.transformSync(src, {
    babelrc: false,
    caller: {name: 'test', experimentalImportSupport},
    compact: false,
    configFile: false,
    filename,
    presets: [[preset, {dev: false, enableBabelRuntime: false}]],
    sourceMaps: false,
  });
  const code = result?.code;
  if (code == null) {
    throw new Error('Expected the transform to produce code');
  }
  return code;
}

// Evaluates the transformed module, recording when './dep' is evaluated.
function evaluate(code: string): {
  events: Array<string>,
  exports: {read: () => unknown, escape: () => {value: unknown}},
} {
  const events: Array<string> = [];
  const module = {exports: {} as $FlowFixMe};
  vm.runInNewContext(code, {
    exports: module.exports,
    module,
    Proxy,
    Reflect,
    require: (id: string) => {
      events.push(`evaluate ${id}`);
      return {value: 'dep value'};
    },
  });
  return {events, exports: module.exports};
}

describe.each([
  ['/app/src/App.js', JS_SRC],
  ['/app/src/App.ts', TS_SRC],
  ['/app/src/App.tsx', TS_SRC],
])('import defer in %s', (filename, src) => {
  test('is left to a caller that lowers imports itself', () => {
    expect(transform(filename, src, {experimentalImportSupport: true})).toMatch(
      /^import defer \* as ns from '\.\/dep';$/m,
    );
  });

  test('evaluates the module on first use when lowered to CommonJS', () => {
    const {events, exports} = evaluate(
      transform(filename, src, {experimentalImportSupport: false}),
    );
    expect(events).toEqual([]);

    expect(exports.read()).toBe('dep value');
    expect(events).toEqual(['evaluate ./dep']);
  });

  test('evaluates an escaped namespace on first property access', () => {
    const {events, exports} = evaluate(
      transform(filename, src, {experimentalImportSupport: false}),
    );
    const namespace = exports.escape();
    expect(events).toEqual([]);

    expect(namespace.value).toBe('dep value');
    expect(events).toEqual(['evaluate ./dep']);
  });
});
