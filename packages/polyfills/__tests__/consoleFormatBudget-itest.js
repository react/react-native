/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @format
 */

describe('console.log of values over the formatting budget', () => {
  let logFn: JestMockFn<Array<unknown>, void>;

  beforeEach(() => {
    logFn = jest
      .spyOn(global, 'nativeLoggingHook')
      .mockImplementation(() => {});
  });

  afterEach(() => jest.restoreAllMocks());

  function format(value: unknown): string {
    console.log(value);
    return String(logFn.mock.lastCall?.[0]);
  }

  it('summarizes the remaining items of an array', () => {
    const output = format(Array.from({length: 10000}, (_, i) => i));

    expect(output).toContain('[ 0,');
    expect(output).toContain(' 198,');
    expect(output).toContain('... 9800 more items ]');
    expect(output.match(/TOO BIG/g)).toHaveLength(1);
  });

  it('summarizes the remaining keys of an object', () => {
    const output = format(
      Object.fromEntries(Array.from({length: 1000}, (_, i) => [`key${i}`, i])),
    );

    expect(output).toContain('key198: 198');
    expect(output).toContain('... 800 more items }');
  });

  it('prints values within the budget in full', () => {
    const output = format(Array.from({length: 199}, (_, i) => i));

    expect(output).toContain(' 198 ]');
    expect(output).not.toContain('more item');
    expect(output).not.toContain('TOO BIG');
  });
});
