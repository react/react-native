/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @check-jsdoc
 * @flow strict-local
 * @format
 */

const {assertDependencies, isOnPath, task} = require('./utils');
const execa = require('execa');
const fs = require('node:fs');
const path = require('node:path');

/** @type {(lockfilePath: string, manifestLockfilePath: string) => void} */
function checkPodfileInSyncWithManifest(lockfilePath, manifestLockfilePath) {
  try {
    const expected = fs.readFileSync(lockfilePath, 'utf8');
    const found = fs.readFileSync(manifestLockfilePath, 'utf8');
    if (expected !== found) {
      throw new Error(
        'Please run: yarn bootstrap ios, Podfile.lock and Pods/Manifest.lock are out of sync',
      );
    }
  } catch (e /*: unknown */) {
    throw new Error('Please run: yarn run bootstrap ios: ' + String(e));
  }
}

const FIRST = 1,
  SECOND = 2,
  THIRD = 3,
  FOURTH = 4,
  FIFTH = 5;

// The Swift packages `react-native spm` generates, which Xcode resolves before
// it runs any build phase.
const SWIFT_PACKAGE_DIRS = [
  'build/xcframeworks',
  'build/generated/autolinking',
  'build/generated/ios',
];

/** @type {(cwd: string, files: ReadonlyArray<string>, fix: string) => void} */
function assertReadable(cwd, files, fix) {
  for (const file of files) {
    try {
      fs.accessSync(
        path.join(cwd, file),
        /* eslint-disable-next-line no-bitwise */
        fs.constants.F_OK | fs.constants.R_OK,
      );
    } catch (e /*: unknown */) {
      throw new Error(`Please run: ${fix}: ` + String(e));
    }
  }
}

/** @type {(packageName: string) => string} */
function getNodePackagePath(packageName) {
  // $FlowFixMe[prop-missing] type definition is incomplete
  return require.resolve(packageName, {cwd: [process.cwd(), ...module.paths]});
}

/* eslint sort-keys: "off" */
const tasks = {
  // 1. Setup your environment for building the iOS apps
  /** @type {(options: import('./types').AppleBootstrapOption) => import('./types').BootstrapTasks} */
  bootstrap: options => ({
    cleanupBuildFolder: task(FIRST, 'Cleanup build folder', () => {
      execa.sync('rm', ['-rf', 'build'], {
        cwd: options.cwd,
      });
    }),
    runCodegen: task(SECOND, 'Run codegen', () => {
      const reactNativePath = path.dirname(getNodePackagePath('react-native'));
      const codegenScript = path.join(
        reactNativePath,
        'scripts',
        'generate-codegen-artifacts.js',
      );
      execa.sync('node', [
        codegenScript,
        '-p',
        process.cwd(),
        '-o',
        options.cwd,
        '-t',
        'ios',
      ]);
    }),
    validate: task(THIRD, 'Check Cocoapods and bundle are available', () => {
      assertDependencies(
        isOnPath('pod', 'CocoaPods'),
        isOnPath('bundle', "Bundler to manage Ruby's gems"),
      );
    }),
    installRubyGems: task(FOURTH, 'Install Ruby Gems', () =>
      execa('bundle', ['install'], {
        cwd: options.cwd,
      }),
    ),
    installDependencies: task(FIFTH, 'Install CocoaPods dependencies', () => {
      /** @type {{[key: string]: string | void}} */
      const env = {
        RCT_NEW_ARCH_ENABLED: options.newArchitecture ? '1' : '0',
        USE_FRAMEWORKS: options.frameworks,
        USE_HERMES: options.hermes ? '1' : '0',
        RCT_IGNORE_PODS_DEPRECATION: '1',
      };
      if (options.frameworks == null) {
        delete env.USE_FRAMEWORKS;
      }
      return execa('bundle', ['exec', 'pod', 'install'], {
        cwd: options.cwd,
        env,
      });
    }),
  }),

  // 2. Build the iOS app using a setup environment
  /**
   * @type {(
   *   options: import('./types').AppleBuildOptions,
   *   ...args: ReadonlyArray<string>
   * ) => import('./types').BuildTasks}
   */
  build: (options, ...args) => ({
    validate: task(
      FIRST,
      "Check you've run xcode-select --install for xcodebuild",
      () => {
        assertDependencies(isOnPath('xcodebuild', 'Xcode Commandline Tools'));
      },
    ),
    hasDependenciesInstalled: task(
      FIRST,
      'Check the native dependencies are installed',
      () => {
        if (options.dependencyManager === 'swiftpm') {
          assertReadable(
            options.cwd,
            SWIFT_PACKAGE_DIRS,
            'npx react-native spm update',
          );
          return;
        }
        assertReadable(
          options.cwd,
          ['Podfile.lock', 'Pods'],
          'yarn run bootstrap ios',
        );
        checkPodfileInSyncWithManifest(
          path.join(options.cwd, 'Podfile.lock'),
          path.join(options.cwd, 'Pods/Manifest.lock'),
        );
      },
    ),
    build: task(SECOND, 'build an app artifact', () => {
      const _args = [
        options.isWorkspace ? '-workspace' : '-project',
        options.name,
        '-configuration',
        options.mode,
      ];
      if (options.scheme != null) {
        _args.push('-scheme', options.scheme);
      }
      if (options.destination != null) {
        switch (options.destination) {
          case 'simulator':
            _args.push('-sdk', 'iphonesimulator');
            break;
          case 'device':
          default:
            _args.push('-destination', options.destination);
            break;
        }
      }

      _args.push(...args);
      return execa('xcodebuild', _args, {cwd: options.cwd, env: options.env});
    }),
  }),

  // 3. Install the built app on a simulator or device
  ios: {
    /** @type {(options: import('./types').AppleInstallApp) => import('./types').InstallTasks} */
    install: options => ({
      validate: task(
        FIRST,
        "Check you've run xcode-select --install for xcrun",
        () => {
          assertDependencies(
            isOnPath('xcrun', 'An Xcode Commandline tool: xcrun'),
          );
        },
      ),
      install: task(SECOND, 'Install the app on a simulator', () =>
        execa('xcrun', ['simctl', 'install', options.device, options.appPath], {
          cwd: options.cwd,
          env: options.env,
        }),
      ),
    }),
  },
};

module.exports = {tasks};
