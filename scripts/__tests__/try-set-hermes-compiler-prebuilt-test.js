/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @noflow
 * @format
 */

const {
  validateHermesVersion,
} = require('../../packages/react-native/scripts/ios-prebuild/hermes-version');
const fs = require('node:fs');
const path = require('node:path');
const {runInNewContext} = require('node:vm');

const script = fs.readFileSync(
  path.join(__dirname, '../try-set-hermes-compiler-prebuilt.js'),
  'utf8',
);

function install(pin, version, yarnPath, publicVersion) {
  const execute = jest.fn();
  runInNewContext(script, {
    __dirname: path.join(__dirname, '..'),
    console: {log: jest.fn()},
    process: {
      execPath: 'node.exe',
      env: {
        REACT_NATIVE_CI_HERMES_VERSION: version,
        HERMES_VERSION: publicVersion,
        npm_execpath: yarnPath,
      },
    },
    require: filename => {
      if (filename === 'node:child_process') return {execFileSync: execute};
      if (filename === 'node:path') return path;
      if (filename === 'node:fs')
        return {
          readFileSync: () =>
            JSON.stringify({dependencies: {'hermes-compiler': pin}}),
        };
      return {validateHermesVersion};
    },
  });
  return execute;
}

it('installs the exact resolved compiler even if the npm tag has advanced', () => {
  expect(install('0.0.0', '1.2.3')).toHaveBeenCalledWith(
    'yarn',
    ['workspace', 'react-native', 'add', 'hermes-compiler@1.2.3', '--exact'],
    {stdio: 'inherit'},
  );
});
it('keeps the ordinary latest-v1 bootstrap when no resolved version is supplied', () => {
  expect(install('0.0.0').mock.calls[0][1]).toContain(
    'hermes-compiler@latest-v1',
  );
});
it('preserves the matching compiler pin without another install', () => {
  expect(install('1.2.3', '1.2.3')).not.toHaveBeenCalled();
});
it('rejects a resolved version that conflicts with the compiler pin', () => {
  expect(() => install('1.2.3', '9.9.9')).toThrow(
    'does not match resolved version',
  );
});
it.each(['^1.2.3', '1.2.3;echo bad', '1.2.3\nstatus=success'])(
  'rejects unsafe supplied compiler version %s',
  version => {
    expect(() => install('0.0.0', version)).toThrow('exact semantic version');
  },
);

it.each([undefined, '1.2.3'])(
  'launches the active Yarn JavaScript entry point on Windows (%s)',
  version => {
    const yarnPath = 'C:\\Program Files\\Yarn\\bin\\yarn.js';
    expect(install('0.0.0', version, yarnPath)).toHaveBeenCalledWith(
      'node.exe',
      [
        yarnPath,
        'workspace',
        'react-native',
        'add',
        `hermes-compiler@${version ?? 'latest-v1'}`,
        '--exact',
      ],
      {stdio: 'inherit'},
    );
  },
);

it.each(['nightly', 'latest-v1'])(
  'preserves the public HERMES_VERSION=%s option during Yarn install',
  publicVersion => {
    expect(
      install('1.2.3', undefined, undefined, publicVersion),
    ).not.toHaveBeenCalled();
    expect(
      install('0.0.0', undefined, undefined, publicVersion).mock.calls[0][1],
    ).toContain('hermes-compiler@latest-v1');
    expect(
      install('0.0.0', '1.2.3', undefined, publicVersion).mock.calls[0][1],
    ).toContain('hermes-compiler@1.2.3');
  },
);
