/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @format
 */

const jestExpect = expect;
const jestRuntime = jest;
const globalNames = [
  'describe',
  'fdescribe',
  'xdescribe',
  'it',
  'fit',
  'xit',
  'test',
  'xtest',
  'afterAll',
  'afterEach',
  'beforeAll',
  'beforeEach',
  'expect',
  'jest',
  '$$RunTests$$',
];
let descriptors: Map<string, PropertyDescriptor | void>;

jest.mock('../expect', () => () => {});
jest.mock('../patchWeakRef', () => () => {});
jest.mock(
  '../../../../packages/react-native/src/private/testing/fantom/specs/NativeFantom',
  () => ({
    __esModule: true,
    default: {
      validateEmptyMessageQueue: jest.fn(),
      reportTestSuiteResultsJSON: jest.fn(),
    },
  }),
);

beforeEach(() => {
  descriptors = new Map(
    globalNames.map(name => [
      name,
      Object.getOwnPropertyDescriptor(global, name),
    ]),
  );
  jestRuntime.resetModules();
});

afterEach(() => {
  for (const [name, descriptor] of descriptors) {
    if (descriptor == null) {
      delete global[name];
    } else {
      Object.defineProperty(global, name, descriptor);
    }
  }
});

function suiteReport() {
  const NativeFantom =
    require('../../../../packages/react-native/src/private/testing/fantom/specs/NativeFantom').default;
  let report;
  jestRuntime
    .spyOn(NativeFantom, 'reportTestSuiteResultsJSON')
    .mockImplementation(json => {
      report = JSON.parse(json);
    });
  global.$$RunTests$$();
  return report;
}

function results() {
  return suiteReport()?.testResults ?? [];
}

it('runs teardown after a failed test before running the next test', () => {
  const {registerTest} = require('../setup');
  const events = [];
  registerTest(
    () => {
      beforeEach(() => {
        events.push('setup');
      });
      afterEach(() => {
        events.push('teardown');
      });
      it('fails', () => {
        events.push('failed test');
        throw new Error('assertion failed');
      });
      it('passes', () => {
        events.push('next test');
      });
    },
    {data: {}, updateSnapshot: 'none'},
  );
  const [failed, passed] = results();
  jestExpect(failed.status).toBe('failed');
  jestExpect(failed.failureMessages[0]).toContain('assertion failed');
  jestExpect(passed.status).toBe('passed');
  jestExpect(events).toEqual([
    'setup',
    'failed test',
    'teardown',
    'setup',
    'next test',
    'teardown',
  ]);
});

for (const nonErrorPosition of ['test', 'teardown']) {
  it(`keeps error details aligned when ${nonErrorPosition} throws a non-Error value`, () => {
    const {registerTest} = require('../setup');
    const error = new Error('ordinary error');
    const errors =
      nonErrorPosition === 'test'
        ? ['non-error failure', error]
        : [error, 'non-error failure'];
    registerTest(
      () => {
        afterEach(() => {
          throw errors[1];
        });
        it(`fails with non-Error in ${nonErrorPosition}`, () => {
          throw errors[0];
        });
      },
      {data: {}, updateSnapshot: 'none'},
    );
    const [failed] = results();
    const nonErrorIndex = nonErrorPosition === 'test' ? 0 : 1;
    const errorIndex = 1 - nonErrorIndex;
    jestExpect(failed.failureMessages.length).toBe(2);
    jestExpect(failed.failureDetails.length).toBe(2);
    jestExpect(failed.failureDetails[nonErrorIndex]).toBe(null);
    jestExpect(failed.failureDetails[errorIndex].message).toBe(
      'ordinary error',
    );
    jestExpect(failed.failureMessages[nonErrorIndex]).toContain(
      'non-error failure',
    );
    jestExpect(failed.failureMessages[errorIndex]).toContain('ordinary error');
  });
}

it('runs teardown after a failed setup and retains both errors', () => {
  const {registerTest} = require('../setup');
  registerTest(
    () => {
      beforeEach(() => {
        throw new Error('setup failed');
      });
      afterEach(() => {
        throw new Error('teardown failed');
      });
      it('does not run', () => {
        throw new Error('test should not run');
      });
    },
    {data: {}, updateSnapshot: 'none'},
  );
  const [failed] = results();
  jestExpect(failed.status).toBe('failed');
  jestExpect(failed.failureDetails[0].message).toBe('setup failed');
  jestExpect(failed.failureDetails[1].message).toBe('teardown failed');
});

