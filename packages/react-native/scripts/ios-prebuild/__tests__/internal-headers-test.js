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

const {STAGED_MARKER} = require('../file-tree');
const {
  INTERNAL_HEADER_SOURCES,
  PREBUILD_CODEGEN_HEADER_SOURCE,
  stageInternalHeaders,
} = require('../internal-headers');
const {createHeaderLinker, linkInternalHeaders} = require('../setup');
const fs = require('node:fs');
const os = require('node:os');
const path = require('node:path');

// react-native package root (…/scripts/ios-prebuild/__tests__ -> …)
const RN_PATH = path.resolve(__dirname, '..', '..', '..');

// The link() calls setup() made, in order, before the list became data.
// Spelled as on disk; the one correction is marked below.
const LEGACY_LINK_CALLS: Array<[string, ?string]> = [
  ['Libraries/WebSocket/', 'React'],
  ['React/Base', 'React'],
  ['React/Base/Surface', 'React'],
  ['React/CxxBridge', 'React'],
  ['React/CxxModule', 'React'],
  ['React/CxxUtils', 'React'],
  ['React/DevSupport', 'React'],
  ['React/Inspector', 'React'],
  ['React/I18n', 'React'],
  ['React/Views', 'React'],
  ['React/CoreModules', 'React'],
  ['React/Modules', 'React'],
  ['React/Fabric', 'React'],
  ['React/CoreModules', 'React'],
  ['React/Runtime', 'React'],
  ['React/Views/ScrollView', 'React'],
  ['React/Views/RefreshControl', 'React'],
  ['Libraries/Text', 'React'],
  ['Libraries/AppDelegate', null],
  ['ReactApple/Libraries/RCTFoundation/RCTDeprecation/Exported', 'React'],
  [
    'ReactApple/Libraries/RCTFoundation/RCTDeprecation/Exported',
    'RCTDeprecation',
  ],
  ['Libraries/Required', 'RCTRequired'],
  ['Libraries/TypeSafety', 'RCTTypeSafety'],
  ['Libraries/Text', 'React'],
  ['Libraries/Image', 'React'],
  ['Libraries/Network', 'React'],
  ['Libraries/Blob', 'React'],
  ['Libraries/NativeAnimation', 'React'],
  ['Libraries/LinkingIOS', 'React'],
  ['Libraries/Settings', 'React'],
  ['Libraries/PushNotificationIOS', 'React'],
  ['Libraries/Settings', 'React'],
  ['Libraries/Vibration', 'React'],
  ['ReactCommon/hermes', 'reacthermes'],
  ['ReactCommon/hermes', 'jsireact'],
  ['ReactCommon/react/renderer/imagemanager', 'react/renderer/imagemanager'],
  ['ReactCommon/react/renderer/imagemanager/React', 'React'],
  // setup() spelled the source ReactCommon/yoga/Yoga, which resolves only on a
  // case-insensitive volume; the namespace is the include path and stays.
  ['ReactCommon/yoga/yoga', 'ReactCommon/yoga/Yoga'],
  ['ReactCommon/callinvoker', 'ReactCommon'],
  ['ReactCommon/callinvoker/React', 'React'],
  ['ReactCommon/react/renderer/componentregistry', null],
  ['ReactCommon/react/renderer/componentregistry/React', 'React'],
  ['ReactCommon/react/renderer/core', null],
  ['ReactCommon/react/renderer/core/React', 'React'],
  ['ReactCommon/react/renderer/components/image/React', 'React'],
  ['ReactCommon/react/renderer/mapbuffer/React', 'React'],
  ['ReactCommon/react/bridging', null],
  ['ReactCommon/react/bridging/React', 'React'],
  ['ReactCommon/react/timing', null],
  ['ReactCommon/react/timing/React', 'React'],
  ['ReactCommon/react/utils', null],
  ['ReactCommon/react/utils/React', 'React'],
  ['ReactCommon/react/debug', null],
  ['ReactCommon/react/debug/React', 'React'],
  ['ReactCommon/react/renderer/debug', null],
  ['ReactCommon/react/renderer/debug/React', 'React'],
  ['ReactCommon/react/featureflags', null],
  ['ReactCommon/react/renderer/graphics', null],
  [
    'ReactCommon/react/renderer/graphics/platform/ios',
    'ReactCommon/react/renderer/graphics',
  ],
  [
    'ReactCommon/react/renderer/graphics/platform/apple',
    'ReactCommon/react/renderer/graphics',
  ],
  ['ReactCommon/react/nativemodule/core', 'ReactCommon'],
  ['ReactCommon/react/nativemodule/core/React', 'React'],
  ['ReactCommon/react/nativemodule/core/platform/ios', 'ReactCommon'],
  ['ReactCommon/react/utils/platform/ios', 'ReactCommon/react/utils'],
  ['ReactCommon/react/runtime', null],
  ['ReactCommon/react/runtime/platform/ios', 'ReactCommon/react/runtime'],
  ['ReactCommon/jsitooling/react/runtime', 'ReactCommon/react/runtime'],
  ['ReactCommon/react/renderer/components/legacyviewmanagerinterop', null],
  ['ReactCommon/react/renderer/components/view', null],
  ['ReactCommon/react/renderer/components/view/React', 'React'],
  [
    'ReactCommon/react/renderer/components/view/platform/cxx',
    'ReactCommon/react/renderer/components/view',
  ],
  ['ReactCommon/react/renderer/mounting', null],
  ['ReactCommon/react/renderer/attributedstring', null],
  ['ReactCommon/runtimeexecutor/ReactCommon', 'ReactCommon'],
  ['ReactCommon/runtimeexecutor/React', 'React'],
  ['ReactCommon/jsinspector-modern', null],
  ['ReactCommon/cxxreact', null],
  ['ReactCommon/cxxreact/React', 'React'],
  ['.build/codegen/build/generated/ios', 'ReactCodegen'],
];

