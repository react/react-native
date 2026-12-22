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

// Drives `setup-apple-spm.js` through scaffold → add → sync → sync → update →
// source build and back → deinit on a fixture app, the way an adopter's project sees it. The Apple
// tools it shells out to are faked below; everything else is the real code.

jest.mock('node:child_process', () => {
  const actual = jest.requireActual('node:child_process');
  const plutil = jest.requireActual(
    '../../ios-prebuild/__tests__/plutil-stand-in',
  );
  return {
    ...actual,
    execFileSync(command, args, options) {
      if (command === 'plutil') {
        return plutil.execFileSync(command, args, options);
      }
      if (command === 'xcrun' && args.includes('dump-package')) {
        const fs = jest.requireActual('node:fs');
        return mockDumpPackage(
          fs.readFileSync(`${args[3]}/Package.swift`, 'utf8'),
        );
      }
      if (command === 'otool') {
        return 'cmd LC_ID_DYLIB\n';
      }
      return actual.execFileSync(command, args, options);
    },
    execSync(command, options) {
      // Codegen has its own tests; here it would need a real app's JS specs.
      // Its output directory is what the tooling keys on, so that is faked.
      if (String(command).includes('generate-codegen-artifacts.js')) {
        const [, outputRoot] = /-o "([^"]+)"/.exec(String(command)) ?? [];
        if (outputRoot == null) {
          throw new Error(
            `Cannot find the -o "<dir>" output directory in: ${String(command)}`,
          );
        }
        jest
          .requireActual('node:fs')
          .mkdirSync(`${outputRoot}/build/generated/ios`, {recursive: true});
        return Buffer.from('');
      }
      return actual.execSync(command, options);
    },
    spawnSync(command, args, options) {
      if (command === 'pod') {
        return {
          status: null,
          stdout: '',
          stderr: '',
          error: new Error('ENOENT'),
        };
      }
      return actual.spawnSync(command, args, options);
    },
  };
});

// The source build generates React Native's own codegen into the package.
jest.mock(
  '../../codegen/generate-artifacts-executor/generateFBReactNativeSpecIOS',
  () => ({generateFBReactNativeSpecIOS: jest.fn()}),
);

// Stands in for SwiftPM, which evaluates react-native's Package.swift: two of
// its targets, with the flag that names each one's sources.
function mockDumpPackage(manifest) {
  const [, reactNativeRoot, packageRoot] =
    /SourceBuild\(reactNativeRoot: "(.+)", packageRoot: "(.+)"\)$/m.exec(
      manifest,
    );
  const target = (name, source) => ({
    name,
    settings: [
      {kind: {define: {_0: 'USE_HERMES=1'}}},
      {
        kind: {
          unsafeFlags: {
            _0: [
              `-fdebug-prefix-map=${packageRoot}/targets/${name}/src=${reactNativeRoot}/${source}`,
            ],
          },
        },
      },
    ],
  });
  return JSON.stringify({
    targets: [
      target('ReactNativeSource_React', 'React'),
      target('ReactNativeSource_Yoga', 'ReactCommon/yoga'),
    ],
  });
}

const {main} = require('../../setup-apple-spm');
const {
  APP_DEPLOYMENT_TARGET,
  ARTIFACT_VERSIONS,
  PLUGIN_FRAMEWORKS,
  REACT_NATIVE_ROOT,
  createSpmFixtureApp,
} = require('./spm-fixture-app');
const {checkSpmInvariants} = require('./spm-invariants');
const fs = require('node:fs');
const path = require('node:path');

const {spawnSync} = jest.requireActual('node:child_process');

