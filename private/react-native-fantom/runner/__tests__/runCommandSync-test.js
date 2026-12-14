/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @format
 */

import {
  HermesVariant,
  getBuckOptionsForHermes,
  getDebugInfoFromCommandResult,
  runCommandSync,
} from '../utils';
import path from 'node:path';

describe('getBuckOptionsForHermes', () => {
  it('enables native internal JavaScript for both Static Hermes variants', () => {
    const modifier =
      '--modifier=fbsource//xplat/hermes_common:internal_javascript_native[enabled]';
    expect(getBuckOptionsForHermes(HermesVariant.StaticHermesStable)).toContain(
      modifier,
    );
    expect(
      getBuckOptionsForHermes(HermesVariant.StaticHermesExperimental),
    ).toContain(modifier);
  });

  it('does not enable the modifier for legacy Hermes', () => {
    expect(getBuckOptionsForHermes(HermesVariant.Hermes)).not.toContain(
      '--modifier=fbsource//xplat/hermes_common:internal_javascript_native[enabled]',
    );
  });
});

describe('runCommandSync', () => {
  it('preserves the spawn error when the command cannot start', () => {
    const command = path.join(__dirname, 'nonexistent-fantom-executable');
    const result = runCommandSync(command, [], {});

    expect(result).toMatchObject({
      error: {code: 'ENOENT'},
      status: null,
      stdout: '',
      stderr: '',
    });
    expect(getDebugInfoFromCommandResult(result)).toContain('ENOENT');
  });

  it('returns output from a command that starts', () => {
    const result = runCommandSync(
      process.execPath,
      ['-e', 'process.stdout.write("output"); process.stderr.write("error")'],
      {},
    );

    expect(result).toMatchObject({
      status: 0,
      stdout: 'output',
      stderr: 'error',
    });
    expect(result.error).toBeUndefined();
  });
});
