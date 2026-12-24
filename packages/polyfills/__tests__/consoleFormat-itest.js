/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @format
 */

// What console.log sends to the native logger: a single string as is, anything
// else formatted by the polyfill's `inspect`.
const CASES: ReadonlyArray<[string, () => ReadonlyArray<unknown>, string]> = [
  ['a single string is passed through', () => ['it\'s "x"'], 'it\'s "x"'],
  [
    'plain strings are quoted',
    () => ['row', 'plain text ~[]{}'],
    "'row', 'plain text ~[]{}'",
  ],
  [
    'the first and last printable characters',
    () => ['a', ' ', '~', '!'],
    "'a', ' ', '~', '!'",
  ],
  [
    'quotes and backslashes are escaped',
    () => ['a', "it's", 'say "hi"', 'back\\slash'],
    "'a', 'it\\'s', 'say \"hi\"', 'back\\\\slash'",
  ],
  [
    'control characters are escaped',
    () => ['a', 'tab\there\nline', '\u007f', '\u001b[31mred'],
    "'a', 'tab\\there\\nline', '\u007f', '\\u001b[31mred'",
  ],
  [
    'non-ASCII strings',
    () => ['a', 'na\u00efve \u65e5\u672c', '\u2028', ''],
    "'a', 'na\u00efve \u65e5\u672c', '\u2028', ''",
  ],
  [
    'numbers, booleans and empty values',
    () => ['row', 1, -0.5, true, null, undefined],
    "'row', 1, -0.5, true, null, undefined",
  ],
  [
    'identifier and other object keys',
    () => [
      {
        a: 1,
        _b2: 'x',
        'c-d': 2,
        '1e': 3,
        '': 4,
        '\u00e9-x': 5,
        "q'k": 6,
        'q"k': 7,
      },
    ],
    "{ a: 1,\n  _b2: 'x',\n  'c-d': 2,\n  '1e': 3,\n  '': 4,\n  '\u00e9-x': 5,\n  'q\\'k': 6,\n  'q\"k': 7 }",
  ],
  [
    'arrays with holes and extra properties',
    () => {
      const arr = [1];
      arr[2] = 3;
      Object.defineProperty(arr, 'extra', {value: 'x', enumerable: true});
      return [arr];
    },
    "[ 1, , 3, extra: 'x' ]",
  ],
  [
    'getters and circular references',
    () => {
      const o = {name: 'n'};
      Object.defineProperty(o, 'value', {get: () => 1, enumerable: true});
      Object.defineProperty(o, 'self', {value: o, enumerable: true});
      return [o];
    },
    "{ name: 'n', value: [Getter], self: [Circular] }",
  ],
  [
    'nesting past the depth limit',
    () => [{a: {b: {c: {d: {e: {f: {g: {h: {i: {j: {k: {l: 1}}}}}}}}}}}}],
    '{ a: { b: { c: { d: { e: { f: { g: { h: { i: { j: { k: [Object] } } } } } } } } } } }',
  ],
  [
    'an object just under the line length limit',
    () => [{abcdefghij: 'abcdefghijklmnopqrstuvwxyz', k: 'abcdefghijklm'}],
    "{ abcdefghij: 'abcdefghijklmnopqrstuvwxyz', k: 'abcdefghijklm' }",
  ],
  [
    'an object just over the line length limit',
    () => [{abcdefghij: 'abcdefghijklmnopqrstuvwxyz', k: 'abcdefghijklmn'}],
    "{ abcdefghij: 'abcdefghijklmnopqrstuvwxyz',\n  k: 'abcdefghijklmn' }",
  ],
  [
    'long arrays are broken over lines',
    () => [{list: Array(12).fill('item')}],
    "{ list: \n   [ 'item',\n     'item',\n     'item',\n     'item',\n     'item',\n     'item',\n     'item',\n     'item',\n     'item',\n     'item',\n     'item',\n     'item' ] }",
  ],
  [
    'color codes in an error message do not count towards line length',
    () => [[new Error('\u001b[31m' + 'x'.repeat(40) + '\u001b[39m'), 'y']],
    "[ [Error: \u001b[31mxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx\u001b[39m], 'y' ]",
  ],
  [
    'color codes in a function name do not count towards line length',
    () => {
      const f = function () {};
      Object.defineProperty(f, 'name', {
        value: '\u001b[31m' + 'f'.repeat(40) + '\u001b[39m',
      });
      return [[f, 'y']];
    },
    "[ [Function: \u001b[31mffffffffffffffffffffffffffffffffffffffff\u001b[39m], 'y' ]",
  ],
];

describe('console.log formatting', () => {
  let logFn: JestMockFn<Array<unknown>, void>;

  beforeEach(() => {
    logFn = jest
      .spyOn(global, 'nativeLoggingHook')
      .mockImplementation(() => {});
  });

  afterEach(() => jest.restoreAllMocks());

  for (const [description, args, expected] of CASES) {
    it(description, () => {
      console.log(...args());

      expect(logFn).toHaveBeenCalledTimes(1);
      expect(logFn.mock.lastCall[0]).toBe(expected);
    });
  }
});