const SPM_ENVIRONMENT = [
  'RCT_SPM_AUTOLINKING_CONFIG_COMMAND',
  'RN_SPM_REMOTE_URL',
  'RN_SPM_REMOTE_VERSION',
  'RN_CORE_TARBALL_PATH',
  'RN_DEPS_TARBALL_PATH',
  'RN_HEADERS_TARBALL_PATH',
  'RN_DEPS_HEADERS_TARBALL_PATH',
  'RN_DEP_VERSION',
  'HERMES_VERSION',
];
// Rewritten with the time of every sync, by design.
const SYNC_STAMP = 'build/generated/autolinking/.spm-sync-stamp';
const LIBS_DIR = 'build/generated/autolinking/libs';
const [CURRENT_VERSION, NEXT_VERSION] = ARTIFACT_VERSIONS;

let app;
let output;
let savedCwd;
let savedEnvironment;
let fetchSpy;

function artifactArgs(version) {
  return [
    '--version',
    version,
    '--artifacts',
    app.artifactsDirs[version],
    '--download',
    'skip',
  ];
}

async function spm(argv, expectedExitCode = 0) {
  output = [];
  process.exitCode = undefined;
  let exitCode;
  try {
    await main(argv);
  } finally {
    exitCode = process.exitCode ?? 0;
    process.exitCode = undefined;
  }
  if (exitCode !== expectedExitCode) {
    throw new Error(
      `spm ${argv.join(' ')} exited ${exitCode}, expected ${expectedExitCode}:\n${output.join('\n')}`,
    );
  }
}

function committedOutputs() {
  return {
    pbxproj: fs.readFileSync(app.pbxprojPath, 'utf8'),
    scheme: fs.readFileSync(app.schemePath, 'utf8'),
    marker: fs.readFileSync(app.markerPath, 'utf8'),
  };
}

function buildTree(dir = path.join(app.appRoot, 'build'), tree = {}) {
  for (const entry of fs.readdirSync(dir, {withFileTypes: true})) {
    const entryPath = path.join(dir, entry.name);
    const key = path.relative(app.appRoot, entryPath);
    if (key === SYNC_STAMP) {
      continue;
    }
    if (entry.isSymbolicLink()) {
      tree[key] = `-> ${fs.readlinkSync(entryPath)}`;
    } else if (entry.isDirectory()) {
      buildTree(entryPath, tree);
    } else {
      tree[key] = fs.readFileSync(entryPath, 'utf8');
    }
  }
  return tree;
}

function libInodes() {
  const libsDir = path.join(app.appRoot, LIBS_DIR);
  return Object.fromEntries(
    fs
      .readdirSync(libsDir)
      .map(name => [name, fs.lstatSync(path.join(libsDir, name)).ino]),
  );
}

function expectInvariants() {
  expect(
    checkSpmInvariants({
      appRoot: app.appRoot,
      xcodeprojPath: app.xcodeprojPath,
      expectedDeploymentTarget: APP_DEPLOYMENT_TARGET,
      forbiddenPaths: app.forbiddenPaths,
      requiredManifests: [
        path.relative(
          app.appRoot,
          path.join(app.libs.podspecOnly, 'Package.swift'),
        ),
      ],
    }),
  ).toEqual([]);
  // An empty list would make the marker-vs-pbxproj framework check vacuous.
  expect(
    JSON.parse(fs.readFileSync(app.markerPath, 'utf8')).linkedFrameworks
      ?.length,
  ).toBeGreaterThan(0);
}

// #58292 baked hermes-compiler's absolute path into the pbxproj; when the
// package does not resolve, nothing is written and that check passes vacuously.
function assertHermesCompilerResolves() {
  try {
    require.resolve('hermes-compiler/package.json', {
      paths: [REACT_NATIVE_ROOT],
    });
  } catch {
    throw new Error(
      `hermes-compiler does not resolve from ${REACT_NATIVE_ROOT}; run yarn install.`,
    );
  }
}

// The pre-action exits early once the manifest exists; from then on the build
// phase script runs the same stale check.
function syncPreActionScript() {
  return fs.readFileSync(
    path.join(app.appRoot, 'ReactNativeSPM/Scripts/sync-autolinking.sh'),
    'utf8',
  );
}

