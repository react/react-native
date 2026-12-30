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

const {
  addPreActionToScheme,
  buildEmbedFrameworksScript,
  buildSchemePreActionScript,
  buildSyncAutolinkingScript,
  ensureStubPackages,
  flavorForBuildConfiguration,
  frameworkConditionalSettings,
  generateReactNativeXcconfig,
  generateXcscheme,
  readScriptPhasesManifest,
} = require('../generate-spm-xcodeproj');
const {DOMParser} = require('@xmldom/xmldom');
const {execFileSync, spawnSync} = require('node:child_process');
const fs = require('node:fs');
const os = require('node:os');
const path = require('node:path');
const plist = require('plist');

const FRAMEWORK = {
  id: 'react',
  frameworkName: 'React',
  executableName: 'React',
  artifactRelativePath: 'React.xcframework',
  slices: [
    {
      sdk: 'iphoneos*',
      platform: 'ios',
      variant: null,
      architectures: ['arm64'],
      libraryIdentifier: 'ios-arm64',
      libraryPath: 'React.framework',
      binaryPath: 'React.framework/React',
    },
    {
      sdk: 'iphonesimulator*',
      platform: 'ios',
      variant: 'simulator',
      architectures: ['arm64', 'x86_64'],
      libraryIdentifier: 'ios-arm64_x86_64-simulator',
      libraryPath: 'React.framework',
      binaryPath: 'React.framework/React',
    },
    {
      sdk: 'macosx*',
      platform: 'ios',
      variant: 'maccatalyst',
      architectures: ['arm64', 'x86_64'],
      libraryIdentifier: 'ios-arm64_x86_64-maccatalyst',
      libraryPath: 'React.framework',
      binaryPath: 'React.framework/React',
    },
  ],
};

// The pbxproj product references must follow the shared name constants: a
// product added there has to reach the app target, or the app links against a
// package product Xcode never references.
describe('SPM product references derive from the shared name constants', () => {
  // jest.doMock registers in the module registry beyond the isolateModules
  // scope, so the mocked constants must be dropped before the next test.
  afterEach(() => {
    jest.dontMock('../spm-utils');
    jest.resetModules();
  });

  it('includes a newly reserved React Native product', () => {
    jest.isolateModules(() => {
      jest.doMock('../spm-utils', () => {
        const actual = jest.requireActual('../spm-utils');
        return {
          ...actual,
          REACT_NATIVE_PRODUCTS: Object.freeze([
            ...actual.REACT_NATIVE_PRODUCTS,
            'ReactBrandNewHeaders',
          ]),
        };
      });
      const {buildSpmDependencyGraph} = require('../generate-spm-xcodeproj');
      const graph = buildSpmDependencyGraph(
        (section, id) => `${section}:${id}`,
      );
      expect(graph.products.map(p => p.product)).toContain(
        'ReactBrandNewHeaders',
      );
    });
  });

  it('references every React Native, aggregator and codegen product exactly once', () => {
    const {
      AUTOLINKED_PACKAGE_NAME,
      REACT_CODEGEN_APP_PRODUCTS,
      REACT_NATIVE_PRODUCTS,
    } = require('../spm-utils');
    const {buildSpmDependencyGraph} = require('../generate-spm-xcodeproj');
    const graph = buildSpmDependencyGraph((section, id) => `${section}:${id}`);
    expect(graph.products.map(p => p.product)).toEqual([
      ...REACT_NATIVE_PRODUCTS,
      AUTOLINKED_PACKAGE_NAME,
      ...REACT_CODEGEN_APP_PRODUCTS,
    ]);
  });
});

