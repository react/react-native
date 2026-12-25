/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @format
 */

import createEach from '../../../runtime/each';

const logs: Array<string> = [];

afterAll(() => {
  expect(logs).toEqual([
    'test 1 + 1 = 2',
    'test 2 + 3 = 5',
    'it 1',
    'it 2',
    'template 1 2',
    'describe first',
    'describe second',
  ]);
});

test.each([
  [1, 1, 2],
  [2, 3, 5],
])('%i + %i = %i', (a, b, sum) => {
  logs.push(`test ${a} + ${b} = ${sum}`);
});

it.each([1, 2])('value %i', value => {
  logs.push(`it ${value}`);
});

it.each`
  value | doubled
  ${1}  | ${2}
`('doubles $value', ({value, doubled}) => {
  logs.push(`template ${value} ${doubled}`);
});

describe.each([{name: 'first'}, {name: 'second'}])('$name', ({name}) => {
  it('runs', () => {
    logs.push(`describe ${name}`);
  });
});

function declareEmptyTable(
  declare: (title: string, implementation: () => unknown) => void,
): void {
  createEach(declare)([])('empty', () => {});
}

test('prints an object under %s with the toString its code defines, and otherwise as %p does', () => {
  const titles: Array<string> = [];
  createEach(title => {
    titles.push(title);
  })([[{toString: () => 'defined'}, {a: 1}]])('%s %s', () => {});
  expect(titles).toEqual(['defined {"a": 1}']);
});

test('fails a table it cannot read with its message, from the function that declared it', () => {
  let failingTest: () => unknown = () => {};
  declareEmptyTable((title, implementation) => {
    failingTest = implementation;
  });
  let thrown: unknown;
  try {
    failingTest();
  } catch (error: unknown) {
    thrown = error;
  }
  expect(thrown instanceof Error ? thrown.stack : thrown).toMatch(
    /^Error: Error: `\.each` called with an empty Array of table data\.\n+ +at declareEmptyTable\b/,
  );
});