// Runs the scheme pre-action as Xcode would and reports whether its stale
// check dispatched a sync (the fake `node` on PATH records the dispatch).
function preActionDispatchesSync() {
  fs.rmSync(app.dispatchLog, {force: true});
  // --noprofile --norc: some sandboxed shells reset PATH from rc files on
  // startup, which would hide the fake `node` at the front of PATH below and
  // make every stale check read as fresh. Xcode runs scheme pre-actions
  // without rc files, so this also matches production more closely.
  const result = spawnSync(
    'bash',
    ['--noprofile', '--norc', '-c', syncPreActionScript()],
    {
      cwd: app.appRoot,
      encoding: 'utf8',
      env: {
        HOME: process.env.HOME,
        PATH: `${app.toolsDir}${path.delimiter}${process.env.PATH ?? ''}`,
        SRCROOT: app.appRoot,
        PROJECT_DIR: app.appRoot,
        PROJECT_FILE_PATH: app.xcodeprojPath,
      },
    },
  );
  if (result.status !== 0) {
    throw new Error(
      `The pre-action exited ${String(result.status)}:\n${result.stdout}${result.stderr}`,
    );
  }
  const dispatched = fs.existsSync(app.dispatchLog)
    ? fs.readFileSync(app.dispatchLog, 'utf8')
    : '';
  return /setup-apple-spm\.js sync\b/.test(dispatched);
}

// Bash 3.2, which Xcode runs, compares `-nt` in whole seconds, so a change
// made in the same second as the sync would read as fresh.
function afterLastSync() {
  const stamp = fs.statSync(path.join(app.appRoot, SYNC_STAMP));
  return stamp.mtimeMs / 1000 + 10;
}

function withMtime(file, seconds, run) {
  const {atime, mtime} = fs.statSync(file);
  fs.utimesSync(file, seconds, seconds);
  try {
    return run();
  } finally {
    fs.utimesSync(file, atime, mtime);
  }
}