describe('scheme pre-action', () => {
  it('contains the sync script and target-scoped build environment', () => {
    const result = generateXcscheme(
      'MyApp',
      'TARGET_UUID',
      'MyApp',
      'SYNC_SENTINEL',
    );
    expect(result).toContain('<PreActions>');
    expect(result).toContain('SYNC_SENTINEL');
    expect(result).toContain('<EnvironmentBuildable>');
    expect(result).toContain('BlueprintIdentifier = "TARGET_UUID"');
  });

  it('XML-escapes the shell script', () => {
    const result = generateXcscheme(
      'MyApp',
      'TARGET_UUID',
      'MyApp',
      'echo "x" > /tmp/x 2>&1 < /tmp/in',
    );
    expect(result).toContain('&quot;');
    expect(result).toContain('&gt;');
    expect(result).toContain('&amp;');
    expect(result).toContain('&lt;');
  });

  function parsedSyncScript(xml) {
    return new DOMParser()
      .parseFromString(xml, 'text/xml')
      .getElementsByTagName('ActionContent')[0]
      .getAttribute('scriptText');
  }

  const MULTILINE_SCRIPT = 'set -e\n\tif [ "$A" ]; then\r\n  a && b < c\nfi';

  it('keeps line breaks and tabs when an XML parser reads the script', () => {
    const result = generateXcscheme(
      'MyApp',
      'TARGET_UUID',
      'MyApp',
      MULTILINE_SCRIPT,
    );
    expect(parsedSyncScript(result)).toBe(MULTILINE_SCRIPT);
  });

  it('encodes line breaks when it refreshes a script written with raw ones', () => {
    const legacy = generateXcscheme(
      'MyApp',
      'TARGET_UUID',
      'MyApp',
      'OLD',
    ).replace('scriptText = "OLD"', 'scriptText = "old\n# line 2"');
    const updated = addPreActionToScheme(
      legacy,
      'TARGET_UUID',
      MULTILINE_SCRIPT,
    );
    expect(parsedSyncScript(updated)).toBe(MULTILINE_SCRIPT);
  });

  it('refreshes stale script text and is idempotent', () => {
    const first = generateXcscheme(
      'MyApp',
      'TARGET_UUID',
      'MyApp',
      'OLD_SCRIPT',
    );
    const updated = addPreActionToScheme(first, 'TARGET_UUID', 'NEW_SCRIPT');
    expect(updated).toContain('NEW_SCRIPT');
    expect(updated).not.toContain('OLD_SCRIPT');
    expect(addPreActionToScheme(updated, 'TARGET_UUID', 'NEW_SCRIPT')).toBe(
      updated,
    );
  });

  // Xcode always runs a scheme pre-action's scriptText under the shell named
  // by shellToInvoke (default /bin/sh), independent of a
  // PBXShellScriptBuildPhase's own shellPath — the sync script needs bash
  // (`set -o pipefail`), so pin it here too.
  it('pins shellToInvoke to bash on a freshly generated scheme', () => {
    const result = generateXcscheme('MyApp', 'TARGET_UUID', 'MyApp', 'SCRIPT');
    expect(result).toContain('shellToInvoke = "/bin/bash"');
  });

  it('adds shellToInvoke to a scheme injected before this attribute existed', () => {
    // Simulates a scheme written by an older RN version — no shellToInvoke.
    const legacy = generateXcscheme(
      'MyApp',
      'TARGET_UUID',
      'MyApp',
      'SCRIPT',
    ).replace('\n               shellToInvoke = "/bin/bash">', '>');
    expect(legacy).not.toContain('shellToInvoke');
    const updated = addPreActionToScheme(legacy, 'TARGET_UUID', 'SCRIPT');
    expect(updated).toContain('shellToInvoke = "/bin/bash"');
    expect(addPreActionToScheme(updated, 'TARGET_UUID', 'SCRIPT')).toBe(
      updated,
    );
  });

  it('refreshes shellToInvoke when it appears before scriptText', () => {
    const reordered = generateXcscheme(
      'MyApp',
      'TARGET_UUID',
      'MyApp',
      'SCRIPT',
    ).replace(
      'scriptText = "SCRIPT"\n               shellToInvoke = "/bin/bash">',
      'shellToInvoke = "/bin/bash"\n               scriptText = "SCRIPT">',
    );
    const updated = addPreActionToScheme(reordered, 'TARGET_UUID', 'SCRIPT');
    expect(updated.match(/shellToInvoke/g)).toHaveLength(1);
  });

  it('refreshes shellToInvoke with no spaces around the equals sign', () => {
    const unspaced = generateXcscheme(
      'MyApp',
      'TARGET_UUID',
      'MyApp',
      'SCRIPT',
    ).replace('shellToInvoke = "/bin/bash"', 'shellToInvoke="/bin/bash"');
    const updated = addPreActionToScheme(unspaced, 'TARGET_UUID', 'SCRIPT');
    expect(updated.match(/shellToInvoke/g)).toHaveLength(1);
  });
});

