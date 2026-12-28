/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @noflow
 * @format
 */

'use strict';

const fs = require('node:fs');
const os = require('node:os');
const path = require('node:path');

describe('buildFile', () => {
  let temporaryRoot;
  let packagesDir;
  let buildFile;
  let babel;
  let prettier;

  beforeEach(() => {
    jest.resetModules();

    // Put the temporary checkout under a hidden directory.
    temporaryRoot = fs.mkdtempSync(
      path.join(os.tmpdir(), '.react-native-build-test-'),
    );
    packagesDir = path.join(temporaryRoot, 'packages');

    jest.doMock('../../shared/babelRegister', () => ({
      registerForScript: jest.fn(),
    }));

    jest.doMock('../../shared/consts', () => ({
      PACKAGES_DIR: packagesDir,
      REPO_ROOT: temporaryRoot,
    }));

    jest.doMock('../config', () => ({
      buildConfig: {packages: {}},
      getBabelConfig: jest.fn(() => ({})),
      getBuildOptions: jest.fn(() => ({
        emitFlowDefs: false,
        emitTypeScriptDefs: false,
      })),
      getTypeScriptCompilerOptions: jest.fn(() => ({})),
    }));

    jest.doMock('@babel/core', () => ({
      transformFileAsync: jest.fn(async () => ({
        code: 'module.exports = "transformed";',
      })),
    }));

    jest.doMock('prettier', () => ({
      format: jest.fn(async code => code),
    }));

    ({buildFile} = require('../build'));

    babel = require('@babel/core');
    prettier = require('prettier');
  });

  afterEach(() => {
    jest.resetModules();
    jest.dontMock('../../shared/babelRegister');
    jest.dontMock('../../shared/consts');
    jest.dontMock('../config');
    jest.dontMock('@babel/core');
    jest.dontMock('prettier');

    fs.rmSync(temporaryRoot, {recursive: true, force: true});
  });

  test('transforms JavaScript files when the checkout is inside a hidden directory', async () => {
    const sourceDir = path.join(packagesDir, 'example-package', 'src');
    const sourceFile = path.join(sourceDir, 'example.js');

    fs.mkdirSync(sourceDir, {recursive: true});
    fs.writeFileSync(sourceFile, '/* @flow */\nmodule.exports = "original";\n');

    await buildFile(sourceFile, {silent: true});

    const outputFile = path.join(
      packagesDir,
      'example-package',
      'dist',
      'example.js',
    );

    expect(babel.transformFileAsync).toHaveBeenCalledTimes(1);
    expect(babel.transformFileAsync).toHaveBeenCalledWith(
      sourceFile,
      expect.any(Object),
    );
    expect(prettier.format).toHaveBeenCalledTimes(1);
    expect(fs.readFileSync(outputFile, 'utf8')).toBe(
      'module.exports = "transformed";',
    );
  });

  test('ignores test files when the checkout is inside a hidden directory', async () => {
    const sourceDir = path.join(
      packagesDir,
      'example-package',
      'src',
      '__tests__',
    );
    const sourceFile = path.join(sourceDir, 'example-test.js');

    fs.mkdirSync(sourceDir, {recursive: true});
    fs.writeFileSync(sourceFile, 'module.exports = "test";\n');

    await buildFile(sourceFile, {silent: true});

    expect(babel.transformFileAsync).not.toHaveBeenCalled();
    expect(
      fs.existsSync(
        path.join(
          packagesDir,
          'example-package',
          'dist',
          '__tests__',
          'example-test.js',
        ),
      ),
    ).toBe(false);
  });
});