const listFiles = (dir: string): Array<string> =>
  fs
    .readdirSync(dir, {recursive: true})
    .map(String)
    .filter(rel => rel !== STAGED_MARKER)
    .filter(rel => !fs.lstatSync(path.join(dir, rel)).isDirectory())
    .sort();

describe('INTERNAL_HEADER_SOURCES', () => {
  it('lists the folders setup() linked, in order, without repeats', () => {
    // A repeated call staged nothing: every target it could write was already
    // claimed by its first occurrence.
    const seen = new Set<string>();
    const expected = [];
    for (const [source, namespace] of LEGACY_LINK_CALLS.slice(0, -1)) {
      const key = `${source}\u0000${namespace ?? ''}`;
      if (!seen.has(key)) {
        seen.add(key);
        expected.push(namespace == null ? {source} : {source, namespace});
      }
    }

    expect(INTERNAL_HEADER_SOURCES).toEqual(expected);
    expect(PREBUILD_CODEGEN_HEADER_SOURCE).toEqual({
      source: '.build/codegen/build/generated/ios',
      namespace: 'ReactCodegen',
    });
  });

  it('names source folders with the case they have on disk', () => {
    for (const {source} of INTERNAL_HEADER_SOURCES) {
      let parent = RN_PATH;
      for (const segment of source.split('/').filter(Boolean)) {
        expect(fs.readdirSync(parent)).toContain(segment);
        parent = path.join(parent, segment);
      }
    }
  });
});

describe('linkInternalHeaders', () => {
  let tmp = '';

  beforeEach(() => {
    tmp = fs.mkdtempSync(path.join(os.tmpdir(), 'link-internal-test-'));
  });

  afterEach(() => {
    jest.restoreAllMocks();
    fs.rmSync(tmp, {recursive: true, force: true});
  });

  it('links the same farm as the legacy link() calls', () => {
    jest.spyOn(console, 'warn').mockImplementation(() => {});
    const legacy = path.join(tmp, 'legacy');
    const current = path.join(tmp, 'current');
    fs.mkdirSync(legacy);
    fs.mkdirSync(current);

    const link = createHeaderLinker(RN_PATH, legacy, () => {});
    for (const [source, namespace] of LEGACY_LINK_CALLS) {
      link(source, namespace);
    }
    linkInternalHeaders(RN_PATH, current, () => {});

    const legacyFiles = listFiles(legacy);
    expect(legacyFiles.length).toBeGreaterThan(500);
    expect(listFiles(current)).toEqual(legacyFiles);
    for (const rel of legacyFiles) {
      expect(fs.statSync(path.join(current, rel)).ino).toBe(
        fs.statSync(path.join(legacy, rel)).ino,
      );
    }
  });
});

