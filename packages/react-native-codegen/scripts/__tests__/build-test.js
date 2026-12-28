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
const vm = require('node:vm');

describe('react-native-codegen build script', () => {
  let temporaryRoot;
  let packageDir;
  let sourceDir;
  let sourceFile;
  let babel;
  let prettier;
  let stdout;

  beforeEach(() => {
    temporaryRoot = fs.mkdtempSync(
      path.join(os.tmpdir(), '.react-native-codegen-build-test-'),
    );

    packageDir = path.join(temporaryRoot, 'packages', 'react-native-codegen');
    sourceDir = path.join(packageDir, 'src');

    fs.mkdirSync(sourceDir, {recursive: true});

    fs.copyFileSync(
      path.resolve(__dirname, '..', '..', 'build.prettierrc'),
      path.join(packageDir, 'build.prettierrc'),
    );

    babel = {
      transformFileSync: jest.fn(() => ({
        code: 'module.exports = "transformed";',
      })),
    };

    prettier = {
      format: jest.fn(async code => code),
    };

    stdout = {
      write: jest.fn(),
    };
  });

  afterEach(() => {
    fs.rmSync(temporaryRoot, {recursive: true, force: true});
  });

  async function runBuild(relativeFile, contents) {
    sourceFile = path.join(sourceDir, relativeFile);

    fs.mkdirSync(path.dirname(sourceFile), {recursive: true});
    fs.writeFileSync(sourceFile, contents);

    const scriptPath = path.join(packageDir, 'scripts', 'build.js');

    fs.mkdirSync(path.dirname(scriptPath), {recursive: true});

    const script = fs.readFileSync(
      path.resolve(__dirname, '..', 'build.js'),
      'utf8',
    );

    const mockedRequire = request => {
      switch (request) {
        case '@babel/core':
          return babel;
        case 'micromatch':
          return require('micromatch');
        case 'node:fs':
          return fs;
        case 'node:path':
          return path;
        case 'node:util':
          return require('node:util');
        case 'prettier':
          return prettier;
        case 'tinyglobby':
          return {
            globSync: jest.fn(() => [sourceFile]),
          };
        default:
          throw new Error(`Unexpected module requested: ${request}`);
      }
    };

    const context = {
      __dirname: path.dirname(scriptPath),
      require: mockedRequire,
      process: {
        argv: [],
        stdout,
      },
      Promise,
    };

    const execution = vm.runInNewContext(script, context, {
      filename: scriptPath,
    });

    await execution;

    return path.join(packageDir, 'lib', relativeFile);
  }

  test('transforms JavaScript files when the checkout is inside a hidden directory', async () => {
    const outputFile = await runBuild(
      path.join('parsers', 'example.js'),
      'module.exports = "original";\n',
    );

    expect(babel.transformFileSync).toHaveBeenCalledTimes(1);
    expect(babel.transformFileSync).toHaveBeenCalledWith(sourceFile, {});

    expect(prettier.format).toHaveBeenCalledTimes(1);

    expect(fs.readFileSync(outputFile, 'utf8')).toBe(
      'module.exports = "transformed";',
    );
  });

  test('ignores test files when the checkout is inside a hidden directory', async () => {
    const outputFile = await runBuild(
      path.join('__tests__', 'example-test.js'),
      'module.exports = "test";\n',
    );

    expect(babel.transformFileSync).not.toHaveBeenCalled();
    expect(fs.existsSync(outputFile)).toBe(false);
  });
});