describe('sync scripts', () => {
  const baked = '../node_modules/react-native';
  const script = buildSyncAutolinkingScript(baked);

  it('resolves Node and React Native at build time and dispatches sync', () => {
    expect(script).toContain('NODE_BINARY="${NODE_BINARY:-}"');
    expect(script).toContain('. "$SRCROOT/.xcode.env"');
    expect(script).toContain(
      "require('path').dirname(require.resolve('react-native/package.json'))",
    );
    expect(script).toContain(
      '"$NODE_BINARY" "$RN_DIR/scripts/setup-apple-spm.js" sync',
    );
    expect(script).toContain('npx react-native spm sync');
  });

  it('does not select or mutate runtime framework flavors', () => {
    expect(script).not.toContain('swap-flavor');
    expect(script).not.toContain('RN_SPM_FLAVOR');
    expect(script).not.toContain('React.xcframework');
    expect(script).not.toContain('BUILT_PRODUCTS_DIR');
  });

  it('watches mixed directories/files and treats vanished paths as stale', () => {
    expect(script).toContain('if [ -d "$P" ]; then');
    expect(script).toContain('elif [ -f "$P" ]; then');
    expect(script).toContain(
      'WATCH_FILE="$SRCROOT/build/generated/autolinking/.spm-sync-watch-paths"',
    );
  });

  // Xcode writes per-user scheme state into <watched dir>/.swiftpm/ on every
  // IDE build. Counting that as a change made every IDE build re-sync.
  describe('the watched-directory staleness probe', () => {
    // Runs the generated `find` in isolation, with $P/$STAMP bound as the
    // build phase binds them.
    function probe(watchedDir, stampFile) {
      const findCommand = /\$\((find "\$P"[^()]*)\)/.exec(script)?.[1];
      expect(findCommand).toBeDefined();
      return execFileSync(
        '/bin/bash',
        [
          '-c',
          `set -euo pipefail\nP="$1"\nSTAMP="$2"\n${String(findCommand)}\n`,
          'probe',
          watchedDir,
          stampFile,
        ],
        {encoding: 'utf8'},
      );
    }

    let root;
    let watchedDir;
    let stampFile;
    let schemeState;
    let source;

    beforeEach(() => {
      root = fs.mkdtempSync(path.join(os.tmpdir(), 'spm-sync-stale-'));
      watchedDir = path.join(root, 'node_modules', 'react-native-foo');
      schemeState = path.join(
        watchedDir,
        '.swiftpm/xcode/xcuserdata/someone.xcuserdatad/xcschemes/xcschememanagement.plist',
      );
      source = path.join(watchedDir, 'Foo.swift');
      fs.mkdirSync(path.dirname(schemeState), {recursive: true});
      fs.writeFileSync(schemeState, '<plist/>\n');
      fs.writeFileSync(source, '// src\n');
      // The stamp is written after the tree, so nothing is newer until a test
      // makes it so.
      stampFile = path.join(root, '.spm-sync-stamp');
      fs.writeFileSync(stampFile, '');
    });

    afterEach(() => {
      fs.rmSync(root, {recursive: true, force: true});
    });

    const touch = file => {
      const future = new Date(Date.now() + 10_000);
      fs.utimesSync(file, future, future);
    };

    it('ignores Xcode-owned state under .swiftpm', () => {
      touch(schemeState);
      expect(probe(watchedDir, stampFile)).toBe('');
    });

    it('still reports a changed source file', () => {
      touch(source);
      expect(probe(watchedDir, stampFile).trim()).toBe(source);
    });
  });

  it('re-syncs when a path listed as absent appears', () => {
    const loop = /^ABSENT_FILE=[\s\S]*?^fi$/m.exec(script)?.[0];
    expect(loop).toBeDefined();
    const probe = srcRoot =>
      execFileSync(
        '/bin/bash',
        [
          '-c',
          `set -euo pipefail\nSRCROOT="$1"\nSTALE=0\n${String(loop)}\necho "$STALE"\n`,
          'probe',
          srcRoot,
        ],
        {encoding: 'utf8'},
      ).trim();

    const root = fs.mkdtempSync(path.join(os.tmpdir(), 'spm-sync-absent-'));
    try {
      const autolinkDir = path.join(root, 'build/generated/autolinking');
      fs.mkdirSync(autolinkDir, {recursive: true});
      const watched = path.join(root, 'precompiled');
      fs.mkdirSync(watched);
      expect(probe(root)).toBe('0');

      fs.writeFileSync(
        path.join(autolinkDir, '.spm-sync-watch-absent'),
        `${watched}\n`,
      );
      expect(probe(root)).toBe('1');

      fs.rmdirSync(watched);
      expect(probe(root)).toBe('0');
    } finally {
      fs.rmSync(root, {recursive: true, force: true});
    }
  });

  describe('stale inputs and a recorded plugin framework mismatch', () => {
    const MISMATCH =
      'error: The Xcode project links ExpoCore.framework, but no autolinking plugin provides it on this machine.';

    let root;
    let srcRoot;
    let xcodeprojPath;
    let generatedDir;
    let fakeNode;
    let rnDir;
    let syncLog;
    let output;

    // Does to the generated dir what a real sync does: on a mismatch it prints
    // the errors, records them, refreshes the stamp, and exits 2.
    const FAKE_NODE = `#!/bin/bash
if [ "$1" = "--print" ]; then
  echo "$FAKE_RN_DIR"
  exit 0
fi
echo sync >> "$FAKE_SYNC_LOG"
DIR="$SRCROOT/build/generated/autolinking"
[ -n "$FAKE_MANIFEST" ] && printf '%s' "$FAKE_MANIFEST" > "$DIR/Package.swift"
date > "$DIR/.spm-sync-stamp"
if [ -n "$FAKE_MISMATCH" ]; then
  echo "$FAKE_MISMATCH" >&2
  echo "$FAKE_MISMATCH" > "$DIR/.spm-plugin-mismatch"
  exit 2
fi
rm -f "$DIR/.spm-plugin-mismatch"
`;

    const setTime = (file, secondsFromNow) => {
      const time = Date.now() / 1000 + secondsFromNow;
      fs.utimesSync(file, time, time);
    };

    beforeEach(() => {
      root = fs.mkdtempSync(path.join(os.tmpdir(), 'spm-sync-mismatch-'));
      srcRoot = path.join(root, 'app');
      xcodeprojPath = path.join(srcRoot, 'MyApp.xcodeproj');
      generatedDir = path.join(srcRoot, 'build', 'generated', 'autolinking');
      rnDir = path.join(root, 'react-native');
      fs.mkdirSync(xcodeprojPath, {recursive: true});
      fs.mkdirSync(generatedDir, {recursive: true});
      fs.mkdirSync(path.join(rnDir, 'scripts'), {recursive: true});
      fs.writeFileSync(path.join(rnDir, 'scripts', 'setup-apple-spm.js'), '');
      fs.writeFileSync(path.join(srcRoot, 'package.json'), '{}\n');
      fs.writeFileSync(path.join(xcodeprojPath, '.spm-injected.json'), '{}\n');
      fs.writeFileSync(
        path.join(generatedDir, '.spm-plugin-flavored-frameworks.json'),
        '[]\n',
      );
      for (const file of [
        path.join(srcRoot, 'package.json'),
        path.join(xcodeprojPath, '.spm-injected.json'),
        path.join(generatedDir, '.spm-plugin-flavored-frameworks.json'),
      ]) {
        setTime(file, -100);
      }
      fakeNode = path.join(root, 'node');
      fs.writeFileSync(fakeNode, FAKE_NODE, {mode: 0o755});
      syncLog = path.join(root, 'syncs.log');
    });

    afterEach(() => {
      fs.rmSync(root, {recursive: true, force: true});
    });

    function build({mismatch, manifest = '', phase = script}) {
      fs.writeFileSync(syncLog, '');
      const result = spawnSync('/bin/bash', ['-c', phase], {
        encoding: 'utf8',
        env: {
          PATH: process.env.PATH,
          SRCROOT: srcRoot,
          PROJECT_FILE_PATH: xcodeprojPath,
          NODE_BINARY: fakeNode,
          FAKE_RN_DIR: rnDir,
          FAKE_SYNC_LOG: syncLog,
          FAKE_MISMATCH: mismatch ? MISMATCH : '',
          FAKE_MANIFEST: manifest,
        },
      });
      output = result.stdout + result.stderr;
      return {
        status: result.status,
        errors: output.split(MISMATCH).length - 1,
        syncs: fs.readFileSync(syncLog, 'utf8').split('sync').length - 1,
      };
    }

    function writeStamp(secondsFromNow) {
      const stamp = path.join(generatedDir, '.spm-sync-stamp');
      fs.writeFileSync(stamp, 'earlier sync\n');
      setTime(stamp, secondsFromNow);
    }

    it('syncs when the marker is newer than the stamp', () => {
      writeStamp(-50);
      setTime(path.join(xcodeprojPath, '.spm-injected.json'), -10);
      expect(build({mismatch: false})).toEqual({
        status: 0,
        errors: 0,
        syncs: 1,
      });
    });

    it('does not sync when only project.pbxproj is newer than the stamp', () => {
      writeStamp(-50);
      const pbxprojPath = path.join(xcodeprojPath, 'project.pbxproj');
      fs.writeFileSync(pbxprojPath, '// !$*UTF8*$!\n');
      setTime(pbxprojPath, -10);
      expect(build({mismatch: false})).toEqual({
        status: 0,
        errors: 0,
        syncs: 0,
      });
    });

    it('passes the next build after the recovery sync clears the mismatch', () => {
      build({mismatch: true});
      // `npx react-native spm sync`, run after precompiling the framework.
      spawnSync(fakeNode, ['setup-apple-spm.js', 'sync'], {
        env: {SRCROOT: srcRoot, FAKE_SYNC_LOG: syncLog, FAKE_MISMATCH: ''},
      });
      expect(build({mismatch: false})).toEqual({
        status: 0,
        errors: 0,
        syncs: 0,
      });
    });

    it('fails the first build and prints the errors once', () => {
      expect(build({mismatch: true})).toEqual({
        status: 1,
        errors: 1,
        syncs: 1,
      });
    });

    it('fails later builds with the recorded errors without re-running sync', () => {
      build({mismatch: true});
      expect(build({mismatch: true})).toEqual({
        status: 1,
        errors: 1,
        syncs: 0,
      });
    });

    it.each([
      [
        'the marker changes',
        () => path.join(xcodeprojPath, '.spm-injected.json'),
      ],
      [
        'spm update rewrites the plugin manifest',
        () => path.join(generatedDir, '.spm-plugin-flavored-frameworks.json'),
      ],
      ['a dependency input changes', () => path.join(srcRoot, 'package.json')],
    ])('re-runs sync when %s', (_, changedFile) => {
      build({mismatch: true});
      setTime(path.join(generatedDir, '.spm-sync-stamp'), -50);
      setTime(path.join(generatedDir, '.spm-plugin-mismatch'), -50);
      setTime(changedFile(), -10);
      expect(build({mismatch: false})).toEqual({
        status: 0,
        errors: 0,
        syncs: 1,
      });
      expect(build({mismatch: false})).toEqual({
        status: 0,
        errors: 0,
        syncs: 0,
      });
    });

    describe('the Autolinked manifest', () => {
      const manifestPath = () => path.join(generatedDir, 'Package.swift');

      it('the build phase fails when its sync changes the manifest', () => {
        fs.writeFileSync(manifestPath(), 'RNScreens\n');
        const manifest = 'RNScreens\nRNSVG\n';
        expect(build({mismatch: false, manifest}).status).toBe(1);
        expect(output).toContain(
          'error: React Native SwiftPM: native modules changed. Build again.',
        );
        expect(build({mismatch: false, manifest}).status).toBe(0);
      });

      it('the build phase passes when its sync leaves the manifest unchanged', () => {
        fs.writeFileSync(manifestPath(), 'RNScreens\n');
        expect(build({mismatch: false, manifest: 'RNScreens\n'})).toEqual({
          status: 0,
          errors: 0,
          syncs: 1,
        });
      });

      it('the pre-action does not sync when the manifest exists', () => {
        fs.writeFileSync(manifestPath(), 'RNScreens\n');
        const preAction = buildSchemePreActionScript(baked);
        expect(build({mismatch: false, phase: preAction})).toEqual({
          status: 0,
          errors: 0,
          syncs: 0,
        });
      });
    });
  });

  describe('the compilation cache workspace setting', () => {
    const step = /^# Xcode applies compilation caching[\s\S]*?^fi$/m.exec(
      script,
    )?.[0];
    const itWithPlutil = process.platform === 'darwin' ? it : it.skip;

    let root;
    let xcodeprojPath;
    let settingsPath;

    const settingsPathFor = user =>
      path.join(
        xcodeprojPath,
        `project.xcworkspace/xcuserdata/${user}.xcuserdatad/WorkspaceSettings.xcsettings`,
      );
    const stubIdUser = user => {
      const bin = path.join(root, 'bin');
      fs.mkdirSync(bin, {recursive: true});
      fs.writeFileSync(
        path.join(bin, 'id'),
        `#!/bin/sh\nprintf '%s' '${user}'\n`,
        {
          mode: 0o755,
        },
      );
    };
    const runStep = (env = {}) =>
      spawnSync('/bin/bash', ['-c', `set -euo pipefail\n${String(step)}\n`], {
        encoding: 'utf8',
        env: {
          PATH: `${path.join(root, 'bin')}${path.delimiter}${process.env.PATH ?? ''}`,
          PROJECT_FILE_PATH: xcodeprojPath,
          USER: 'builder',
          ...env,
        },
      });
    const readSettings = () =>
      plist.parse(fs.readFileSync(settingsPath, 'utf8'));
    const writeSettings = settings => {
      fs.mkdirSync(path.dirname(settingsPath), {recursive: true});
      fs.writeFileSync(settingsPath, plist.build(settings));
    };

    beforeEach(() => {
      root = fs.mkdtempSync(path.join(os.tmpdir(), 'spm-compile-cache-'));
      xcodeprojPath = path.join(root, 'MyApp.xcodeproj');
      fs.mkdirSync(xcodeprojPath);
      settingsPath = settingsPathFor('builder');
      stubIdUser('builder');
    });

    afterEach(() => {
      fs.rmSync(root, {recursive: true, force: true});
    });

    it('creates the settings file with only the setting when it is missing', () => {
      expect(runStep().status).toBe(0);
      expect(readSettings()).toEqual({CompilationCachingSetting: 'Enable'});
    });

    itWithPlutil('adds the setting and keeps the other keys', () => {
      writeSettings({BuildLocationStyle: 'UseAppPreferences'});
      expect(runStep().status).toBe(0);
      expect(readSettings()).toEqual({
        BuildLocationStyle: 'UseAppPreferences',
        CompilationCachingSetting: 'Enable',
      });
    });

    it('leaves a setting the user chose', () => {
      writeSettings({CompilationCachingSetting: 'Disable'});
      const before = fs.readFileSync(settingsPath);
      expect(runStep().status).toBe(0);
      expect(fs.readFileSync(settingsPath)).toEqual(before);
    });

    it('leaves a malformed file untouched', () => {
      fs.mkdirSync(path.dirname(settingsPath), {recursive: true});
      fs.writeFileSync(settingsPath, '<plist><dict><key>');
      expect(runStep().status).toBe(0);
      expect(fs.readFileSync(settingsPath, 'utf8')).toBe('<plist><dict><key>');
    });

    it('writes nothing when RCT_SPM_SKIP_COMPILATION_CACHE_SETTING=1', () => {
      expect(
        runStep({RCT_SPM_SKIP_COMPILATION_CACHE_SETTING: '1'}).status,
      ).toBe(0);
      expect(
        fs.existsSync(path.join(xcodeprojPath, 'project.xcworkspace')),
      ).toBe(false);
    });

    itWithPlutil(
      'turns an enabled setting off when RCT_SPM_SKIP_COMPILATION_CACHE_SETTING=1',
      () => {
        writeSettings({CompilationCachingSetting: 'Enable'});
        expect(
          runStep({RCT_SPM_SKIP_COMPILATION_CACHE_SETTING: '1'}).status,
        ).toBe(0);
        expect(readSettings()).toEqual({CompilationCachingSetting: 'Disable'});
      },
    );

    itWithPlutil(
      'adds a disabled setting when RCT_SPM_SKIP_COMPILATION_CACHE_SETTING=1',
      () => {
        writeSettings({BuildLocationStyle: 'UseAppPreferences'});
        expect(
          runStep({RCT_SPM_SKIP_COMPILATION_CACHE_SETTING: '1'}).status,
        ).toBe(0);
        expect(readSettings()).toEqual({
          BuildLocationStyle: 'UseAppPreferences',
          CompilationCachingSetting: 'Disable',
        });
      },
    );

    it.each([
      [
        'a value the user chose',
        plist.build({CompilationCachingSetting: 'Custom'}),
      ],
      ['a malformed file', '<plist><dict><key>'],
    ])(
      'leaves %s alone when RCT_SPM_SKIP_COMPILATION_CACHE_SETTING=1',
      (_, contents) => {
        fs.mkdirSync(path.dirname(settingsPath), {recursive: true});
        fs.writeFileSync(settingsPath, contents);
        expect(
          runStep({RCT_SPM_SKIP_COMPILATION_CACHE_SETTING: '1'}).status,
        ).toBe(0);
        expect(fs.readFileSync(settingsPath, 'utf8')).toBe(contents);
      },
    );

    it('falls back to USER when id prints no name', () => {
      stubIdUser('');
      expect(runStep().status).toBe(0);
      expect(readSettings()).toEqual({CompilationCachingSetting: 'Enable'});
    });

    it('takes the user name from id before USER', () => {
      stubIdUser('realuser');
      settingsPath = settingsPathFor('realuser');
      expect(runStep().status).toBe(0);
      expect(readSettings()).toEqual({CompilationCachingSetting: 'Enable'});
    });

    it('writes nothing when the user name is empty', () => {
      stubIdUser('');
      expect(runStep({USER: ''}).status).toBe(0);
      expect(
        fs.existsSync(path.join(xcodeprojPath, 'project.xcworkspace')),
      ).toBe(false);
    });

    it('does not write through a dangling symlink', () => {
      const target = path.join(root, 'elsewhere.xcsettings');
      fs.mkdirSync(path.dirname(settingsPath), {recursive: true});
      fs.symlinkSync(target, settingsPath);
      expect(runStep().status).toBe(0);
      expect(fs.existsSync(target)).toBe(false);
      expect(fs.readlinkSync(settingsPath)).toBe(target);
    });
  });

  it('is deterministic and valid POSIX shell', () => {
    expect(buildSyncAutolinkingScript(baked)).toBe(script);
    const dir = fs.mkdtempSync(path.join(os.tmpdir(), 'spm-sync-script-'));
    const file = path.join(dir, 'sync.sh');
    fs.writeFileSync(file, script);
    try {
      expect(() => execFileSync('/bin/sh', ['-n', file])).not.toThrow();
    } finally {
      fs.rmSync(dir, {recursive: true, force: true});
    }
  });
});

