/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @format
 * @noflow
 */

'use strict';

const {spawnSync} = require('node:child_process');
const fs = require('node:fs');
const os = require('node:os');
const path = require('node:path');

const SCRIPTS = path.resolve(__dirname, '..');

let root;

beforeEach(() => {
  root = fs.mkdtempSync(path.join(os.tmpdir(), 'react-native-xcode-'));
});

afterEach(() => {
  fs.rmSync(root, {recursive: true, force: true});
});

function write(file, content, mode) {
  fs.mkdirSync(path.dirname(file), {recursive: true});
  fs.writeFileSync(file, content, {mode});
}

function installPackages(nodeModules) {
  for (const script of [
    'react-native-xcode.sh',
    'node-binary.sh',
    'xcode/asset-catalog.sh',
  ]) {
    write(
      path.join(nodeModules, 'react-native', 'scripts', script),
      fs.readFileSync(path.join(SCRIPTS, script)),
      0o755,
    );
  }
  const hermesCompiler = path.join(nodeModules, 'hermes-compiler');
  write(path.join(hermesCompiler, 'package.json'), '{}');
  write(
    path.join(hermesCompiler, 'hermesc', 'osx-bin', 'hermesc'),
    '#!/bin/bash\nwhile [[ "$1" != "-out" ]]; do shift; done\necho bytecode > "$2"\n',
    0o755,
  );
}

// A Release build of an app that has no Pods directory.
function bundle() {
  const products = path.join(root, 'products');
  fs.mkdirSync(path.join(products, 'App.app'), {recursive: true});
  const cli = path.join(root, 'cli.js');
  write(
    cli,
    `const out = process.argv[process.argv.indexOf('--bundle-output') + 1];
     require('node:fs').writeFileSync(out, 'javascript');`,
  );
  const result = spawnSync(
    '/bin/bash',
    [
      path.join(
        root,
        'node_modules',
        'react-native',
        'scripts',
        'react-native-xcode.sh',
      ),
    ],
    {
      encoding: 'utf8',
      env: {
        PATH: process.env.PATH,
        NODE_BINARY: process.execPath,
        CLI_PATH: cli,
        CONFIGURATION: 'Release',
        CONFIGURATION_BUILD_DIR: products,
        PLATFORM_NAME: 'iphonesimulator',
        PROJECT_DIR: path.join(root, 'ios'),
        PROJECT_ROOT: root,
        UNLOCALIZED_RESOURCES_FOLDER_PATH: 'App.app',
      },
    },
  );
  const output = path.join(products, 'App.app', 'main.jsbundle');
  return {
    stderr: result.stderr,
    bundle: fs.existsSync(output) ? fs.readFileSync(output, 'utf8') : null,
  };
}

describe('react-native-xcode.sh without CocoaPods', () => {
  it('finds hermesc when node_modules is hoisted', () => {
    installPackages(path.join(root, 'node_modules'));

    const {bundle: output, stderr} = bundle();

    expect({output, stderr}).toMatchObject({output: 'bytecode\n'});
  });

  it('finds hermesc when react-native is a pnpm symlink', () => {
    const nodeModules = path.join(root, 'node_modules');
    const store = path.join(
      nodeModules,
      '.pnpm',
      'react-native@0.89.0_abc123',
      'node_modules',
    );
    installPackages(store);
    fs.symlinkSync(
      path.join(store, 'react-native'),
      path.join(nodeModules, 'react-native'),
    );

    const {bundle: output, stderr} = bundle();

    expect({output, stderr}).toMatchObject({output: 'bytecode\n'});
  });
});