it('preserves screenshot text errors alongside preview errors and teardown failures', () => {
  const {registerTest} = require('../setup');
  const {ScreenshotSnapshotError} = require('../snapshotContext');
  registerTest(
    () => {
      afterEach(() => {
        throw new Error('teardown failed');
      });
      it('fails screenshot assertion', () => {
        throw new ScreenshotSnapshotError(
          'Expected old-hash, received new-hash',
          'Expected to match screenshot snapshot.',
        );
      });
    },
    {data: {}, updateSnapshot: 'none'},
  );
  const [failed] = results();
  jestExpect(failed.failureMessages[0]).toContain('old-hash');
  jestExpect(failed.failureDetails[0].message).toContain('old-hash');
  jestExpect(failed.screenshotFailureMessages[0]).toContain(
    'Expected to match screenshot snapshot.',
  );
  jestExpect(failed.screenshotFailureMessages[0]).not.toContain('old-hash');
  jestExpect(failed.screenshotFailureMessages[1]).toBe(null);
});

for (const screenshotPosition of ['test', 'teardown']) {
  it(`keeps failure indexes aligned when the screenshot fails in ${screenshotPosition}`, () => {
    const {registerTest} = require('../setup');
    const {ScreenshotSnapshotError} = require('../snapshotContext');
    const screenshotError = new ScreenshotSnapshotError(
      'Expected old-hash, received new-hash',
      'Expected to match screenshot snapshot.',
    );
    const errors =
      screenshotPosition === 'test'
        ? [screenshotError, 'non-error failure']
        : ['non-error failure', screenshotError];
    registerTest(
      () => {
        afterEach(() => {
          throw errors[1];
        });
        it(`fails with screenshot in ${screenshotPosition}`, () => {
          throw errors[0];
        });
      },
      {data: {}, updateSnapshot: 'none'},
    );
    const [failed] = results();
    const screenshotIndex = screenshotPosition === 'test' ? 0 : 1;
    const nonErrorIndex = 1 - screenshotIndex;
    jestExpect(failed.failureDetails.length).toBe(2);
    jestExpect(failed.failureDetails[nonErrorIndex]).toBe(null);
    jestExpect(failed.failureDetails[screenshotIndex].message).toContain(
      'old-hash',
    );
    jestExpect(failed.screenshotFailureMessages[screenshotIndex]).toContain(
      'Expected to match screenshot snapshot.',
    );
    jestExpect(failed.screenshotFailureMessages[screenshotIndex]).not.toContain(
      'old-hash',
    );
    jestExpect(failed.screenshotFailureMessages[nonErrorIndex]).toBe(null);
    jestExpect(failed.failureMessages[nonErrorIndex]).toContain(
      'non-error failure',
    );
  });
}

it('declares a test per row of an array table, spreading its values and formatting the title', () => {
  const {registerTest} = require('../setup');
  const calls = [];
  registerTest(
    () => {
      it.each([
        [1, 1, 2],
        [2, 3, 5],
      ])('%i + %i = %i (row %# of %$)', (a, b, sum) => {
        calls.push([a, b, sum]);
      });
      test.each([-0, 'a%b'])('%d %s %%', value => {
        calls.push([value]);
      });
    },
    {data: {}, updateSnapshot: 'none'},
  );
  jestExpect(results().map(result => [result.title, result.status])).toEqual([
    ['1 + 1 = 2 (row 0 of 1)', 'passed'],
    ['2 + 3 = 5 (row 1 of 2)', 'passed'],
    ['-0 %s %', 'passed'],
    ['NaN %s %', 'passed'],
  ]);
  jestExpect(calls).toEqual([[1, 1, 2], [2, 3, 5], [-0], ['a%b']]);
});

it('formats every value placeholder', () => {
  const {registerTest} = require('../setup');
  registerTest(
    () => {
      it.each([[{a: [1]}, {b: 2}, 'text', 10n, 1.5, '42px', 3.7]])(
        '%p %j %s %d %f %i %i',
        () => {},
      );
      it.each([[{a: 1}, [2], {b: 3}, '%s', 'x']])('%o %O %s %s %s', () => {});
    },
    {data: {}, updateSnapshot: 'none'},
  );
  jestExpect(results().map(result => result.title)).toEqual([
    '{"a": [Array]} {"b":2} text 10n 1.5 42 3',
    '{"a": 1} [2] {"b": 3} %s x',
  ]);
});

