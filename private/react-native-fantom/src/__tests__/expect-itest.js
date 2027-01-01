/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @format
 */

import fantomExpect from '../../runtime/expect';
import * as React from 'react';

function ensureError(fn: () => void): void {
  try {
    fn();
  } catch (e) {
    return;
  }

  throw new Error(`Expected function to throw, but it didn't`);
}

function assertMatcherResult(assertion: () => void, pass: boolean): void {
  let threw = false;
  try {
    assertion();
  } catch (error: unknown) {
    if (!(error instanceof Error)) {
      throw new Error(`Unexpected thrown value: ${String(error)}`);
    }
    threw = true;
  }
  expect(threw).toBe(!pass);
}

function assertCallerBlame(stack: ?string, caller: string): void {
  const firstJavaScriptFrame = stack
    ?.split('\n')
    .find(line => /^\s*at .+ \(.+:\d+:\d+\)$/.test(line));
  expect(firstJavaScriptFrame).toContain(caller);
}

function failEqualityAtCaller(): void {
  expect(0).toBe(-0);
}

function failNullAtCaller(): void {
  expect(null).not.toBeNull();
}

function failCloseToAtCaller(): void {
  expect(Infinity).not.toBeCloseTo(Infinity);
}

function failNumericAtCaller(): void {
  expect('1').not.toBeCloseTo(1);
}