describe('configuration-driven framework settings', () => {
  it.each([
    ['Debug', 'debug'],
    ['MyDEBUGBuild', 'debug'],
    ['Development', 'debug'],
    ['MyDevelopmentConfig', 'debug'],
    ['Release', 'release'],
    ['Staging', 'release'],
    ['Production', 'release'],
  ])('maps %s to %s', (configuration, expected) => {
    expect(flavorForBuildConfiguration(configuration)).toBe(expected);
  });

  it('emits SDK-qualified exact framework, binary, and search paths', () => {
    const settings = frameworkConditionalSettings([FRAMEWORK]);
    const serialized = JSON.stringify(settings);
    expect(serialized).toContain('RN_SPM_REACT_FRAMEWORK[sdk=iphoneos*]');
    expect(serialized).toContain('RN_SPM_REACT_BINARY[sdk=iphonesimulator*]');
    expect(serialized).toContain(
      '$(SRCROOT)/build/xcframeworks/$(RN_SPM_FLAVOR)/React.xcframework/ios-arm64',
    );
    expect(serialized).toContain('RN_SPM_REACT_SEARCH_PATH[sdk=macosx*]');
  });

  it('uses architecture conditions when one SDK has disjoint slices', () => {
    const split = {
      ...FRAMEWORK,
      slices: [
        {...FRAMEWORK.slices[1], architectures: ['arm64']},
        {
          ...FRAMEWORK.slices[1],
          architectures: ['x86_64'],
          libraryIdentifier: 'ios-x86_64-simulator',
        },
      ],
    };
    const serialized = JSON.stringify(frameworkConditionalSettings([split]));
    expect(serialized).toContain(
      'RN_SPM_REACT_FRAMEWORK[sdk=iphonesimulator*][arch=arm64]',
    );
    expect(serialized).toContain(
      'RN_SPM_REACT_FRAMEWORK[sdk=iphonesimulator*][arch=x86_64]',
    );
  });
});