describe('stageInternalHeaders', () => {
  let tmp = '';
  let root = '';
  let out = '';
  const originalCwd = process.cwd();

  const write = (relPath: string, contents: string = ''): string => {
    const file = path.join(root, relPath);
    fs.mkdirSync(path.dirname(file), {recursive: true});
    fs.writeFileSync(file, contents);
    return file;
  };

  const staged = (relPath: string): string => path.join(out, relPath);

  beforeEach(() => {
    tmp = fs.mkdtempSync(path.join(os.tmpdir(), 'stage-internal-test-'));
    root = path.join(tmp, 'react-native');
    out = path.join(tmp, 'out', 'headers');
    fs.mkdirSync(root, {recursive: true});
  });

  afterEach(() => {
    process.chdir(originalCwd);
    jest.restoreAllMocks();
    fs.rmSync(tmp, {recursive: true, force: true});
  });

  it('symlinks every header setup() hard links, to the same source file', () => {
    jest.spyOn(console, 'warn').mockImplementation(() => {});
    const hardLinks = path.join(tmp, 'hard-links');
    fs.mkdirSync(hardLinks);
    const link = createHeaderLinker(RN_PATH, hardLinks, () => {});
    for (const {source, namespace} of INTERNAL_HEADER_SOURCES) {
      link(source, namespace);
    }

    stageInternalHeaders(RN_PATH, out);

    const expected = listFiles(hardLinks);
    expect(expected.length).toBeGreaterThan(500);
    expect(listFiles(out)).toEqual(expected);
    for (const rel of expected) {
      expect(fs.lstatSync(staged(rel)).isSymbolicLink()).toBe(true);
      expect(fs.statSync(staged(rel)).ino).toBe(
        fs.statSync(path.join(hardLinks, rel)).ino,
      );
    }
  });

  it('resolves paths against the given root, not the working directory', () => {
    const source = write('React/Base/RCTBridge.h');
    process.chdir(tmp);

    stageInternalHeaders(root, out, [
      {source: 'React/Base', namespace: 'React'},
    ]);

    expect(fs.readlinkSync(staged('React/RCTBridge.h'))).toBe(source);
  });

  it('accepts a relative root and output folder', () => {
    const source = write('React/Base/RCTBridge.h');
    process.chdir(tmp);

    stageInternalHeaders('react-native', 'out/headers', [
      {source: 'React/Base', namespace: 'React'},
    ]);

    // The working directory is the real path, so tmp's /var alias is gone.
    expect(fs.realpathSync(fs.readlinkSync(staged('React/RCTBridge.h')))).toBe(
      fs.realpathSync(source),
    );
  });

  it('keeps the source path when a folder has no namespace', () => {
    const source = write('ReactCommon/cxxreact/JSExecutor.h');
    write('ReactCommon/cxxreact/nested/Nested.h');

    stageInternalHeaders(root, out, [{source: 'ReactCommon/cxxreact'}]);

    expect(fs.readlinkSync(staged('ReactCommon/cxxreact/JSExecutor.h'))).toBe(
      source,
    );
    expect(fs.existsSync(staged('ReactCommon/cxxreact/nested/Nested.h'))).toBe(
      true,
    );
  });

  it('changes nothing when run a second time', () => {
    write('React/Base/RCTBridge.h');
    write('React/Views/RCTView.h');
    const sources = [
      {source: 'React/Base', namespace: 'React'},
      {source: 'React/Views', namespace: 'React'},
    ];
    stageInternalHeaders(root, out, sources);
    const mtime = fs.lstatSync(staged('React/RCTView.h')).mtimeMs;
    const symlinkSync = jest.spyOn(fs, 'symlinkSync');
    const unlinkSync = jest.spyOn(fs, 'unlinkSync');
    const rmSync = jest.spyOn(fs, 'rmSync');

    const stats = stageInternalHeaders(root, out, sources);

    expect(stats).toEqual({written: 0, removed: 0, unchanged: 2});
    expect(symlinkSync).not.toHaveBeenCalled();
    expect(unlinkSync).not.toHaveBeenCalled();
    expect(rmSync).not.toHaveBeenCalled();
    expect(fs.lstatSync(staged('React/RCTView.h')).mtimeMs).toBe(mtime);
  });

  it('removes the link of a header whose source was deleted', () => {
    write('React/Base/RCTBridge.h');
    const removed = write('React/Base/RCTOld.h');
    const sources = [{source: 'React/Base', namespace: 'React'}];
    stageInternalHeaders(root, out, sources);
    fs.rmSync(removed);

    const stats = stageInternalHeaders(root, out, sources);

    expect(stats.removed).toBe(1);
    expect(listFiles(out)).toEqual(['React/RCTBridge.h']);
  });

  it('keeps the header staged first when two sources collide on one target', () => {
    const umbrella = write('callinvoker/React/CallInvoker.h', '// umbrella\n');
    write('callinvoker/ReactCommon/CallInvoker.h', '// interface\n');

    stageInternalHeaders(root, out, [
      {source: 'callinvoker/React', namespace: 'ReactCommon'},
      {source: 'callinvoker/ReactCommon', namespace: 'ReactCommon'},
    ]);

    expect(fs.readlinkSync(staged('ReactCommon/CallInvoker.h'))).toBe(umbrella);
  });

  it('flattens subfolders into the namespace and skips test and platform folders', () => {
    write('React/Base/RCTBridge.h');
    write('React/Base/Surface/RCTSurface.h');
    write('React/Base/RCTBridge.mm');
    for (const folder of ['__tests__', 'tests', 'platform']) {
      write(`React/Base/${folder}/RCTSkipped.h`);
    }

    stageInternalHeaders(root, out, [
      {source: 'React/Base', namespace: 'React'},
    ]);

    expect(listFiles(out)).toEqual(['React/RCTBridge.h', 'React/RCTSurface.h']);
  });

  it('warns and skips a source folder that does not exist', () => {
    const warn = jest.spyOn(console, 'warn').mockImplementation(() => {});
    write('React/Base/RCTBridge.h');

    stageInternalHeaders(root, out, [
      {source: 'React/Profiler', namespace: 'React'},
      {source: 'React/Base', namespace: 'React'},
    ]);

    expect(warn).toHaveBeenCalledWith(
      expect.stringContaining('React/Profiler'),
    );
    expect(listFiles(out)).toEqual(['React/RCTBridge.h']);
  });
});