it('formats %i and %s as jest-each does, and keeps a placeholder a printed value holds', () => {
  const {registerTest} = require('../setup');
  registerTest(
    () => {
      it.each([['0x1A', {toString: () => '(1, 2)'}, {unit: '%d'}, 5]])(
        'code %i moves to %s at %p costs %d',
        () => {},
      );
    },
    {data: {}, updateSnapshot: 'none'},
  );
  jestExpect(results().map(result => result.title)).toEqual([
    'code 26 moves to (1, 2) at {"unit": "%d"} costs 5',
  ]);
});

it('leaves a %c and a second %# in the title as written', () => {
  const {registerTest} = require('../setup');
  registerTest(
    () => {
      it.each([['x']])('%c %s', () => {});
      it.each([['x']])('%# %#', () => {});
    },
    {data: {}, updateSnapshot: 'none'},
  );
  jestExpect(results().map(result => result.title)).toEqual(['%c x', '0 %#']);
});

it('interpolates the fields of an object table into the title', () => {
  const {registerTest} = require('../setup');
  const rows = [];
  registerTest(
    () => {
      describe.each([
        {name: 'first', nested: {value: 1}, component: function Banner() {}},
        {name: 'second', nested: {value: 2}, component: function Card() {}},
      ])(
        '$name ($name.length, $component.name, $nested.value, $nested, row $#)',
        row => {
          it('runs', () => {
            rows.push(row.name);
          });
        },
      );
    },
    {data: {}, updateSnapshot: 'none'},
  );
  jestExpect(
    results().map(result => [result.ancestorTitles, result.title]),
  ).toEqual([
    [['first (5, Banner, 1, {"value": 1}, row 0)'], 'runs'],
    [['second (6, Card, 2, {"value": 2}, row 1)'], 'runs'],
  ]);
  jestExpect(rows).toEqual(['first', 'second']);
});

it('declares a test per row of a tagged template table', () => {
  const {registerTest} = require('../setup');
  const rows = [];
  registerTest(
    () => {
      it.each`
        a    | b    | sum
        ${1} | ${1} | ${2}
        ${2} | ${3} | ${5}
      `('$a + $b = $sum', row => {
        rows.push(row);
      });
    },
    {data: {}, updateSnapshot: 'none'},
  );
  jestExpect(results().map(result => result.title)).toEqual([
    '1 + 1 = 2',
    '2 + 3 = 5',
  ]);
  jestExpect(rows).toEqual([
    {a: 1, b: 1, sum: 2},
    {a: 2, b: 3, sum: 5},
  ]);
});

it('focuses and skips the rows of only.each and skip.each', () => {
  const {registerTest} = require('../setup');
  const calls = [];
  registerTest(
    () => {
      it('unfocused', () => {
        calls.push('unfocused');
      });
      // eslint-disable-next-line jest/no-focused-tests
      it.only.each([1, 2])('focused %i', value => {
        calls.push(`focused ${value}`);
      });
      // eslint-disable-next-line jest/no-focused-tests
      describe.only.each([3])('focused suite %i', value => {
        it('inner', () => {
          calls.push(`focused suite ${value}`);
        });
      });
      // eslint-disable-next-line jest/no-disabled-tests
      describe.skip.each([4])('skipped suite %i', value => {
        // eslint-disable-next-line jest/no-focused-tests
        it.only('inner', () => {
          calls.push(`skipped suite ${value}`);
        });
      });
      // eslint-disable-next-line jest/no-disabled-tests
      it.skip.each([5])('skipped %i', value => {
        calls.push(`skipped ${value}`);
      });
    },
    {data: {}, updateSnapshot: 'none'},
  );
  jestExpect(
    results().map(result => [
      result.ancestorTitles,
      result.title,
      result.status,
    ]),
  ).toEqual([
    [[], 'unfocused', 'pending'],
    [[], 'focused 1', 'passed'],
    [[], 'focused 2', 'passed'],
    [['focused suite 3'], 'inner', 'passed'],
    [['skipped suite 4'], 'inner', 'pending'],
    [[], 'skipped 5', 'pending'],
  ]);
  jestExpect(calls).toEqual(['focused 1', 'focused 2', 'focused suite 3']);
});

it('skips the rows of skip.each with nothing focused', () => {
  const {registerTest} = require('../setup');
  const calls = [];
  registerTest(
    () => {
      it('runs', () => {
        calls.push('runs');
      });
      // eslint-disable-next-line jest/no-disabled-tests
      it.skip.each([1])('skipped %i', value => {
        calls.push(`skipped ${value}`);
      });
      // eslint-disable-next-line jest/no-disabled-tests
      describe.skip.each([2])('skipped suite %i', value => {
        it('inner', () => {
          calls.push(`skipped suite ${value}`);
        });
      });
    },
    {data: {}, updateSnapshot: 'none'},
  );
  jestExpect(
    results().map(result => [
      result.ancestorTitles,
      result.title,
      result.status,
    ]),
  ).toEqual([
    [[], 'runs', 'passed'],
    [[], 'skipped 1', 'pending'],
    [['skipped suite 2'], 'inner', 'pending'],
  ]);
  jestExpect(calls).toEqual(['runs']);
});

