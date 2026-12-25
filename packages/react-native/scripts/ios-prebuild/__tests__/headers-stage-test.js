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

// The compose path hands its staged ReactNativeHeaders tree to xcodebuild;
// capture that tree instead so the test runs without Xcode.
let mockCapturedStage = '';
jest.mock('../headers-xcframework', () => {
  const actual = jest.requireActual<{...}>('../headers-xcframework');
  return {
    ...actual,
    composeHeadersOnlyXcframework: (
      outDir: string,
      name: string,
      stage: string,
    ): string => {
      require('node:fs').cpSync(stage, mockCapturedStage, {recursive: true});
      return require('node:path').join(outDir, `${name}.xcframework`);
    },
  };
});

// Composing React.framework writes its resource plists through plutil.
jest.mock('node:child_process', () => require('./plutil-stand-in'));

const {STAGED_MARKER} = require('../file-tree');
const {
  buildReactNativeHeadersXcframework,
  computeSpecPlan,
  emitReactFrameworkHeaders,
} = require('../headers-compose');
const {
  REACT_FRAMEWORK_DIR,
  REACT_NATIVE_HEADERS_DIR,
  stagePublicHeaders,
} = require('../headers-stage');
const fs = require('node:fs');
const os = require('node:os');
const path = require('node:path');

// react-native package root (…/scripts/ios-prebuild/__tests__ -> …)
const RN_PATH = path.resolve(__dirname, '..', '..', '..');

const listFiles = (dir: string): Array<string> =>
  fs
    .readdirSync(dir, {recursive: true})
    .map(String)
    .filter(rel => rel !== STAGED_MARKER)
    .filter(rel => !fs.lstatSync(path.join(dir, rel)).isDirectory())
    .sort();

// Relative path -> bytes, read through symlinks.
const readTree = (dir: string): Map<string, string> =>
  new Map(
    listFiles(dir).map(rel => [
      rel,
      fs.readFileSync(path.join(dir, rel)).toString('base64'),
    ]),
  );

describe('stagePublicHeaders', () => {
  let tmp = '';
  let composedFramework = '';
  let hermesHeaders = '';
  const originalCwd = process.cwd();

  // Runs the xcframework compose path and returns where its React.framework
  // slice and its ReactNativeHeaders stage ended up.
  const compose = (withHermes: ?string) => {
    const xcfw = path.join(tmp, 'compose', 'React.xcframework');
    composedFramework = path.join(xcfw, 'ios-arm64', 'React.framework');
    fs.mkdirSync(composedFramework, {recursive: true});
    mockCapturedStage = path.join(tmp, 'compose', 'ReactNativeHeaders');
    const plan = computeSpecPlan(RN_PATH);
    emitReactFrameworkHeaders(xcfw, plan, RN_PATH);
    buildReactNativeHeadersXcframework(
      path.join(tmp, 'compose'),
      plan,
      RN_PATH,
      false,
      withHermes,
    );
    return {
      frameworkHeaders: path.join(composedFramework, 'Headers'),
      frameworkModules: path.join(composedFramework, 'Modules'),
      reactNativeHeaders: mockCapturedStage,
    };
  };

  beforeEach(() => {
    tmp = fs.mkdtempSync(path.join(os.tmpdir(), 'headers-stage-test-'));
    hermesHeaders = path.join(tmp, 'hermes-include');
    fs.mkdirSync(path.join(hermesHeaders, 'hermes', 'Public'), {
      recursive: true,
    });
    fs.writeFileSync(
      path.join(hermesHeaders, 'hermes', 'hermes.h'),
      '// hermes\n',
    );
    fs.writeFileSync(
      path.join(hermesHeaders, 'hermes', 'Public', 'RuntimeConfig.h'),
      '// config\n',
    );
    jest.spyOn(console, 'log').mockImplementation(() => {});
  });

  afterEach(() => {
    process.chdir(originalCwd);
    jest.restoreAllMocks();
    fs.rmSync(tmp, {recursive: true, force: true});
  });

  it.each(['symlink', 'copy'])(
    'stages the same tree the compose path ships (%s mode)',
    mode => {
      const composed = compose(null);
      const out = path.join(tmp, 'staged');

      stagePublicHeaders(RN_PATH, out, {mode});

      const framework = path.join(out, REACT_FRAMEWORK_DIR);
      expect(readTree(path.join(framework, 'Headers'))).toEqual(
        readTree(composed.frameworkHeaders),
      );
      expect(readTree(path.join(framework, 'Modules'))).toEqual(
        readTree(composed.frameworkModules),
      );
      expect(
        listFiles(framework).filter(rel => !/^(Headers|Modules)\//.test(rel)),
      ).toEqual([]);
      expect(readTree(path.join(out, REACT_NATIVE_HEADERS_DIR))).toEqual(
        readTree(composed.reactNativeHeaders),
      );
      expect(fs.readdirSync(out).sort()).toEqual(
        [REACT_FRAMEWORK_DIR, REACT_NATIVE_HEADERS_DIR, STAGED_MARKER].sort(),
      );
      expect(listFiles(composed.reactNativeHeaders).length).toBeGreaterThan(
        100,
      );
    },
  );

  it('folds Hermes headers in the way the compose path does', () => {
    const composed = compose(hermesHeaders);
    const out = path.join(tmp, 'staged');

    stagePublicHeaders(RN_PATH, out, {mode: 'symlink', hermesHeaders});

    const staged = readTree(path.join(out, REACT_NATIVE_HEADERS_DIR));
    expect(staged).toEqual(readTree(composed.reactNativeHeaders));
    expect(staged.has('hermes/Public/RuntimeConfig.h')).toBe(true);
  });

  it('symlinks source headers and writes generated files in symlink mode', () => {
    const out = path.join(tmp, 'staged');

    stagePublicHeaders(RN_PATH, out, {mode: 'symlink'});

    const framework = path.join(out, REACT_FRAMEWORK_DIR);
    const bridge = path.join(framework, 'Headers', 'RCTBridge.h');
    expect(fs.lstatSync(bridge).isSymbolicLink()).toBe(true);
    expect(fs.readlinkSync(bridge)).toBe(
      path.join(RN_PATH, 'React', 'Base', 'RCTBridge.h'),
    );
    for (const generated of [
      path.join(framework, 'Headers', 'React-umbrella.h'),
      path.join(framework, 'Modules', 'module.modulemap'),
      path.join(out, REACT_NATIVE_HEADERS_DIR, 'module.modulemap'),
    ]) {
      expect(fs.lstatSync(generated).isFile()).toBe(true);
    }
  });

  it('copies every file in copy mode', () => {
    const out = path.join(tmp, 'staged');

    stagePublicHeaders(RN_PATH, out, {mode: 'copy'});

    for (const rel of listFiles(out)) {
      expect(fs.lstatSync(path.join(out, rel)).isSymbolicLink()).toBe(false);
    }
  });

  it('changes nothing when run a second time, from any working directory', () => {
    const out = path.join(tmp, 'staged');
    process.chdir(tmp);

    const first = stagePublicHeaders(RN_PATH, out, {mode: 'symlink'});
    const symlinkSync = jest.spyOn(fs, 'symlinkSync');
    const writeFileSync = jest.spyOn(fs, 'writeFileSync');
    const second = stagePublicHeaders(RN_PATH, out, {mode: 'symlink'});

    expect(first.written).toBeGreaterThan(1000);
    expect(second).toEqual({
      written: 0,
      removed: 0,
      unchanged: first.written,
    });
    expect(symlinkSync).not.toHaveBeenCalled();
    expect(writeFileSync).not.toHaveBeenCalled();
  });
});
