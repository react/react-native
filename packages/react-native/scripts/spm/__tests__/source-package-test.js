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

jest.mock('node:child_process', () =>
  require('../../ios-prebuild/__tests__/plutil-stand-in'),
);

const {
  generateSourcePackage,
  readTargetSources,
  renderSourceManifest,
} = require('../source-package');
const {execFileSync} = require('node:child_process');
const fs = require('node:fs');
const os = require('node:os');
const path = require('node:path');

// react-native package root (…/scripts/spm/__tests__ -> …)
const RN_PATH = fs.realpathSync(path.resolve(__dirname, '..', '..', '..'));
const MANIFEST = fs.readFileSync(path.join(RN_PATH, 'Package.swift'), 'utf8');

const prefixMap = (packageRoot: string, name: string, source: string) =>
  `-fdebug-prefix-map=${packageRoot}/targets/${name}/src=${source}`;

const dumpOf = (targets: {[name: string]: Array<string>}): string =>
  JSON.stringify({
    targets: Object.keys(targets).map(name => ({
      name,
      settings: [
        {kind: {define: {_0: 'USE_HERMES=1'}}},
        ...targets[name].map(flag => ({kind: {unsafeFlags: {_0: [flag]}}})),
      ],
    })),
  });

describe('renderSourceManifest', () => {
  it("turns the source build on in react-native's own Package.swift", () => {
    const rendered = renderSourceManifest(MANIFEST, {
      reactNativeRoot: '/rn',
      packageRoot: '/app/ios/build/ReactNativeSource',
    });

    expect(rendered.split('\n')[0]).toBe(MANIFEST.split('\n')[0]);
    expect(rendered).toContain(
      'let SOURCE_BUILD: SourceBuild? = SourceBuild(reactNativeRoot: "/rn", ' +
        'packageRoot: "/app/ios/build/ReactNativeSource")',
    );
    expect(rendered).not.toContain('SourceBuild? = nil');
  });

  it('escapes paths for a Swift string', () => {
    expect(
      renderSourceManifest('// tools\nlet SOURCE_BUILD: SourceBuild? = nil', {
        reactNativeRoot: '/a "b"',
        packageRoot: '/c\\(d)',
      }),
    ).toContain('(reactNativeRoot: "/a \\"b\\"", packageRoot: "/c\\\\(d)")');
  });

  it('fails when the line it replaces is missing', () => {
    expect(() =>
      renderSourceManifest('// tools\n', {
        reactNativeRoot: '',
        packageRoot: '',
      }),
    ).toThrow('exactly once');
  });
});

describe('readTargetSources', () => {
  it('reads the source folder of every target', () => {
    const dump = dumpOf({
      A: ['-O2', prefixMap('/pkg', 'A', '/rn/React')],
      B: [prefixMap('/pkg', 'B', '/rn/a=b')],
    });
    expect([...readTargetSources(dump, '/pkg')]).toEqual([
      ['A', '/rn/React'],
      ['B', '/rn/a=b'],
    ]);
  });

  it('fails for a target without one', () => {
    expect(() => readTargetSources(dumpOf({A: ['-O2']}), '/pkg')).toThrow(
      'no source folder for target A',
    );
  });
});