it('reports a table it cannot read with its message and the test file as its first frame', () => {
  const {registerTest} = require('../setup');
  registerTest(
    () => {
      it.each([])('empty', () => {});
    },
    {data: {}, updateSnapshot: 'none'},
  );
  const [empty] = results();
  jestExpect(empty.failureMessages[0]).toMatch(
    /^Error: Error: `\.each` called with an empty Array of table data\.\n\n {4}at .*setup-test\.js/,
  );
});

it('fails the file for a describe.each table it cannot read, as a throwing describe does', () => {
  const {registerTest} = require('../setup');
  registerTest(
    () => {
      describe.each([])('empty', () => {});
    },
    {data: {}, updateSnapshot: 'none'},
  );
  jestExpect(suiteReport()?.error?.message).toBe(
    'Error: `.each` called with an empty Array of table data.\n',
  );
});

it('declares one failing test, with the message jest-each gives, for a table it cannot read', () => {
  const {registerTest} = require('../setup');
  const notATable = 'not a table';
  registerTest(
    () => {
      // $FlowExpectedError[incompatible-type]
      it.each(notATable)('not an array', () => {});
      it.each([])('empty', () => {});
      it.each``('empty template', () => {});
      it.each`
        a | b
      `('template without data', () => {});
      it.each`${1}`('template without headings', () => {});
      it.each`
        a    | b
        ${1}
      `('incomplete', () => {});
    },
    {data: {}, updateSnapshot: 'none'},
  );
  jestExpect(
    results().map(result => [
      result.title,
      result.status,
      result.failureDetails[0]?.message,
    ]),
  ).toEqual([
    [
      'not an array',
      'failed',
      '`.each` must be called with an Array or Tagged Template Literal.\n\n' +
        'Instead was called with: "not a table"\n',
    ],
    [
      'empty',
      'failed',
      'Error: `.each` called with an empty Array of table data.\n',
    ],
    [
      'empty template',
      'failed',
      'Error: `.each` called with an empty Tagged Template Literal of table data.\n',
    ],
    [
      'template without data',
      'failed',
      'Error: `.each` called with a Tagged Template Literal with no data, ' +
        'remember to interpolate with ${expression} syntax.\n',
    ],
    [
      'template without headings',
      'failed',
      'Table headings do not conform to expected format:\n\n' +
        'heading1 | headingN\n\nReceived:\n\n""',
    ],
    [
      'incomplete',
      'failed',
      'Not enough arguments supplied for given headings:\na | b\n\n' +
        'Received:\nArray [\n  1,\n]\n\nMissing 1 argument',
    ],
  ]);
});

it('declares one failing test for template headings that are not a string and for a function title', () => {
  const {registerTest} = require('../setup');
  function add(value: number) {
    return value;
  }
  registerTest(
    () => {
      it.each([1], 2)('non-string headings', () => {});
      it.each([[1]])(add, () => {});
    },
    {data: {}, updateSnapshot: 'none'},
  );
  jestExpect(
    results().map(result => [result.status, result.failureDetails[0]?.message]),
  ).toEqual([
    [
      'failed',
      'Table headings do not conform to expected format:\n\n' +
        'heading1 | headingN\n\nReceived:\n\n1',
    ],
    ['failed', 'title.replaceAll is not a function'],
  ]);
});

it('reads a getter of an object table row into the title', () => {
  const {registerTest} = require('../setup');
  registerTest(
    () => {
      const row = Object.defineProperty({}, 'label', {
        enumerable: true,
        get: () => 'computed',
      });
      it.each([row])('$label $label.length', () => {});
    },
    {data: {}, updateSnapshot: 'none'},
  );
  jestExpect(results().map(result => result.title)).toEqual(['computed 8']);
});

it('routes an object table by the placeholders of its title', () => {
  const {registerTest} = require('../setup');
  registerTest(
    () => {
      it.each([{a: 1}])('$a %%', () => {});
      it.each([{a: 1}])('%p', () => {});
    },
    {data: {}, updateSnapshot: 'none'},
  );
  jestExpect(results().map(result => result.title)).toEqual([
    '1 %',
    '{"a": 1}',
  ]);
});