describe('spm lifecycle on a fixture app', () => {
  let original;
  let afterAdd;

  beforeAll(() => {
    jest.useRealTimers();
    assertHermesCompilerResolves();
    fetchSpy = jest.spyOn(global, 'fetch').mockImplementation(async url => {
      throw new Error(`The lifecycle test must not fetch ${String(url)}`);
    });
    savedEnvironment = Object.fromEntries(
      SPM_ENVIRONMENT.map(name => [name, process.env[name]]),
    );
    for (const name of SPM_ENVIRONMENT) {
      delete process.env[name];
    }
    for (const method of ['log', 'warn', 'error']) {
      jest
        .spyOn(console, method)
        .mockImplementation((...args) =>
          output.push(`[${method}] ${args.join(' ')}`),
        );
    }
    app = createSpmFixtureApp();
    savedCwd = process.cwd();
    process.chdir(app.projectRoot);
    original = {
      pbxproj: fs.readFileSync(app.pbxprojPath, 'utf8'),
      scheme: fs.readFileSync(app.schemePath, 'utf8'),
    };
  });

  afterEach(() => {
    expect(fetchSpy).not.toHaveBeenCalled();
  });

  afterAll(() => {
    try {
      app?.cleanup();
    } finally {
      if (savedCwd != null) {
        process.chdir(savedCwd);
      }
      for (const [name, value] of Object.entries(savedEnvironment ?? {})) {
        if (value === undefined) {
          delete process.env[name];
        } else {
          process.env[name] = value;
        }
      }
      jest.restoreAllMocks();
    }
  });

  it('scaffolds a manifest for the podspec-only library', async () => {
    await spm([
      'scaffold',
      ...artifactArgs(CURRENT_VERSION),
      '--config-command',
      JSON.stringify(app.configCommand),
    ]);

    expect(
      fs.existsSync(path.join(app.libs.podspecOnly, 'Package.swift')),
    ).toBe(true);
    expectInvariants();
  });

  // `scaffold` injects too and has no flag to skip that, so `add` never sees a
  // pristine project here; deinit's byte comparison covers the pristine side.
  it('adds SwiftPM to the app', async () => {
    app.takePluginCore();
    await spm(['add', ...artifactArgs(CURRENT_VERSION)]);

    expect(app.takePluginCore()).toBe('prebuilt');
    afterAdd = {
      outputs: committedOutputs(),
      inodes: libInodes(),
    };
    expect(Object.keys(afterAdd.inodes).sort()).toEqual([
      'AcmeNative',
      'AcmeWidgets',
      'ReactNativeScoped',
    ]);
    expectInvariants();
  });

  it('syncs twice without changing any output or replacing a libs/ entry', async () => {
    await spm(['sync']);
    const afterFirstSync = {
      outputs: committedOutputs(),
      build: buildTree(),
      inodes: libInodes(),
    };
    expectInvariants();

    await spm(['sync']);

    expectInvariants();
    expect(afterFirstSync.outputs).toEqual(afterAdd.outputs);
    expect(committedOutputs()).toEqual(afterAdd.outputs);
    expect(buildTree()).toEqual(afterFirstSync.build);
    expect(afterFirstSync.inodes).toEqual(afterAdd.inodes);
    expect(libInodes()).toEqual(afterAdd.inodes);
  });

  describe('the scheme pre-action stale check', () => {
    beforeEach(async () => {
      await spm(['sync']);
      expectInvariants();
      expect(preActionDispatchesSync()).toBe(false);
    });

    it('ignores the state Xcode writes into a library .swiftpm folder', () => {
      const userData = path.join(
        app.libs.selfManaged,
        '.swiftpm',
        'xcuserdata',
      );
      const file = path.join(userData, 'x');
      const later = afterLastSync();
      const {atime, mtime} = fs.statSync(userData);
      fs.writeFileSync(file, '');
      fs.utimesSync(file, later, later);
      fs.utimesSync(userData, later, later);
      try {
        expect(preActionDispatchesSync()).toBe(false);
      } finally {
        fs.rmSync(file);
        fs.utimesSync(userData, atime, mtime);
      }
    });

    it('re-syncs when a watched path that was absent appears', () => {
      // The parent keeps its mtime, so the new path itself is the only change
      // the check can react to.
      const parent = path.dirname(app.absentPluginWatchPath);
      const {atime, mtime} = fs.statSync(parent);
      fs.mkdirSync(app.absentPluginWatchPath);
      fs.utimesSync(parent, atime, mtime);
      try {
        expect(preActionDispatchesSync()).toBe(true);
      } finally {
        fs.rmSync(app.absentPluginWatchPath, {recursive: true});
        fs.utimesSync(parent, atime, mtime);
      }
    });

    it('re-syncs when the marker changes', () => {
      withMtime(app.markerPath, afterLastSync(), () => {
        expect(preActionDispatchesSync()).toBe(true);
      });
    });
  });

  it('fails sync with exit 2 when a plugin adds a framework the project does not link', async () => {
    app.setPluginFrameworks(PLUGIN_FRAMEWORKS);
    try {
      await spm(['sync'], 2);
      expect(output.join('\n')).toContain(
        'AcmeHostExtras (AcmeHostExtras) is a precompiled framework from an autolinking plugin, but the Xcode project does not link it',
      );
      expectInvariants();
    } finally {
      app.setPluginFrameworks(PLUGIN_FRAMEWORKS.slice(0, 1));
    }
    await spm(['sync']);
    expectInvariants();
  });

  it('updates to the same version without changing the project or scheme', async () => {
    await spm(['update', ...artifactArgs(CURRENT_VERSION)]);

    expectInvariants();
    const {pbxproj, scheme} = committedOutputs();
    expect(pbxproj).toBe(afterAdd.outputs.pbxproj);
    expect(scheme).toBe(afterAdd.outputs.scheme);
  });

  it('updates to a new version', async () => {
    await spm(['update', ...artifactArgs(NEXT_VERSION)]);

    expectInvariants();
  });

  describe('building React Native from source', () => {
    const inApp = relPath => path.join(app.appRoot, relPath);
    const readInApp = relPath => fs.readFileSync(inApp(relPath), 'utf8');
    const generatedFiles = () => ({
      xcconfig: readInApp('ReactNativeSPM/ReactNativeSPM.xcconfig'),
      embedScript: readInApp(
        'ReactNativeSPM/Scripts/embed-flavored-frameworks.sh',
      ),
      package: readInApp('build/xcframeworks/Package.swift'),
    });
    // The .gitignore entry stays after a switch back, and so does its record.
    const outputsWithoutGitignore = () => {
      const {marker, ...outputs} = committedOutputs();
      return {...outputs, marker: {...JSON.parse(marker), gitignore: null}};
    };
    const useSource = () =>
      spm(['update', '--core', 'source', ...artifactArgs(NEXT_VERSION)]);
    let prebuilt;

    // A slot as a source build downloads it, without React Native itself.
    function withoutPrebuiltReact(run) {
      const moved = ['debug', 'release'].flatMap(flavor =>
        ['React', 'ReactNativeHeaders'].map(name => {
          const dir = path.join(app.artifactsDirs[NEXT_VERSION], flavor);
          const from = path.join(dir, `${name}.xcframework`);
          fs.renameSync(from, `${from}.gone`);
          return from;
        }),
      );
      return run().finally(() =>
        moved.forEach(from => fs.renameSync(`${from}.gone`, from)),
      );
    }

    beforeAll(() => {
      prebuilt = {outputs: outputsWithoutGitignore(), files: generatedFiles()};
    });

    it('replaces the prebuilt React with the source package', async () => {
      app.takePluginCore();
      await withoutPrebuiltReact(useSource);

      expectInvariants();
      expect(app.takePluginCore()).toBe('source');
      expect(JSON.parse(committedOutputs().marker).core).toBe('source');
      expect(committedOutputs().pbxproj).toContain(
        'relativePath = build/ReactNativeSource;',
      );
      expect(committedOutputs().pbxproj).not.toContain(
        'RN_SPM_REACT_FRAMEWORK',
      );
      const files = generatedFiles();
      expect(files.xcconfig).not.toContain('RN_SPM_REACT_BINARY');
      expect(files.xcconfig).toContain('RN_SPM_HERMES_BINARY');
      expect(files.embedScript).not.toContain('RN_SPM_REACT_FRAMEWORK');
      expect(files.embedScript).toContain(
        'rm -rf "$destination/React.framework"',
      );
      expect(readInApp('.gitignore')).toContain('build/ReactNativeSource/');
      for (const flavor of ['debug', 'release']) {
        expect(
          fs.readdirSync(inApp(`build/xcframeworks/${flavor}`)).sort(),
        ).toEqual([
          'ReactNativeDependencies.xcframework',
          'hermes-engine.xcframework',
          'plugins',
        ]);
      }
    });

    it('serves the public headers from the sources', () => {
      expect(
        fs.realpathSync(
          inApp(
            'build/xcframeworks/ReactHeadersTarget/include/React/RCTBridge.h',
          ),
        ),
      ).toBe(
        fs.realpathSync(path.join(REACT_NATIVE_ROOT, 'React/Base/RCTBridge.h')),
      );
      const include = 'build/xcframeworks/ReactNativeHeadersTarget/include';
      expect(fs.realpathSync(inApp(`${include}/yoga/Yoga.h`))).toBe(
        fs.realpathSync(
          path.join(REACT_NATIVE_ROOT, 'ReactCommon/yoga/yoga/Yoga.h'),
        ),
      );
      expect(fs.existsSync(inApp(`${include}/hermes/hermes.h`))).toBe(true);
    });

    it('stays in source mode on later updates, which change nothing', async () => {
      const before = {outputs: committedOutputs(), build: buildTree()};

      await withoutPrebuiltReact(() =>
        spm(['update', ...artifactArgs(NEXT_VERSION)]),
      );

      expect(committedOutputs()).toEqual(before.outputs);
      expect(buildTree()).toEqual(before.build);
    });

    it('tells autolinking plugins about the mode on a build-time sync', async () => {
      app.takePluginCore();
      await spm(['sync']);
      expect(app.takePluginCore()).toBe('source');
    });

    it('restores a fresh clone, which has no build folder', async () => {
      const before = {
        outputs: committedOutputs(),
        manifest: readInApp('build/ReactNativeSource/Package.swift'),
      };
      fs.rmSync(inApp('build'), {recursive: true});

      await withoutPrebuiltReact(() => spm(artifactArgs(NEXT_VERSION)));

      expectInvariants();
      expect({
        outputs: committedOutputs(),
        manifest: readInApp('build/ReactNativeSource/Package.swift'),
      }).toEqual(before);
    });

    it.each(['sync', 'codegen', 'deinit'])(
      'refuses --core on `spm %s`, changing nothing',
      async action => {
        const before = committedOutputs();
        await spm([action, '--core', 'prebuilt'], 1);
        expect(output.join('\n')).toContain('--core has no effect on');
        expect(committedOutputs()).toEqual(before);
      },
    );

    it('needs the prebuilt React again to go back', async () => {
      await withoutPrebuiltReact(() =>
        spm(['update', '--core', 'prebuilt', ...artifactArgs(NEXT_VERSION)], 1),
      );
      expect(output.join('\n')).toContain('xcframework for "React" not found');
      expect(JSON.parse(committedOutputs().marker).core).toBe('source');
    });

    it('goes back to exactly the prebuilt project', async () => {
      app.takePluginCore();
      await spm([
        'update',
        '--core',
        'prebuilt',
        ...artifactArgs(NEXT_VERSION),
      ]);

      expectInvariants();
      expect(app.takePluginCore()).toBe('prebuilt');
      expect(outputsWithoutGitignore()).toEqual(prebuilt.outputs);
      expect(generatedFiles()).toEqual(prebuilt.files);
    });

    it('refuses the remote React Native package', async () => {
      process.env.RN_SPM_REMOTE_URL = 'https://example.com/react-native.git';
      process.env.RN_SPM_REMOTE_VERSION = NEXT_VERSION;
      try {
        await spm(
          ['update', '--core', 'source', ...artifactArgs(NEXT_VERSION)],
          2,
        );
        expect(output.join('\n')).toContain('cannot be built from source');
      } finally {
        delete process.env.RN_SPM_REMOTE_URL;
        delete process.env.RN_SPM_REMOTE_VERSION;
        fs.rmSync(inApp('build/generated/autolinking/spm-remote.json'), {
          force: true,
        });
      }
    });

    // The deinit below then starts from a source build.
    it('switches to source again', async () => {
      await useSource();
      expect(JSON.parse(committedOutputs().marker).core).toBe('source');
    });
  });

  it('deinit restores the project and scheme the app started with', async () => {
    await spm(['deinit']);

    expect(fs.readFileSync(app.pbxprojPath, 'utf8')).toBe(original.pbxproj);
    expect(fs.readFileSync(app.schemePath, 'utf8')).toBe(original.scheme);
    expect(fs.existsSync(app.markerPath)).toBe(false);
  });

  // The project has no recorded mode yet when the plugins run.
  it('tells autolinking plugins about the mode on a first add from source', async () => {
    app.takePluginCore();
    await spm([
      'add',
      '--core',
      'source',
      '--config-command',
      JSON.stringify(app.configCommand),
      ...artifactArgs(NEXT_VERSION),
    ]);
    expect(app.takePluginCore()).toBe('source');
  });
});