describe('expect', () => {
  const equalityCases: Array<[unknown, unknown, boolean]> = [
    [NaN, NaN, true],
    [NaN, 0, false],
    [0, NaN, false],
    [0, -0, false],
    [-0, 0, false],
    [0, 0, true],
    [-0, -0, true],
    [1, 1, true],
    [1, '1', false],
  ];
  for (const [index, [received, expected, pass]] of equalityCases.entries()) {
    test(`toBe edge case ${index}`, () => {
      assertMatcherResult(() => expect(received).toBe(expected), pass);
      assertMatcherResult(() => expect(received).not.toBe(expected), !pass);
      assertMatcherResult(
        () => fantomExpect(received).not.not.toBe(expected),
        pass,
      );
    });
  }

  const nullCases: Array<[unknown, boolean]> = [
    [null, true],
    [undefined, false],
    [0, false],
    [false, false],
    ['', false],
  ];
  for (const [index, [received, pass]] of nullCases.entries()) {
    test(`toBeNull edge case ${index}`, () => {
      assertMatcherResult(() => expect(received).toBeNull(), pass);
      assertMatcherResult(() => expect(received).not.toBeNull(), !pass);
    });
  }

  const closeToCases: Array<[number, number, number, boolean]> = [
    [0.004, 0, 2, true],
    [0.005, 0, 2, false],
    [0.006, 0, 2, false],
    [-0.004, 0, 2, true],
    [-0.005, 0, 2, false],
    [0.49, 0, 0, true],
    [0.5, 0, 0, false],
    [0.0004, 0, 3, true],
    [0.0005, 0, 3, false],
    [4, 0, -1, true],
    [5, 0, -1, false],
    [0.2 + 0.1, 0.3, 2, true],
    [0, -0, 2, true],
    [NaN, NaN, 2, false],
    [NaN, 0, 2, false],
    [0, NaN, 2, false],
    [Infinity, Infinity, 2, true],
    [-Infinity, -Infinity, 2, true],
    [Infinity, -Infinity, 2, false],
    [-Infinity, Infinity, 2, false],
    [Infinity, 1, 2, false],
    [1, Infinity, 2, false],
    [-Infinity, 1, 2, false],
    [1, -Infinity, 2, false],
  ];
  for (const [
    index,
    [received, expected, precision, pass],
  ] of closeToCases.entries()) {
    test(`toBeCloseTo edge case ${index}`, () => {
      assertMatcherResult(
        () => expect(received).toBeCloseTo(expected, precision),
        pass,
      );
      assertMatcherResult(
        () => expect(received).not.toBeCloseTo(expected, precision),
        !pass,
      );
    });
  }

  test('toBeCloseTo defaults to two digits of precision', () => {
    assertMatcherResult(() => expect(0.004).toBeCloseTo(0), true);
    assertMatcherResult(() => expect(0.005).not.toBeCloseTo(0), true);
    assertMatcherResult(() => expect(0.005).toBeCloseTo(0), false);
    assertMatcherResult(() => expect(0.004).not.toBeCloseTo(0), false);
  });

  const nonnumericCases: Array<unknown> = [
    '1',
    null,
    undefined,
    true,
    [],
    Object(1),
    Symbol('1'),
  ];
  for (const [index, value] of nonnumericCases.entries()) {
    test(`toBeCloseTo rejects nonnumeric argument ${index}`, () => {
      const message = `Expected ${String(value)} to be a number but it was a ${typeof value}`;
      expect(() => expect(value).toBeCloseTo(1)).toThrow(message);
      expect(() => expect(value).not.toBeCloseTo(1)).toThrow(message);
      expect(() => fantomExpect(1).toBeCloseTo(value)).toThrow(message);
      expect(() => fantomExpect(1).not.toBeCloseTo(value)).toThrow(message);
    });
  }

  test('toBeCloseTo does not coerce received values', () => {
    const valueOf = jest.fn(() => 1);
    expect(() => expect({valueOf}).toBeCloseTo(1)).toThrow(
      'Expected [object Object] to be a number but it was a object',
    );
    expect(valueOf).not.toHaveBeenCalled();
  });

  const blameCases: Array<[() => void, string, string]> = [
    [
      failEqualityAtCaller,
      'failEqualityAtCaller',
      'Expected 0 but received 0.',
    ],
    [failNullAtCaller, 'failNullAtCaller', 'Expected null not to be null'],
    [
      failCloseToAtCaller,
      'failCloseToAtCaller',
      'Expected Infinity not to be close to Infinity',
    ],
    [
      failNumericAtCaller,
      'failNumericAtCaller',
      'Expected 1 to be a number but it was a string',
    ],
  ];
  for (const [assertion, caller, message] of blameCases) {
    test(`preserves native matcher blame at ${caller}`, () => {
      let failure: ?Error;
      try {
        assertion();
      } catch (error: unknown) {
        if (!(error instanceof Error)) {
          throw new Error(`Unexpected thrown value: ${String(error)}`);
        }
        failure = error;
      }
      if (failure == null) {
        throw new Error('Expected matcher failure');
      }
      expect(failure.name).toBe('Error');
      expect(failure.message).toBe(message);
      const stack = failure.stack;
      assertCallerBlame(stack, caller);
      expect(failure.stack).toBe(stack);

      // Legacy Hermes can retain native construction frames before the first
      // JavaScript frame. Exercise that prefix through the real error class.
      failure.stack = [
        `Error: ${message}`,
        '    at construct (native)',
        '    at apply (native)',
        ...Array.from(
          {length: 6},
          (_, index) => `    at helper${index} (expect.js:1:1)`,
        ),
        `    at ${caller} (expect-itest.js:1:1)`,
      ].join('\n');
      const nativePrefixedStack = failure.stack;
      assertCallerBlame(nativePrefixedStack, caller);
      expect(failure.stack).toBe(nativePrefixedStack);
    });
  }

  test('caller blame rejects earlier JavaScript helper frames', () => {
    ensureError(() =>
      assertCallerBlame(
        [
          'Error: matcher failed',
          '    at construct (native)',
          '    at apply (native)',
          '    at toBe (expect.js:1:1)',
          '    at caller (expect-itest.js:1:1)',
        ].join('\n'),
        'caller',
      ),
    );
  });

  test('toThrow', () => {
    expect(() => {
      throw new Error();
    }).toThrow();

    expect(() => {
      throw new Error('error message');
    }).toThrow('error message');

    expect(() => {
      throw new Error('error message');
    }).not.toThrow('error message 2');

    expect(() => {}).not.toThrow();

    ensureError(() => {
      expect(() => {}).toThrow();
    });

    ensureError(() => {
      expect(() => {
        throw new Error();
      }).not.toThrow();
    });
  });

  test('toBe', () => {
    expect(1).toBe(1);
    expect(1).not.toBe(2);

    const obj = {a: 1};
    const obj2 = {a: 1};

    expect(obj).toBe(obj);
    expect(obj).not.toBe(obj2);

    expect(() => {
      expect(obj).not.toBe(obj);
    }).toThrow();

    expect(() => {
      expect(1).not.toBe(1);
    }).toThrow();
  });

  test('toEqual', () => {
    expect(1).toEqual(1);
    expect(1).not.toEqual(2);

    const obj = {a: 1};
    const obj2 = {a: 1};
    const obj3 = {a: 2};

    expect(obj).toEqual(obj);
    expect(obj).toEqual(obj2);
    expect(obj).not.toEqual(obj3);

    expect(null).toEqual(null);
    expect(undefined).toEqual(undefined);
    expect(null).not.toEqual(undefined);

    expect({a: null}).not.toEqual({a: undefined});
    expect({a: undefined}).not.toEqual({});

    expect(() => {
      expect(obj).not.toEqual(obj2);
    }).toThrow();

    expect(() => {
      expect(obj).toEqual(obj3);
    }).toThrow();

    expect(() => {
      expect(1).not.toEqual(1);
    }).toThrow();

    expect(() => {
      expect(null).not.toEqual(null);
    }).toThrow();

    expect(() => {
      expect(undefined).not.toEqual(undefined);
    }).toThrow();

    expect(() => {
      expect({a: undefined}).toEqual({});
    }).toThrow();
  });

  test('toStrictEqual', () => {
    class LaCroix {
      flavor: string;
      constructor(flavor: string) {
        this.flavor = flavor;
      }
    }

    expect({a: undefined, b: 2}).not.toStrictEqual({b: 2});
    expect([2, undefined]).not.toStrictEqual([2]);
    expect([2]).not.toStrictEqual([2, undefined]);
    // This is part of spec https://jestjs.io/docs/expect#tostrictequalvalue
    // eslint-disable-next-line no-sparse-arrays
    expect([, 2]).not.toStrictEqual([undefined, 2]);
    expect(new LaCroix('lemon')).not.toStrictEqual({flavor: 'lemon'});

    expect({a: 1}).toStrictEqual({a: 1});
    expect([2, undefined]).toStrictEqual([2, undefined]);
    // This is part of spec https://jestjs.io/docs/expect#tostrictequalvalue
    // eslint-disable-next-line no-sparse-arrays
    expect([, 1]).toStrictEqual([, 1]);
    expect(new LaCroix('lemon')).toStrictEqual(new LaCroix('lemon'));

    expect(() => {
      expect(new LaCroix('lemon')).toStrictEqual({flavor: 'lemon'});
    }).toThrow();

    expect(() => {
      expect(new LaCroix('lemon')).not.toStrictEqual(new LaCroix('lemon'));
    }).toThrow();
  });

  test('toBeInstanceOf', () => {
    class Class {}

    expect(1).not.toBeInstanceOf(Number);
    expect(1).not.toBeInstanceOf(Class);

    expect(new Class()).toBeInstanceOf(Class);
    expect(new Class()).toBeInstanceOf(Object);
    expect(new Class()).not.toBeInstanceOf(Number);

    expect(() => {
      expect(1).toBeInstanceOf(Number);
    }).toThrow();

    expect(() => {
      expect(new Class()).not.toBeInstanceOf(Class);
    }).toThrow();
  });

  test('toBeCloseTo', () => {
    expect(1).toBeCloseTo(1.001);
    expect(1).toBeCloseTo(1.01, 1);
    expect(1).toBeCloseTo(1.1, 0);

    expect(() => {
      expect(1).toBeCloseTo(1.01);
    }).toThrow();

    expect(() => {
      expect(1).toBeCloseTo(1.1, 1);
    }).toThrow();

    expect(() => {
      expect(1).toBeCloseTo(2, 0);
    }).toThrow();
  });

  test('toBeDefined', () => {
    expect(null).toBeDefined();
    expect(false).toBeDefined();
    expect('value').toBeDefined();
    expect(undefined).not.toBeDefined();

    expect(() => {
      expect({}).not.toBeDefined();
    }).toThrow();

    expect(() => {
      expect(undefined).toBeDefined();
    }).toThrow();
  });

  test('toBeUndefined', () => {
    expect(undefined).toBeUndefined();
    expect(null).not.toBeUndefined();
    expect(false).not.toBeUndefined();
    expect('value').not.toBeUndefined();

    expect(() => {
      expect(undefined).not.toBeUndefined();
    }).toThrow();

    expect(() => {
      expect({}).toBeUndefined();
    }).toThrow();
  });

  test('toBeFalsy', () => {
    expect(false).toBeFalsy();
    expect(0).toBeFalsy();
    expect('').toBeFalsy();
    expect(null).toBeFalsy();
    expect(undefined).toBeFalsy();
    expect(NaN).toBeFalsy();
    expect([]).not.toBeFalsy();
    expect(['']).not.toBeFalsy();

    expect(() => {
      expect(true).toBeFalsy();
    }).toThrow();

    expect(() => {
      expect(false).not.toBeFalsy();
    }).toThrow();
  });

  test('toBeTruthy', () => {
    expect(true).toBeTruthy();
    expect([]).toBeTruthy();
    expect('a').toBeTruthy();
    expect(false).not.toBeTruthy();
    expect(0).not.toBeTruthy();
    expect('').not.toBeTruthy();
    expect(null).not.toBeTruthy();
    expect(undefined).not.toBeTruthy();
    expect(NaN).not.toBeTruthy();

    expect(() => {
      expect(false).toBeTruthy();
    }).toThrow();

    expect(() => {
      expect(true).not.toBeTruthy();
    }).toThrow();
  });

  (['toBeCalled', 'toHaveBeenCalled'] as const).map(toHaveBeenCalledAlias =>
    test(toHaveBeenCalledAlias, () => {
      const fn = jest.fn();

      expect(fn).not[toHaveBeenCalledAlias]();

      expect(() => {
        expect(fn)[toHaveBeenCalledAlias]();
      }).toThrow();

      fn();

      expect(fn)[toHaveBeenCalledAlias]();

      expect(() => {
        expect(fn).not[toHaveBeenCalledAlias]();
      }).toThrow();

      // Passing functions that aren't mocks should always fail
      expect(() => {
        expect(() => {})[toHaveBeenCalledAlias]();
      }).toThrow();

      expect(() => {
        expect(() => {}).not[toHaveBeenCalledAlias]();
      }).toThrow();
    }),
  );

  (['toBeCalledTimes', 'toHaveBeenCalledTimes'] as const).map(
    toHaveBeenCalledTimesAlias =>
      test(toHaveBeenCalledTimesAlias, () => {
        const fn = jest.fn();

        expect(fn)[toHaveBeenCalledTimesAlias](0);
        expect(fn).not[toHaveBeenCalledTimesAlias](1);

        expect(() => {
          expect(fn).not[toHaveBeenCalledTimesAlias](0);
        }).toThrow();

        expect(() => {
          expect(fn)[toHaveBeenCalledTimesAlias](1);
        }).toThrow();

        fn();

        expect(fn).not[toHaveBeenCalledTimesAlias](0);
        expect(fn)[toHaveBeenCalledTimesAlias](1);

        expect(() => {
          expect(fn)[toHaveBeenCalledTimesAlias](0);
        }).toThrow();

        expect(() => {
          expect(fn).not[toHaveBeenCalledTimesAlias](1);
        }).toThrow();

        // Passing functions that aren't mocks should always fail
        expect(() => {
          expect(() => {})[toHaveBeenCalledTimesAlias](0);
        }).toThrow();

        expect(() => {
          expect(() => {}).not[toHaveBeenCalledTimesAlias](1);
        }).toThrow();
      }),
  );

  (['toBeCalledWith', 'toHaveBeenCalledWith'] as const).map(
    toHaveBeenCalledWithAlias =>
      test(toHaveBeenCalledWithAlias, () => {
        const fn = jest.fn();

        expect(fn).not[toHaveBeenCalledWithAlias]();

        expect(() => {
          expect(fn)[toHaveBeenCalledWithAlias]();
        }).toThrow();

        fn('happy');
        fn({a: 1}, 2);
        fn(['fantom'], {isAwesome: true});

        expect(fn)[toHaveBeenCalledWithAlias]('happy');
        expect(fn)[toHaveBeenCalledWithAlias]({a: 1}, 2);
        expect(fn)[toHaveBeenCalledWithAlias](['fantom'], {isAwesome: true});
        expect(fn).not[toHaveBeenCalledWithAlias]();
        expect(fn).not[toHaveBeenCalledWithAlias]({a: 1});
        expect(fn).not[toHaveBeenCalledWithAlias]({a: 1}, 2, null);
        expect(fn).not[toHaveBeenCalledWithAlias]({a: 1, b: 2}, 2);

        expect(() => {
          expect(fn).not[toHaveBeenCalledWithAlias]({a: 1}, 2);
        }).toThrow();

        expect(() => {
          expect(fn)[toHaveBeenCalledWithAlias](1);
        }).toThrow();

        // Passing functions that aren't mocks should always fail
        expect(() => {
          expect(() => {})[toHaveBeenCalledWithAlias]();
        }).toThrow();

        expect(() => {
          expect(() => {}).not[toHaveBeenCalledWithAlias]();
        }).toThrow();
      }),
  );

  (['lastCalledWith', 'toHaveBeenLastCalledWith'] as const).map(
    toHaveBeenLastCalledWithAlias =>
      test(toHaveBeenLastCalledWithAlias, () => {
        const fn = jest.fn();

        expect(fn).not[toHaveBeenLastCalledWithAlias]();
        expect(fn).not[toHaveBeenLastCalledWithAlias]({});

        expect(() => {
          expect(fn)[toHaveBeenLastCalledWithAlias]();
        }).toThrow();

        fn('happy');
        expect(fn)[toHaveBeenLastCalledWithAlias]('happy');
        expect(fn).not[toHaveBeenLastCalledWithAlias]();

        fn();
        expect(fn)[toHaveBeenLastCalledWithAlias]();
        expect(fn).not[toHaveBeenLastCalledWithAlias]('happy');

        fn({a: 1}, 2);

        expect(fn)[toHaveBeenLastCalledWithAlias]({a: 1}, 2);
        expect(fn).not[toHaveBeenLastCalledWithAlias]();
        expect(fn).not[toHaveBeenLastCalledWithAlias]({a: 1});
        expect(fn).not[toHaveBeenLastCalledWithAlias]({a: 2}, 2);
        expect(fn).not[toHaveBeenLastCalledWithAlias]({a: 1}, 2, undefined);

        expect(() => {
          expect(fn).not[toHaveBeenLastCalledWithAlias]({a: 1}, 2);
        }).toThrow();

        expect(() => {
          expect(fn)[toHaveBeenLastCalledWithAlias](1);
        }).toThrow();

        // Passing functions that aren't mocks should always fail
        expect(() => {
          expect(() => {})[toHaveBeenLastCalledWithAlias]();
        }).toThrow();

        expect(() => {
          expect(() => {}).not[toHaveBeenLastCalledWithAlias]();
        }).toThrow();
      }),
  );

  (['nthCalledWith', 'toHaveBeenNthCalledWith'] as const).map(
    toHaveBeenNthCalledWithAlias =>
      test(toHaveBeenNthCalledWithAlias, () => {
        const fn = jest.fn();

        expect(fn).not[toHaveBeenNthCalledWithAlias](1);
        expect(fn).not[toHaveBeenNthCalledWithAlias](1, {});

        expect(() => {
          expect(fn)[toHaveBeenNthCalledWithAlias](0);
        }).toThrow();

        expect(() => {
          expect(fn)[toHaveBeenNthCalledWithAlias](1);
        }).toThrow();

        fn('happy');
        fn();
        fn({a: 1}, 2);

        expect(fn)[toHaveBeenNthCalledWithAlias](1, 'happy');
        expect(fn)[toHaveBeenNthCalledWithAlias](2);
        expect(fn)[toHaveBeenNthCalledWithAlias](3, {a: 1}, 2);
        expect(fn).not[toHaveBeenNthCalledWithAlias](1);
        expect(fn).not[toHaveBeenNthCalledWithAlias](3, {a: 1});
        expect(fn).not[toHaveBeenNthCalledWithAlias](3, {a: 2}, 2);
        expect(fn).not[toHaveBeenNthCalledWithAlias](3, {a: 1}, 2, undefined);

        expect(() => {
          expect(fn).not[toHaveBeenNthCalledWithAlias](3, {a: 1}, 2);
        }).toThrow();

        expect(() => {
          expect(fn)[toHaveBeenNthCalledWithAlias](1);
        }).toThrow();

        // Passing functions that aren't mocks should always fail
        expect(() => {
          expect(() => {})[toHaveBeenNthCalledWithAlias](1);
        }).toThrow();

        expect(() => {
          expect(() => {}).not[toHaveBeenNthCalledWithAlias](1);
        }).toThrow();
      }),
  );

  describe('jest.fn()', () => {
    it('ignores arguments other than the implementation', () => {
      const [mock] = [() => 'original'].map(jest.fn);
      expect(mock()).toBe('original');
      mock.mockRestore();
      expect(mock()).toBeUndefined();
    });
    it('tracks execution of functions without implementations', () => {
      const fn = jest.fn();

      expect(fn).toBeInstanceOf(Function);

      expect(fn.mock.calls).toEqual([]);
      expect(fn.mock.lastCall).toBe(undefined);
      expect(fn.mock.instances).toEqual([]);
      expect(fn.mock.contexts).toEqual([]);
      expect(fn.mock.results).toEqual([]);

      expect(fn()).toBe(undefined);

      expect(fn.mock.calls).toEqual([[]]);
      expect(fn.mock.lastCall).toEqual([]);
      expect(fn.mock.instances).toEqual([undefined]);
      expect(fn.mock.contexts).toEqual([global]);
      expect(fn.mock.contexts[0]).toBe(global);
      expect(fn.mock.results).toEqual([{value: undefined, isThrow: false}]);
    });

    it('tracks execution of methods without implementations', () => {
      const fn = jest.fn();

      expect(fn).toBeInstanceOf(Function);

      expect(fn.mock.calls).toEqual([]);
      expect(fn.mock.lastCall).toBe(undefined);
      expect(fn.mock.instances).toEqual([]);
      expect(fn.mock.contexts).toEqual([]);
      expect(fn.mock.results).toEqual([]);

      const obj = {fn};
      expect(obj.fn()).toBe(undefined);

      expect(fn.mock.calls).toEqual([[]]);
      expect(fn.mock.lastCall).toEqual([]);
      expect(fn.mock.instances).toEqual([undefined]);
      expect(fn.mock.contexts).toEqual([obj]);
      expect(fn.mock.contexts[0]).toBe(obj);
      expect(fn.mock.results).toEqual([{value: undefined, isThrow: false}]);
    });

    it('tracks constructors without implementations', () => {
      const fn = jest.fn();

      expect(fn).toBeInstanceOf(Function);

      expect(fn.mock.calls).toEqual([]);
      expect(fn.mock.lastCall).toBe(undefined);
      expect(fn.mock.instances).toEqual([]);
      expect(fn.mock.contexts).toEqual([]);
      expect(fn.mock.results).toEqual([]);

      // $FlowExpectedError[invalid-constructor]
      const instance = new fn();
      expect(instance).toBeInstanceOf(Object);

      expect(fn.mock.calls).toEqual([[]]);
      expect(fn.mock.lastCall).toEqual([]);
      expect(fn.mock.instances).toEqual([instance]);
      expect(fn.mock.instances[0]).toBe(instance);
      expect(fn.mock.contexts).toEqual([instance]);
      expect(fn.mock.contexts[0]).toBe(instance);
      expect(fn.mock.results).toEqual([{value: undefined, isThrow: false}]);
    });

    it('tracks execution of functions with an implementation', () => {
      const fn = jest.fn((a, b) => {
        return a + b;
      });

      expect(fn).toBeInstanceOf(Function);

      expect(fn.mock.calls).toEqual([]);
      expect(fn.mock.lastCall).toBe(undefined);
      expect(fn.mock.instances).toEqual([]);
      expect(fn.mock.contexts).toEqual([]);
      expect(fn.mock.results).toEqual([]);

      expect(fn(1, 2)).toBe(3);

      expect(fn.mock.calls).toEqual([[1, 2]]);
      expect(fn.mock.lastCall).toEqual([1, 2]);
      expect(fn.mock.instances).toEqual([undefined]);
      expect(fn.mock.contexts).toEqual([global]);
      expect(fn.mock.contexts[0]).toBe(global);
      expect(fn.mock.results).toEqual([{value: 3, isThrow: false}]);
    });

    it('tracks execution of methods with an implementation', () => {
      /* $FlowFixMe[incompatible-type] Error exposed after fixing this typing
       * unsoundness in flow */
      const fn = jest.fn(function (this: {prop: number}): number {
        return this.prop;
      });

      expect(fn).toBeInstanceOf(Function);

      expect(fn.mock.calls).toEqual([]);
      expect(fn.mock.lastCall).toBe(undefined);
      expect(fn.mock.instances).toEqual([]);
      expect(fn.mock.contexts).toEqual([]);
      expect(fn.mock.results).toEqual([]);

      const obj = {fn, prop: 2};
      expect(obj.fn()).toBe(2);

      expect(fn.mock.calls).toEqual([[]]);
      expect(fn.mock.lastCall).toEqual([]);
      expect(fn.mock.instances).toEqual([undefined]);
      expect(fn.mock.contexts).toEqual([obj]);
      expect(fn.mock.contexts[0]).toBe(obj);
      expect(fn.mock.results).toEqual([{value: 2, isThrow: false}]);
    });

    it('tracks constructors with an implementation', () => {
      /* $FlowFixMe[incompatible-type] Error exposed after fixing this typing
       * unsoundness in flow */
      const fn = jest.fn(function (this: {prop: number}) {
        this.prop = 3;
      });

      expect(fn).toBeInstanceOf(Function);

      expect(fn.mock.calls).toEqual([]);
      expect(fn.mock.lastCall).toBe(undefined);
      expect(fn.mock.instances).toEqual([]);
      expect(fn.mock.contexts).toEqual([]);
      expect(fn.mock.results).toEqual([]);

      // $FlowExpectedError[invalid-constructor]
      const instance = new fn();
      expect(instance).toBeInstanceOf(Object);

      expect(instance.prop).toBe(3);

      expect(fn.mock.calls).toEqual([[]]);
      expect(fn.mock.lastCall).toEqual([]);
      expect(fn.mock.instances).toEqual([instance]);
      expect(fn.mock.instances[0]).toBe(instance);
      expect(fn.mock.contexts).toEqual([instance]);
      expect(fn.mock.contexts[0]).toBe(instance);
      expect(fn.mock.results).toEqual([{value: undefined, isThrow: false}]);
    });
  });

  describe('jest.spyOn()', () => {
    it('calls the original method with the receiver and arguments', () => {
      class Multiplier {
        factor: number = 3;

        multiply(value: number): number {
          return this.factor * value;
        }
      }

      const target = new Multiplier();
      const other = new Multiplier();
      const original = Multiplier.prototype.multiply;
      const spy = jest.spyOn(target, 'multiply');

      expect(jest.spyOn(target, 'multiply')).toBe(spy);
      expect(target.multiply(2)).toBe(6);
      expect(spy).toHaveBeenCalledWith(2);
      expect(spy.mock.contexts[0]).toBe(target);
      expect(other.multiply(4)).toBe(12);
      expect(spy).toHaveBeenCalledTimes(1);

      spy.mockRestore();
      expect(
        Object.getOwnPropertyDescriptor(target, 'multiply'),
      ).toBeUndefined();
      expect(target.multiply).toBe(original);
    });

    it('passes through thrown values and can replace and restore a method', () => {
      const target = {
        fail(): string {
          throw new Error('original failure');
        },
      };
      const descriptor = Object.getOwnPropertyDescriptor(target, 'fail');
      const spy = jest.spyOn(target, 'fail');
      expect(() => target.fail()).toThrow('original failure');
      expect(spy).toHaveBeenCalledTimes(1);

      expect(spy.mockImplementation(() => 'replacement')).toBe(spy);
      expect(target.fail()).toBe('replacement');
      expect(spy.mockReturnValue('new value')).toBe(spy);
      expect(target.fail()).toBe('new value');
      expect(spy).toHaveBeenCalledTimes(3);

      spy.mockRestore();
      expect(spy).not.toHaveBeenCalled();
      expect(Object.getOwnPropertyDescriptor(target, 'fail')).toEqual(
        descriptor,
      );
      expect(() => target.fail()).toThrow('original failure');
    });

    it('forwards construction of classes and derived classes', () => {
      class Item {
        name: string;
        constructor(name: string) {
          this.name = name;
        }
      }
      const target = {Item};
      const spy = jest.spyOn(target, 'Item');
      class SpecialItem extends target.Item {}

      const item = new target.Item('plain');
      const specialItem = new SpecialItem('special');
      expect(item).toBeInstanceOf(Item);
      expect(item).toBeInstanceOf(target.Item);
      expect(specialItem).toBeInstanceOf(Item);
      expect(specialItem).toBeInstanceOf(SpecialItem);
      expect(item.name).toBe('plain');
      expect(specialItem.name).toBe('special');
      expect(spy).toHaveBeenCalledWith('plain');
      expect(spy).toHaveBeenCalledWith('special');
      expect(spy.mock.instances[0]).toBe(item);
      expect(spy.mock.contexts[1]).toBe(specialItem);
      spy.mockRestore();
      expect(target.Item).toBe(Item);
    });

    it('returns an existing mock without wrapping it', () => {
      const fn = jest.fn();
      const target = {fn};
      expect(jest.spyOn(target, 'fn')).toBe(fn);
    });

    it('spies on a method exposed through a getter', () => {
      const method = (value: number) => value + 1;
      const target = {method};
      Object.defineProperty(target, 'method', {
        configurable: true,
        get: () => method,
      });
      const spy = jest.spyOn(target, 'method');
      expect(target.method(3)).toBe(4);
      expect(spy).toHaveBeenCalledWith(3);
      spy.mockRestore();
      expect(target.method).toBe(method);
    });

    it('spies on inherited getters and setters without changing their prototype', () => {
      class Box {
        contents: string = 'initial';

        // flowlint-next-line unsafe-getters-setters:off
        get value(): string {
          return this.contents;
        }

        // flowlint-next-line unsafe-getters-setters:off
        set value(value: string) {
          this.contents = value;
        }
      }

      const target = new Box();
      const other = new Box();
      const get = jest.spyOn(target, 'value', 'get');
      const set = jest.spyOn(target, 'value', 'set');

      target.value = 'updated';
      expect(set).toHaveBeenCalledWith('updated');
      expect(other.value).toBe('initial');
      expect(get).not.toHaveBeenCalled();
      expect(target.value).toBe('updated');
      expect(get).toHaveBeenCalledTimes(1);

      get.mockRestore();
      expect(target.value).toBe('updated');
      expect(get).not.toHaveBeenCalled();
      target.value = 'updated again';
      expect(set).toHaveBeenCalledTimes(2);
      set.mockRestore();
      expect(Object.getOwnPropertyDescriptor(target, 'value')).toBeUndefined();
      expect(target.value).toBe('updated again');
    });

    it('rejects missing properties, non-functions, and missing accessors', () => {
      const target = {value: 1};
      expect(() => jest.spyOn(target, 'missing')).toThrow(
        'Property missing does not exist',
      );
      expect(() => jest.spyOn(target, 'value')).toThrow(
        'Property value is not a function',
      );
      expect(() => jest.spyOn(target, 'value', 'get')).toThrow(
        'Property value does not have a get accessor',
      );
    });
  });

  describe('global mock utilities', () => {
    afterEach(() => jest.restoreAllMocks());

    it('recognizes standalone mocks and spies, but not ordinary values', () => {
      const target = {method: () => 'original'};
      expect(jest.isMockFunction(target.method)).toBe(false);
      expect(jest.isMockFunction(undefined)).toBe(false);
      expect(jest.isMockFunction({})).toBe(false);
      expect(jest.isMockFunction(jest.fn())).toBe(true);
      expect(jest.isMockFunction(jest.spyOn(target, 'method'))).toBe(true);
    });

    it('clears call history without changing implementations', () => {
      const fn = jest.fn((value: number) => value + 1);
      const target = {method: () => 'original'};
      const spy = jest.spyOn(target, 'method');
      fn(1);
      target.method();
      const previous = fn.mock;

      expect(jest.clearAllMocks()).toBe(jest);
      expect(fn).not.toHaveBeenCalled();
      expect(spy).not.toHaveBeenCalled();
      expect(fn.mock).not.toBe(previous);
      expect(fn.mock.contexts).toEqual([]);
      expect(fn.mock.instances).toEqual([]);
      expect(fn.mock.results).toEqual([]);
      expect(fn.mock.lastCall).toBeUndefined();
      expect(fn(2)).toBe(3);
      expect(target.method()).toBe('original');
      expect(fn).toHaveBeenCalledWith(2);
      expect(spy).toHaveBeenCalledTimes(1);
    });

    it('resets implementations without uninstalling spies or property replacements', () => {
      const fn = jest.fn(() => 'standalone');
      const target = {method: () => 'original', value: true};
      const spy = jest.spyOn(target, 'method').mockReturnValue('mocked');
      jest.replaceProperty(target, 'value', false);
      fn();
      target.method();

      expect(jest.resetAllMocks()).toBe(jest);
      expect(fn).not.toHaveBeenCalled();
      expect(spy).not.toHaveBeenCalled();
      expect(fn()).toBeUndefined();
      expect(target.method).toBe(spy);
      expect(target.method()).toBeUndefined();
      expect(target.value).toBe(false);

      jest.resetAllMocks();
      fn.mockReturnValue('new');
      expect(fn()).toBe('new');
      jest.restoreAllMocks();
      expect(target.method()).toBe('original');
      expect(target.value).toBe(true);
    });

    it('clears or resets one mock without affecting others', () => {
      const fn = jest.fn(() => 'first');
      const other = jest.fn(() => 'other');
      fn();
      other();
      expect(fn.mockClear()).toBe(fn);
      expect(fn).not.toHaveBeenCalled();
      expect(fn()).toBe('first');
      expect(fn.mockReset()).toBe(fn);
      expect(fn).not.toHaveBeenCalled();
      expect(fn()).toBeUndefined();
      expect(other).toHaveBeenCalledTimes(1);
    });
  });

  describe('jest.restoreAllMocks()', () => {
    afterEach(() => jest.restoreAllMocks());

    it('restores methods and both accessors of a property', () => {
      const target = {method: () => 'original', value: 0};
      let value = 1;
      Object.defineProperty(target, 'value', {
        configurable: true,
        get: () => value,
        set: (next: number) => {
          value = next;
        },
      });

      jest.spyOn(target, 'method').mockReturnValue('mocked');
      jest.spyOn(target, 'value', 'get').mockReturnValue(99);
      jest.spyOn(target, 'value', 'set').mockImplementation(() => {});
      target.value = 2;
      expect(target.method()).toBe('mocked');
      expect(target.value).toBe(99);
      expect(value).toBe(1);

      expect(jest.restoreAllMocks()).toBe(jest);
      expect(target.method()).toBe('original');
      expect(target.value).toBe(1);
      target.value = 3;
      expect(target.value).toBe(3);
    });

    it('does not reset standalone mocks or retained spy references', () => {
      const standalone = jest.fn(() => 'standalone');
      const target = {method: () => 'original'};
      const spy = jest.spyOn(target, 'method').mockReturnValue('mocked');
      standalone();
      target.method();

      jest.restoreAllMocks();
      expect(standalone).toHaveBeenCalledTimes(1);
      expect(spy).toHaveBeenCalledTimes(1);
      expect(standalone()).toBe('standalone');
      expect(spy()).toBe('mocked');
      expect(target.method()).toBe('original');
    });

    it('does not restore a property again after its spy is restored', () => {
      const target = {method: () => 'original'};
      const oldSpy = jest.spyOn(target, 'method');
      jest.restoreAllMocks();

      const newSpy = jest.spyOn(target, 'method').mockReturnValue('new spy');
      oldSpy.mockRestore();
      expect(target.method()).toBe('new spy');

      newSpy.mockRestore();
      const replacement = () => 'replacement';
      target.method = replacement;
      jest.restoreAllMocks();
      expect(target.method).toBe(replacement);
    });
  });

  describe('jest.replaceProperty()', () => {
    afterEach(() => jest.restoreAllMocks());

    it('reuses the handle and restores the original value after repeated replacements', () => {
      const target = {value: 'original'};
      const replacement = jest.replaceProperty(target, 'value', 'first');
      expect(target.value).toBe('first');
      expect(replacement.replaceValue('second')).toBe(replacement);
      expect(jest.replaceProperty(target, 'value', 'third')).toBe(replacement);
      expect(target.value).toBe('third');
      replacement.restore();
      expect(target.value).toBe('original');
    });

    it('updates a function-valued replacement by key or through its handle', () => {
      const target: {handler: null | (() => number)} = {handler: null};
      const first = () => 1;
      const second = () => 2;
      const replacement = jest.replaceProperty(target, 'handler', first);
      expect(target.handler).toBe(first);
      expect(jest.replaceProperty(target, 'handler', second)).toBe(replacement);
      expect(target.handler).toBe(second);
      replacement.replaceValue(first);
      expect(target.handler).toBe(first);
      jest.restoreAllMocks();
      expect(target.handler).toBeNull();
    });

    it('does not let a restored handle replace the property again', () => {
      const target = {value: 'original'};
      const replacement = jest.replaceProperty(target, 'value', 'first');
      jest.restoreAllMocks();
      expect(() => replacement.replaceValue('stale')).toThrow(
        'Property value has already been restored',
      );
      expect(target.value).toBe('original');
    });

    it('restores inherited and own properties together with method spies', () => {
      const parent = {inherited: 1};
      const target: {inherited?: number, own: number, method: () => number} = {
        own: 2,
        method: () => 3,
      };
      Object.setPrototypeOf(target, parent);
      jest.replaceProperty(target, 'inherited', 10);
      jest.replaceProperty(target, 'own', 20);
      jest.spyOn(target, 'method').mockReturnValue(30);
      expect(parent.inherited).toBe(1);
      expect(Object.getOwnPropertyDescriptor(target, 'inherited')?.value).toBe(
        10,
      );
      expect(target.own).toBe(20);
      expect(target.method()).toBe(30);

      jest.restoreAllMocks();
      expect(
        Object.getOwnPropertyDescriptor(target, 'inherited'),
      ).toBeUndefined();
      expect(target.own).toBe(2);
      expect(target.method()).toBe(3);
    });

    it('rejects missing, non-configurable, read-only, accessor, and function properties', () => {
      const target: {[key: string]: unknown} = {method: () => 1};
      Object.defineProperties(target, {
        fixed: {value: 1},
        readOnly: {configurable: true, value: 1},
        accessor: {configurable: true, get: () => 1},
      });
      for (const [key, message] of [
        ['missing', 'Property missing does not exist'],
        ['fixed', 'Property fixed is not configurable'],
        ['readOnly', 'Property readOnly is not writable'],
        [
          'accessor',
          'Property accessor is an accessor; use jest.spyOn instead',
        ],
        ['method', 'Property method is a function; use jest.spyOn instead'],
      ]) {
        expect(() => jest.replaceProperty(target, key, 2)).toThrow(message);
      }
    });
  });

  test('toBeNull()', () => {
    expect(null).toBeNull();
    expect('string value').not.toBeNull();

    expect(() => {
      expect(null).not.toBeNull();
    }).toThrow();

    expect(() => {
      expect('string value').toBeNull();
    }).toThrow();
  });

  test('toBeLessThan', () => {
    expect(1).toBeLessThan(2);

    expect(1).not.toBeLessThan(1);

    expect(1).not.toBeLessThan(0);

    expect(() => {
      expect(1).toBeLessThan(0);
    }).toThrow();

    expect(() => {
      expect(1).toBeLessThan(1);
    }).toThrow();

    expect(() => {
      expect(1).not.toBeLessThan(2);
    }).toThrow();

    // Should always throw if the received value isn't a number
    expect(() => {
      expect('string value').toBeLessThan(1);
    }).toThrow();

    expect(() => {
      expect('string value').not.toBeLessThan(1);
    }).toThrow();

    // Should always throw if the expected value isn't a number
    expect(() => {
      // $FlowExpectedError[incompatible-type]
      expect(1).toBeLessThan('string value');
    }).toThrow();

    expect(() => {
      // $FlowExpectedError[incompatible-type]
      expect(1).not.toBeLessThan('string value');
    }).toThrow();
  });

  test('toBeLessThanOrEqual', () => {
    expect(1).toBeLessThanOrEqual(1);
    expect(1).toBeLessThanOrEqual(2);

    expect(1).not.toBeLessThanOrEqual(0.8);

    expect(() => {
      expect(1).not.toBeLessThanOrEqual(1);
    }).toThrow();

    expect(() => {
      expect(1).not.toBeLessThanOrEqual(2);
    }).toThrow();

    // Should always throw if the received value isn't a number
    expect(() => {
      expect('string value').toBeLessThanOrEqual(1);
    }).toThrow();

    expect(() => {
      expect('string value').not.toBeLessThanOrEqual(1);
    }).toThrow();

    // Should always throw if the expected value isn't a number
    expect(() => {
      // $FlowExpectedError[incompatible-type]
      expect(1).toBeLessThanOrEqual('string value');
    }).toThrow();

    expect(() => {
      // $FlowExpectedError[incompatible-type]
      expect(1).not.toBeLessThanOrEqual('string value');
    }).toThrow();
  });

  test('toBeGreaterThan', () => {
    expect(1).toBeGreaterThan(0);

    expect(1).not.toBeGreaterThan(1);

    expect(1).not.toBeGreaterThan(2);

    expect(() => {
      expect(1).toBeGreaterThan(2);
    }).toThrow();

    expect(() => {
      expect(1).not.toBeGreaterThan(0);
    }).toThrow();

    // Should always throw if the received value isn't a number
    expect(() => {
      expect('string value').toBeGreaterThan(1);
    }).toThrow();

    expect(() => {
      expect('string value').not.toBeGreaterThan(1);
    }).toThrow();

    // Should always throw if the expected value isn't a number
    expect(() => {
      // $FlowExpectedError[incompatible-type]
      expect(1).toBeGreaterThan('string value');
    }).toThrow();

    expect(() => {
      // $FlowExpectedError[incompatible-type]
      expect(1).not.toBeGreaterThan('string value');
    }).toThrow();
  });

  test('toBeGreaterThanOrEqual', () => {
    expect(1).toBeGreaterThanOrEqual(0);
    expect(1).toBeGreaterThanOrEqual(1);

    expect(1).not.toBeGreaterThanOrEqual(2);

    expect(() => {
      expect(1).not.toBeGreaterThanOrEqual(0);
    }).toThrow();

    expect(() => {
      expect(1).not.toBeGreaterThanOrEqual(1);
    }).toThrow();

    // Should always throw if the received value isn't a number
    expect(() => {
      expect('string value').toBeGreaterThanOrEqual(1);
    }).toThrow();

    expect(() => {
      expect('string value').not.toBeGreaterThanOrEqual(1);
    }).toThrow();

    // Should always throw if the expected value isn't a number
    expect(() => {
      // $FlowExpectedError[incompatible-type]
      expect(1).toBeGreaterThanOrEqual('string value');
    }).toThrow();

    expect(() => {
      // $FlowExpectedError[incompatible-type]
      expect(1).not.toBeGreaterThanOrEqual('string value');
    }).toThrow();
  });

  test('toContain', () => {
    expect('hello').toContain('he');
    expect('hello').not.toContain('lol');
    expect([1, 2, 3]).toContain(1);
    expect([1, 2, 3]).not.toContain(4);

    const obj = {a: 1};
    expect([obj, {a: 2}, {a: 3}]).toContain(obj);
    expect([obj]).not.toContain({a: 1});

    expect(() => {
      expect([]).toContain(obj);
    }).toThrow();

    expect(() => {
      expect('hello').not.toContain('e');
    }).toThrow();
  });

  test('toContainEqual', () => {
    expect('hello').toContainEqual('he');
    expect('hello').not.toContainEqual('lol');
    expect([1, 2, 3]).toContainEqual(1);
    expect([1, 2, 3]).not.toContainEqual(4);

    const obj = {a: 1};
    expect([obj, {a: 2}, {a: 3}]).toContainEqual(obj);
    expect([obj]).toContainEqual({a: 1});
    expect([[obj]]).toContainEqual([{a: 1}]);
    expect([obj]).not.toContainEqual({a: 2});

    expect(() => {
      expect([]).toContainEqual(obj);
    }).toThrow();

    expect(() => {
      expect([{a: 1}]).not.toContainEqual({a: 1});
    }).toThrow();
  });

  test('toHaveLength', () => {
    expect('hello').toHaveLength(5);
    expect('hello').not.toHaveLength(6);
    expect([1, 2, 3]).toHaveLength(3);
    expect([1, 2, 3]).not.toHaveLength(4);

    expect(() => {
      expect('asd').toHaveLength(4);
    }).toThrow();

    expect(() => {
      expect([1]).not.toHaveLength(1);
    }).toThrow();

    // non string/array objects should always throw
    expect(() => {
      expect({length: 1}).toHaveLength(1);
    }).toThrow();
  });

  test('toMatch', () => {
    expect('hello').toMatch('he');
    expect('hello').toMatch(/he/);
    expect('hello').not.toMatch('lol');
    expect('hello').not.toMatch(/lol/);

    expect(() => {
      expect('hello').not.toMatch(/he/);
    }).toThrow('Expected hello not to match /he/');

    // Should always throw if the received value isn't a string
    expect(() => {
      expect(1).toMatch(/e/);
    }).toThrow();

    expect(() => {
      expect('grapefruits').not.toMatch('fruit');
    }).toThrow();
  });

  describe('toMatchSnapshot()', () => {
    test('primitive types', () => {
      expect(undefined).toMatchSnapshot();
      expect(null).toMatchSnapshot();
      expect(true).toMatchSnapshot();
      expect(1).toMatchSnapshot();
      expect(BigInt(1)).toMatchSnapshot();
      expect('foo').toMatchSnapshot();
      expect('foo\nbar').toMatchSnapshot('multiline');
      expect(Symbol('foo')).toMatchSnapshot();
    });

    test('complex types', () => {
      expect({foo: 'bar'}).toMatchSnapshot();
      expect(<span>hello</span>).toMatchSnapshot();
      expect(function foo() {}).toMatchSnapshot();
      expect(new Map([['foo', 'bar']])).toMatchSnapshot();
      expect(new Set([1, 2])).toMatchSnapshot();
      expect(new Date('2025-01-02')).toMatchSnapshot();
      expect(new Error()).toMatchSnapshot();
      expect(new RegExp('asd')).toMatchSnapshot();
      // TODO(T245412835): uncomment this once we support Hermes V1 in OSS fantom.
      // expect(new Promise(() => {})).toMatchSnapshot();
    });

    test('named snapshots', () => {
      expect({a: 'b'}).toMatchSnapshot('named snapshot');
    });
  });

  describe('toMatchInlineSnapshot()', () => {
    test('primitive types', () => {
      expect(42).toMatchInlineSnapshot(`42`);
      expect('hello').toMatchInlineSnapshot(`"hello"`);
      expect(true).toMatchInlineSnapshot(`true`);
      expect(null).toMatchInlineSnapshot(`null`);
      expect(undefined).toMatchInlineSnapshot(`undefined`);
      expect('foo\nbar').toMatchInlineSnapshot(`
        "foo
        bar"
      `);
    });

    test('complex types', () => {
      expect({foo: 'bar'}).toMatchInlineSnapshot(`
        Object {
          "foo": "bar",
        }
      `);
      expect(new Map([['foo', 'bar']])).toMatchInlineSnapshot(`
        Map {
          "foo" => "bar",
        }
      `);
      expect(new Set([1, 2])).toMatchInlineSnapshot(`
        Set {
          1,
          2,
        }
      `);
      expect(new Date('2025-01-02')).toMatchInlineSnapshot(
        `2025-01-02T00:00:00.000Z`,
      );
      expect(new Error()).toMatchInlineSnapshot(`[Error]`);
      expect(new RegExp('asd')).toMatchInlineSnapshot(`/asd/`);
      expect(function foo() {}).toMatchInlineSnapshot(`[Function foo]`);
    });

    test('JSX elements', () => {
      expect(<span>hello</span>).toMatchInlineSnapshot(`
        <span>
          hello
        </span>
      `);
      expect(
        <div>
          <span>nested</span>
        </div>,
      ).toMatchInlineSnapshot(`
        <div>
          <span>
            nested
          </span>
        </div>
      `);
    });
  });
});
