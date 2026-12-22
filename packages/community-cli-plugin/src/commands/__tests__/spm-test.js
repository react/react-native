/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow
 * @format
 * @oncall react_native
 */

import spmCommand from '../spm';

const mockMain = jest.fn();
jest.mock('react-native/scripts/setup-apple-spm', () => ({main: mockMain}));

const run = (argv: Array<string>, args: {...}) =>
  // $FlowFixMe[incompatible-type] The command only reads `root`.
  spmCommand.func(argv, {root: __dirname}, args);

describe('react-native spm', () => {
  beforeEach(() => mockMain.mockClear());

  it('forwards --core to the setup script', async () => {
    // The CLI rejects a flag that is not declared.
    expect(spmCommand.options?.map(({name}) => name)).toContain(
      '--core <string>',
    );
    await run(['update'], {core: 'source'});
    expect(mockMain).toHaveBeenCalledWith(['update', '--core', 'source']);
  });

  it('passes no --core when it is omitted, so the recorded choice stays', async () => {
    await run([], {yes: true});
    expect(mockMain).toHaveBeenCalledWith(['--yes']);
  });
});
