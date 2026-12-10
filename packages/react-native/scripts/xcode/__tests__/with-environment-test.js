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

const WITH_ENVIRONMENT_SCRIPT = path.resolve(
  __dirname,
  '..',
  'with-environment.sh',
);

function makeTempDir() {
  return fs.mkdtempSync(path.join(os.tmpdir(), 'with-environment-test-'));
}

function createFakePathNode(rootDir) {
  const binDir = path.join(rootDir, 'bin');
  fs.mkdirSync(binDir, {recursive: true});
  const nodePath = path.join(binDir, 'node');
  fs.writeFileSync(nodePath, '#!/bin/sh\nexit 0\n', {mode: 0o755});
  return {binDir, nodePath};
}

function runWithEnvironment({cwd, env, pathDir}) {
  return spawnSync('bash', ['--noprofile', '--norc', WITH_ENVIRONMENT_SCRIPT], {
    cwd,
    encoding: 'utf8',
    env: {
      PATH: `${pathDir}${path.delimiter}/usr/bin${path.delimiter}/bin`,
      ...env,
    },
  });
}

describe('with-environment.sh', () => {
  let tmpDir;
  let fakeNode;

  beforeEach(() => {
    tmpDir = makeTempDir();
    fakeNode = createFakePathNode(tmpDir);
  });

  afterEach(() => {
    fs.rmSync(tmpDir, {recursive: true, force: true});
  });

  it('sources .xcode.env and .xcode.env.local from SRCROOT when CocoaPods variables are unset', () => {
    const srcRoot = path.join(tmpDir, 'ios');
    fs.mkdirSync(srcRoot, {recursive: true});
    fs.writeFileSync(
      path.join(srcRoot, '.xcode.env'),
      'export NODE_BINARY="fixture-base"\n',
    );
    fs.writeFileSync(
      path.join(srcRoot, '.xcode.env.local'),
      'export NODE_BINARY="fixture-local"\n',
    );

    const result = runWithEnvironment({
      cwd: srcRoot,
      env: {SRCROOT: srcRoot},
      pathDir: fakeNode.binDir,
    });

    expect(result.status).toBe(0);
    expect(result.stdout.trim()).toBe('Node found at: fixture-local');
  });

  it('sources .xcode.env.local from SRCROOT even when .xcode.env is absent', () => {
    const srcRoot = path.join(tmpDir, 'ios');
    fs.mkdirSync(srcRoot, {recursive: true});
    fs.writeFileSync(
      path.join(srcRoot, '.xcode.env.local'),
      'export NODE_BINARY="fixture-local-only"\n',
    );

    const result = runWithEnvironment({
      cwd: srcRoot,
      env: {SRCROOT: srcRoot},
      pathDir: fakeNode.binDir,
    });

    expect(result.status).toBe(0);
    expect(result.stdout.trim()).toBe('Node found at: fixture-local-only');
  });

  it('prefers PODFILE_DIR over PODS_ROOT and SRCROOT', () => {
    const podfileDir = path.join(tmpDir, 'podfile-dir');
    const podsParent = path.join(tmpDir, 'pods-parent');
    const podsRoot = path.join(podsParent, 'Pods');
    const srcRoot = path.join(tmpDir, 'src-root');
    fs.mkdirSync(podfileDir, {recursive: true});
    fs.mkdirSync(podsRoot, {recursive: true});
    fs.mkdirSync(srcRoot, {recursive: true});

    fs.writeFileSync(
      path.join(podfileDir, '.xcode.env'),
      'export NODE_BINARY="from-podfile-dir"\n',
    );
    fs.writeFileSync(
      path.join(podsParent, '.xcode.env'),
      'export NODE_BINARY="from-pods-root"\n',
    );
    fs.writeFileSync(
      path.join(srcRoot, '.xcode.env'),
      'export NODE_BINARY="from-srcroot"\n',
    );

    const result = runWithEnvironment({
      cwd: srcRoot,
      env: {
        PODFILE_DIR: podfileDir,
        PODS_ROOT: podsRoot,
        SRCROOT: srcRoot,
      },
      pathDir: fakeNode.binDir,
    });

    expect(result.status).toBe(0);
    expect(result.stdout.trim()).toBe('Node found at: from-podfile-dir');
  });

  it('prefers PODS_ROOT parent over SRCROOT when PODFILE_DIR is unset', () => {
    const podsParent = path.join(tmpDir, 'pods-parent');
    const podsRoot = path.join(podsParent, 'Pods');
    const srcRoot = path.join(tmpDir, 'src-root');
    fs.mkdirSync(podsRoot, {recursive: true});
    fs.mkdirSync(srcRoot, {recursive: true});

    fs.writeFileSync(
      path.join(podsParent, '.xcode.env'),
      'export NODE_BINARY="from-pods-root"\n',
    );
    fs.writeFileSync(
      path.join(srcRoot, '.xcode.env'),
      'export NODE_BINARY="from-srcroot"\n',
    );

    const result = runWithEnvironment({
      cwd: srcRoot,
      env: {
        PODS_ROOT: podsRoot,
        SRCROOT: srcRoot,
      },
      pathDir: fakeNode.binDir,
    });

    expect(result.status).toBe(0);
    expect(result.stdout.trim()).toBe('Node found at: from-pods-root');
  });

  it('falls back to PATH node without sourcing ./.local when no root variable is set', () => {
    const workDir = path.join(tmpDir, 'work');
    fs.mkdirSync(workDir, {recursive: true});
    fs.writeFileSync(
      path.join(workDir, '.local'),
      'export NODE_BINARY="unexpected-dot-local"\n',
    );

    const result = runWithEnvironment({
      cwd: workDir,
      env: {},
      pathDir: fakeNode.binDir,
    });

    expect(result.status).toBe(0);
    expect(result.stdout.trim()).toBe(`Node found at: ${fakeNode.nodePath}`);
  });
});