describe('generateSourcePackage', () => {
  let tmp = '';
  let packageRoot = '';
  let targets: {[name: string]: string} = {};

  beforeEach(() => {
    tmp = fs.realpathSync(
      fs.mkdtempSync(path.join(os.tmpdir(), 'source-package-')),
    );
    packageRoot = path.join(tmp, 'ios', 'build', 'ReactNativeSource');
    fs.mkdirSync(path.join(tmp, 'deps'));
    fs.mkdirSync(path.join(tmp, 'hermes', 'hermes'), {recursive: true});
    fs.writeFileSync(path.join(tmp, 'hermes', 'hermes', 'hermes.h'), '');
    targets = {'React-Core': 'React', yoga: 'ReactCommon/yoga'};
    jest.spyOn(console, 'log').mockImplementation(() => {});
  });

  afterEach(() => {
    jest.restoreAllMocks();
    fs.rmSync(tmp, {recursive: true, force: true});
  });

  const generate = (codegenRoot: string = RN_PATH) =>
    generateSourcePackage({
      appRoot: path.join(tmp, 'ios'),
      reactNativeRoot: RN_PATH,
      depsHeaders: path.join(tmp, 'deps'),
      hermesHeaders: path.join(tmp, 'hermes'),
      prepareCodegen: () => ({root: codegenRoot, outputDir: ''}),
      dump: () =>
        dumpOf(
          Object.fromEntries(
            Object.keys(targets).map(name => [
              name,
              [prefixMap(packageRoot, name, path.join(RN_PATH, targets[name]))],
            ]),
          ),
        ),
    });
  const linkTarget = (relPath: string) =>
    fs.readlinkSync(path.join(packageRoot, relPath));

  it('links each target to its sources and gives it a private module map', () => {
    expect(generate()).toBe(packageRoot);

    expect(linkTarget('targets/React-Core/src')).toBe(
      path.join(RN_PATH, 'React'),
    );
    expect(linkTarget('targets/yoga/src')).toBe(
      path.join(RN_PATH, 'ReactCommon/yoga'),
    );
    expect(
      fs.readFileSync(
        path.join(packageRoot, 'targets/React-Core/include/module.modulemap'),
        'utf8',
      ),
    ).toBe('module RNSourceImpl_React_Core {\n  export *\n}\n');
    expect(linkTarget('ReactCommon')).toBe(path.join(RN_PATH, 'ReactCommon'));
    expect(linkTarget('deps-headers')).toBe(path.join(tmp, 'deps'));
    expect(linkTarget('hermes-headers')).toBe(path.join(tmp, 'hermes'));
  });

  it('drops a target that react-native no longer has', () => {
    generate();
    delete targets.yoga;
    generate();
    expect(fs.readdirSync(path.join(packageRoot, 'targets')).sort()).toEqual([
      '.rn-staged',
      'React-Core',
    ]);
    // The link went, not the sources behind it.
    expect(
      fs.existsSync(path.join(RN_PATH, 'ReactCommon/yoga/Yoga.podspec')),
    ).toBe(true);
  });

  it('leaves an unchanged package untouched', () => {
    generate();
    const mtimes = () =>
      ['Package.swift', 'targets/React-Core/include/module.modulemap'].map(
        relPath => fs.statSync(path.join(packageRoot, relPath)).mtimeMs,
      );
    const before = mtimes();
    generate();
    expect(mtimes()).toEqual(before);
  });

  it('keeps the previous package when a target has no sources', () => {
    generate();
    const manifest = path.join(packageRoot, 'Package.swift');
    const before = fs.readFileSync(manifest, 'utf8');
    targets.gone = 'ReactCommon/does-not-exist';
    expect(() => generate()).toThrow('sources of target gone are missing');
    expect(fs.readFileSync(manifest, 'utf8')).toBe(before);
    expect(fs.existsSync(path.join(packageRoot, 'targets/gone'))).toBe(false);
  });

  it('refuses to mix two copies of react-native', () => {
    expect(() => generate(tmp)).toThrow('another copy');
    expect(fs.existsSync(packageRoot)).toBe(false);
  });
});

// Needs SwiftPM, so it runs on macOS only.
const itOnMac = process.platform === 'darwin' ? it : it.skip;

describe("react-native's Package.swift as a source build", () => {
  itOnMac('describes targets SwiftPM can build into any app', () => {
    const dir = fs.mkdtempSync(path.join(os.tmpdir(), 'source-manifest-'));
    try {
      fs.writeFileSync(
        path.join(dir, 'Package.swift'),
        renderSourceManifest(MANIFEST, {
          reactNativeRoot: RN_PATH,
          packageRoot: '/pkg',
        }),
      );
      // An option for building the prebuilt React.xcframework: no effect here.
      process.env.RCT_ENABLE_PERFETTO = '1';
      const dump = execFileSync(
        'xcrun',
        ['swift', 'package', '--package-path', dir, 'dump-package'],
        {
          encoding: 'utf8',
          maxBuffer: 64 * 1024 * 1024,
        },
      );
      const {name, products, targets} = JSON.parse(dump);
      const sources = readTargetSources(dump, '/pkg');

      expect(name).toBe('ReactNativeSource');
      expect(products[0].type).toEqual({library: ['static']});
      expect(targets.length).toBeGreaterThan(50);
      for (const target of targets) {
        expect(target.type).toBe('regular');
        // Unique in the app's graph, except for the module an import names.
        expect(target.name).toMatch(/^(ReactNativeSource_[^/]+|RCTSwiftUI)$/);
        expect(target.publicHeadersPath).toBe('include');
        expect(fs.existsSync(sources.get(target.name) ?? '')).toBe(true);
      }
      expect(dump).not.toContain('WITH_PERFETTO');
      expect(dump).not.toContain('.build/');
    } finally {
      delete process.env.RCT_ENABLE_PERFETTO;
      fs.rmSync(dir, {recursive: true, force: true});
    }
  });
});
