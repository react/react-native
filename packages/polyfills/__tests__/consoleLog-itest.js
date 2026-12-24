/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @format
 */

const LOG_LEVELS = {
  trace: 0,
  info: 1,
  warn: 2,
  error: 3,
};

describe('console.log(...args)', () => {
  let logFn: JestMockFn<Array<unknown>, void>;

  beforeEach(() => {
    logFn = jest
      .spyOn(global, 'nativeLoggingHook')
      .mockImplementation(() => {});
  });

  afterEach(() => jest.restoreAllMocks());

  it('should print primitive values', () => {
    console.log('string', 1, true, null, undefined);

    expect(logFn).toHaveBeenCalledTimes(1);
    expect(logFn.mock.lastCall).toEqual([
      "'string', 1, true, null, undefined",
      LOG_LEVELS.info,
    ]);
  });

  it('should print bigints', () => {
    console.log(BigInt(10), {id: BigInt(-5)}, [BigInt(0)]);

    expect(logFn).toHaveBeenCalledTimes(1);
    expect(logFn.mock.lastCall).toEqual([
      '10n, { id: -5n }, [ 0n ]',
      LOG_LEVELS.info,
    ]);
  });

  it('should print symbols', () => {
    console.log(Symbol('foo'), {type: Symbol.for('bar')}, [Symbol()]);

    expect(logFn).toHaveBeenCalledTimes(1);
    expect(logFn.mock.lastCall).toEqual([
      'Symbol(foo), { type: Symbol(bar) }, [ Symbol() ]',
      LOG_LEVELS.info,
    ]);
  });
});