describe('generateReactNativeXcconfig', () => {
  const DEVICE_ONLY = {...FRAMEWORK, slices: [FRAMEWORK.slices[0]]};

  it('writes every setting the app target needs, extending inherited lists', () => {
    expect(
      generateReactNativeXcconfig(
        ['Debug', 'Release'],
        '../node_modules/react-native',
        [DEVICE_ONLY],
        [],
      ),
    ).toBe(
      `// Generated by React Native on every \`spm add\` and \`spm update\`.
// Do not edit: changes are overwritten.

CLANG_CXX_LANGUAGE_STANDARD = c++20
REACT_NATIVE_PATH = $(SRCROOT)/../node_modules/react-native

HEADER_SEARCH_PATHS = $(inherited) "$(SRCROOT)/build/generated/autolinking/headers"
OTHER_LDFLAGS = $(inherited) -ObjC "$(RN_SPM_REACT_BINARY)"
FRAMEWORK_SEARCH_PATHS = $(inherited) "$(RN_SPM_REACT_SEARCH_PATH)"
LD_RUNPATH_SEARCH_PATHS = $(inherited) @executable_path/Frameworks

RN_SPM_FLAVOR = release
RN_SPM_FLAVOR[config=Debug] = debug
SWIFT_ACTIVE_COMPILATION_CONDITIONS[config=Debug] = $(inherited) DEBUG
RN_SPM_FLAVOR[config=Release] = release

RN_SPM_REACT_FRAMEWORK[sdk=iphoneos*] = $(SRCROOT)/build/xcframeworks/$(RN_SPM_FLAVOR)/React.xcframework/ios-arm64/React.framework
RN_SPM_REACT_BINARY[sdk=iphoneos*] = $(SRCROOT)/build/xcframeworks/$(RN_SPM_FLAVOR)/React.xcframework/ios-arm64/React.framework/React
RN_SPM_REACT_SEARCH_PATH[sdk=iphoneos*] = $(SRCROOT)/build/xcframeworks/$(RN_SPM_FLAVOR)/React.xcframework/ios-arm64
`,
    );
  });

  it('anchors REACT_NATIVE_PATH on SRCROOT itself when react-native sits there', () => {
    expect(
      generateReactNativeXcconfig(['Debug'], '', [FRAMEWORK], []),
    ).toContain('\nREACT_NATIVE_PATH = $(SRCROOT)\n');
  });

  it("conditions the flavor on the project's own configuration names", () => {
    const xcconfig = generateReactNativeXcconfig(
      ['Development', 'Staging'],
      '../node_modules/react-native',
      [FRAMEWORK],
      [],
    );
    expect(xcconfig).toContain('RN_SPM_FLAVOR[config=Development] = debug\n');
    expect(xcconfig).toContain(
      'SWIFT_ACTIVE_COMPILATION_CONDITIONS[config=Development] = $(inherited) DEBUG\n',
    );
    expect(xcconfig).toContain('RN_SPM_FLAVOR[config=Staging] = release\n');
    expect(xcconfig).not.toContain(
      'SWIFT_ACTIVE_COMPILATION_CONDITIONS[config=Staging]',
    );
    expect(xcconfig).not.toMatch(/\[config=(Debug|Release)\]/);
  });

  // A configuration duplicated in Xcode keeps the base reference but has no
  // line of its own until the next sync, and an unset flavor would resolve
  // every framework path to nothing.
  it('falls back to the release flavor for a configuration it does not list', () => {
    const lines = generateReactNativeXcconfig(
      ['Debug', 'Release'],
      '../node_modules/react-native',
      [FRAMEWORK],
      [],
    ).split('\n');
    const fallback = lines.indexOf('RN_SPM_FLAVOR = release');
    expect(fallback).toBeGreaterThan(-1);
    expect(fallback).toBeLessThan(
      lines.findIndex(line => line.startsWith('RN_SPM_FLAVOR[config=')),
    );
    expect(
      lines.some(line =>
        line.startsWith('SWIFT_ACTIVE_COMPILATION_CONDITIONS ='),
      ),
    ).toBe(false);
  });

  it('writes no plist quoting around conditional keys or path values', () => {
    const xcconfig = generateReactNativeXcconfig(
      ['Debug'],
      '../node_modules/react-native',
      [FRAMEWORK],
      [],
    );
    expect(xcconfig).toContain(
      '\nRN_SPM_REACT_BINARY[sdk=iphonesimulator*] = $(SRCROOT)/',
    );
    expect(xcconfig).toContain('\nRN_SPM_REACT_SEARCH_PATH[sdk=macosx*] = ');
    expect(xcconfig).not.toMatch(/^"/m);
    expect(xcconfig).not.toContain('= "$(SRCROOT)/build/xcframeworks');
  });

  it('defines the opted-in C++ stable API macros for every configuration', () => {
    const xcconfig = generateReactNativeXcconfig(
      ['Debug', 'Release'],
      '../node_modules/react-native',
      [FRAMEWORK],
      ['RN_STRICT_API', 'RN_ALLOW_FRAMEWORKS'],
    );
    expect(xcconfig).toContain(
      '\nGCC_PREPROCESSOR_DEFINITIONS = $(inherited) RN_STRICT_API RN_ALLOW_FRAMEWORKS\n',
    );
    expect(xcconfig).not.toContain('GCC_PREPROCESSOR_DEFINITIONS[');
  });

  it('writes no GCC_PREPROCESSOR_DEFINITIONS without an opted-in macro', () => {
    expect(
      generateReactNativeXcconfig(
        ['Debug', 'Release'],
        '../node_modules/react-native',
        [FRAMEWORK],
        [],
      ),
    ).not.toContain('GCC_PREPROCESSOR_DEFINITIONS');
  });
});

describe('embed framework phase script', () => {
  const script = buildEmbedFrameworksScript([FRAMEWORK]);

  it('validates, rsyncs, and signs the exact selected framework', () => {
    expect(script).toContain(
      'validate_framework "${RN_SPM_REACT_FRAMEWORK:-}" "React.framework"',
    );
    expect(script).toContain(
      'copy_and_sign "${RN_SPM_REACT_FRAMEWORK:-}" "React.framework"',
    );
    expect(script.indexOf('validate_framework "${RN_SPM_REACT')).toBeLessThan(
      script.indexOf('copy_and_sign "${RN_SPM_REACT'),
    );
    expect(script).toContain('/usr/bin/rsync -a --delete');
    expect(script).toContain('EXPANDED_CODE_SIGN_IDENTITY');
    expect(script).toContain('/usr/bin/codesign --force --sign -');
    expect(script).toContain('CODE_SIGNING_ALLOWED:-YES');
  });

  it('reports configuration, framework, SDK, and selected source on failure', () => {
    expect(script).toContain("framework '$name' is unavailable");
    expect(script).toContain("configuration '$CONFIGURATION'");
    expect(script).toContain("SDK '$SDK_NAME': $source");
  });

  it('uses no Node, network, symlink mutation, or SwiftPM cache path', () => {
    expect(script).not.toContain('node');
    expect(script).not.toContain('curl');
    expect(script).not.toContain('ln -s');
    expect(script).not.toContain('SourcePackages');
  });
});

describe('readScriptPhasesManifest', () => {
  let appRoot;
  let logSpy;

  beforeEach(() => {
    appRoot = fs.mkdtempSync(path.join(os.tmpdir(), 'spm-script-phases-'));
    logSpy = jest.spyOn(console, 'log').mockImplementation(() => {});
  });
  afterEach(() => {
    logSpy.mockRestore();
    fs.rmSync(appRoot, {recursive: true, force: true});
  });

  const write = contents => {
    const dir = path.join(appRoot, 'build', 'generated', 'autolinking');
    fs.mkdirSync(dir, {recursive: true});
    fs.writeFileSync(
      path.join(dir, '.spm-plugin-script-phases.json'),
      contents,
      'utf8',
    );
  };

  it('is [] when the manifest does not exist (first `spm add`)', () => {
    expect(readScriptPhasesManifest(appRoot)).toEqual([]);
  });

  it('is [] for unparseable JSON, warning about it', () => {
    write('{not json');
    expect(readScriptPhasesManifest(appRoot)).toEqual([]);
    expect(
      logSpy.mock.calls.some(([msg]) =>
        /could not parse .*\.spm-plugin-script-phases\.json/.test(msg),
      ),
    ).toBe(true);
  });

  it('is [] for a non-array payload', () => {
    write('{"id": "x"}');
    expect(readScriptPhasesManifest(appRoot)).toEqual([]);
  });

  it('parses valid entries and defaults position to end', () => {
    write(
      JSON.stringify([
        {
          id: 'expo-constants.generate-app-config',
          name: 'Generate Expo App Config',
          script: 'node ./write-app-config.js',
          position: 'beforeCompile',
          inputPaths: ['$(SRCROOT)/../app.config.js'],
          outputPaths: ['$(DERIVED_FILE_DIR)/app.config'],
          alwaysOutOfDate: true,
        },
        {id: 'b.stamp', name: 'Stamp', script: 'echo hi'},
      ]),
    );
    expect(readScriptPhasesManifest(appRoot)).toEqual([
      {
        id: 'expo-constants.generate-app-config',
        name: 'Generate Expo App Config',
        script: 'node ./write-app-config.js',
        position: 'beforeCompile',
        inputPaths: ['$(SRCROOT)/../app.config.js'],
        outputPaths: ['$(DERIVED_FILE_DIR)/app.config'],
        alwaysOutOfDate: true,
      },
      {id: 'b.stamp', name: 'Stamp', script: 'echo hi', position: 'end'},
    ]);
  });

  it('skips malformed entries and duplicate ids, keeping the valid ones', () => {
    write(
      JSON.stringify([
        {name: 'No id', script: 'echo'},
        {id: 'a', name: 'A', script: 'echo one'},
        {id: 'a', name: 'A again', script: 'echo two'},
        null,
      ]),
    );
    expect(readScriptPhasesManifest(appRoot)).toEqual([
      {id: 'a', name: 'A', script: 'echo one', position: 'end'},
    ]);
  });

  // The same ids the plugin contract accepts: a scoped npm name is the natural
  // stable key for a package-owned phase.
  it.each([['@expo/log-box'], ['@expo/ui']])(
    'keeps the scoped npm name %s as an id',
    id => {
      write(JSON.stringify([{id, name: 'X', script: 'echo'}]));
      expect(readScriptPhasesManifest(appRoot)).toEqual([
        {id, name: 'X', script: 'echo', position: 'end'},
      ]);
    },
  );

  it.each([
    // `:` is excluded so the `plugin:<id>` UUID seed stays unambiguous.
    ['an id with a colon', {id: 'a:b', name: 'X', script: 'echo'}],
    ['an id with a space', {id: 'a b', name: 'X', script: 'echo'}],
    ['the reserved id __proto__', {id: '__proto__', name: 'X', script: 'echo'}],
    [
      'the reserved id constructor',
      {id: 'constructor', name: 'X', script: 'echo'},
    ],
    ['the reserved id prototype', {id: 'prototype', name: 'X', script: 'echo'}],
    [
      'an unknown position',
      {id: 'a', name: 'X', script: 'echo', position: 'afterLink'},
    ],
    // A line break is the one thing no Xcode phase name can carry. This reader
    // is the only gate on a stale or hand-edited sidecar.
    ['a name with a newline', {id: 'a', name: 'L1\nL2', script: 'echo'}],
    [
      'a name with a carriage return',
      {id: 'a', name: 'L1\rL2', script: 'echo'},
    ],
  ])('skips an entry with %s', (_label, entry) => {
    write(JSON.stringify([entry, {id: 'keep', name: 'Keep', script: 'echo'}]));
    expect(readScriptPhasesManifest(appRoot)).toEqual([
      {id: 'keep', name: 'Keep', script: 'echo', position: 'end'},
    ]);
  });

  // The injector normalizes the name for the `/* … */` comments and escapes it
  // in the `name` field, so a pbxproj-hostile name needs no coercion here.
  it.each([
    ['needs pbxproj quoting', 'Bundle "app.config"'],
    ['closes a comment', 'Bad */ = { x'],
    ['opens a comment', 'Bad /* x'],
  ])('keeps a name that %s', (_label, name) => {
    write(JSON.stringify([{id: 'a', name, script: 'echo'}]));
    expect(readScriptPhasesManifest(appRoot)).toEqual([
      {id: 'a', name, script: 'echo', position: 'end'},
    ]);
  });

  it('drops non-string and empty input/output path entries', () => {
    write(
      JSON.stringify([
        {
          id: 'a',
          name: 'A',
          script: 'echo',
          inputPaths: ['$(SRCROOT)/in', '', 7, null, '$(SRCROOT)/in2'],
          outputPaths: [{}, '$(DERIVED_FILE_DIR)/out'],
        },
        {id: 'b', name: 'B', script: 'echo', inputPaths: 'not-an-array'},
      ]),
    );
    expect(readScriptPhasesManifest(appRoot)).toEqual([
      {
        id: 'a',
        name: 'A',
        script: 'echo',
        position: 'end',
        inputPaths: ['$(SRCROOT)/in', '$(SRCROOT)/in2'],
        outputPaths: ['$(DERIVED_FILE_DIR)/out'],
      },
      {id: 'b', name: 'B', script: 'echo', position: 'end'},
    ]);
  });
});

describe('ensureStubPackages', () => {
  const {REACT_CODEGEN_PRODUCTS} = require('../spm-utils');
  let appRoot;
  let logSpy;

  beforeEach(() => {
    appRoot = fs.mkdtempSync(path.join(os.tmpdir(), 'spm-stub-packages-'));
    logSpy = jest.spyOn(console, 'log').mockImplementation(() => {});
  });
  afterEach(() => {
    logSpy.mockRestore();
    fs.rmSync(appRoot, {recursive: true, force: true});
  });

  const codegenManifestPath = () =>
    path.join(appRoot, 'build', 'generated', 'ios', 'Package.swift');

  it('declares every codegen product exactly once in the codegen stub', () => {
    ensureStubPackages(appRoot);
    const manifest = fs.readFileSync(codegenManifestPath(), 'utf8');

    const products = [
      'ReactCodegen',
      'ReactAppDependencyProvider',
      ...REACT_CODEGEN_PRODUCTS,
    ];
    const declarationCounts = Object.fromEntries(
      products.map(product => [
        product,
        manifest.split(`.library(name: "${product}"`).length - 1,
      ]),
    );

    expect(declarationCounts).toEqual(
      Object.fromEntries(products.map(product => [product, 1])),
    );
  });

  it('leaves an existing codegen Package.swift untouched', () => {
    const existing = '// swift-tools-version: 5.9\n// real codegen output\n';
    fs.mkdirSync(path.dirname(codegenManifestPath()), {recursive: true});
    fs.writeFileSync(codegenManifestPath(), existing, 'utf8');

    ensureStubPackages(appRoot);

    expect(fs.readFileSync(codegenManifestPath(), 'utf8')).toBe(existing);
  });
});
