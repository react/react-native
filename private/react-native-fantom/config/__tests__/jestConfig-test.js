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

const fantomJestConfig = require('../jest.config');
const {spawnSync} = require('node:child_process');
const fs = require('node:fs');
const os = require('node:os');
const path = require('node:path');

describe('Fantom module discovery', () => {
  it.each([
    'private/react-native-fantom/build/third-party/skia',
    'packages/react-native/sdks/hermes',
  ])('ignores duplicate packages in %s', ignoredDirectory => {
    const rootDir = fs.mkdtempSync(path.join(os.tmpdir(), 'fantom-haste-'));
    function write(relativePath: string, contents: string): string {
      const filename = path.join(rootDir, relativePath);
      fs.mkdirSync(path.dirname(filename), {recursive: true});
      fs.writeFileSync(filename, contents);
      return filename;
    }

    try {
      for (const root of fantomJestConfig.roots) {
        fs.mkdirSync(root.replace('<rootDir>', rootDir), {recursive: true});
      }
      for (const directory of ['first', 'second']) {
        write(
          `${ignoredDirectory}/${directory}/package.json`,
          JSON.stringify({name: 'external-typescript-test'}),
        );
        write(
          `${ignoredDirectory}/${directory}/__tests__/Generated-itest.js`,
          '',
        );
      }
      const sourceTest = write(
        'packages/react-native/src/__tests__/Source-itest.js',
        '',
      );
      const nearbyTest = write(
        'private/react-native-fantom/build-tools/__tests__/Tool-itest.js',
        '',
      );
      const result = spawnSync(
        process.execPath,
        [
          require.resolve('jest/bin/jest'),
          '--config',
          JSON.stringify({
            ...fantomJestConfig,
            rootDir,
            testRunner: require.resolve('jest-circus/runner'),
            reporters: [],
            globalSetup: undefined,
            globalTeardown: undefined,
            // Exercise module exclusion independently of test-path exclusion.
            testPathIgnorePatterns: [],
          }),
          '--listTests',
          '--json',
          '--runInBand',
          '--no-watchman',
          '--no-cache',
        ],
        {encoding: 'utf8'},
      );

      expect(result.error).toBeUndefined();
      expect(result.status).toBe(0);
      expect(result.stderr).not.toContain('Haste module naming collision');
      expect(JSON.parse(result.stdout).sort()).toEqual(
        [sourceTest, nearbyTest].sort(),
      );
    } finally {
      fs.rmSync(rootDir, {recursive: true, force: true});
    }
  });
});
