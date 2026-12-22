/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @format
 */

import type {ExecaPromise, Options as ExecaOptions} from 'execa';

export type Task<R = unknown> = {
  order: number,
  label: string,
  action: () => R,
};

export type PathCheckResult = {
  found: boolean,
  dep: string,
  description: string,
};

export type AndroidBuildMode = 'Debug' | 'Release';

export type AndroidPath = string;
export type AndroidArgs = ReadonlyArray<string>;

export type AndroidConfig = {
  cwd: AndroidPath,
  hermes?: boolean,
  mode: AndroidBuildMode,
  name: string,
  newArchitecture?: boolean,
  sdk?: AndroidPath,
};

export type AndroidTasks = {
  assemble: (...gradleArgs: AndroidArgs) => {
    run: Task<ExecaPromise>,
  },
  build: (...gradleArgs: AndroidArgs) => {
    run: Task<ExecaPromise>,
  },
  install: (...gradleArgs: AndroidArgs) => {
    run: Task<ExecaPromise>,
  },
};

export type HermesConfig = {
  // Path where hermes is is installed
  // iOS: Pods/hermes-engine
  path: string,
  // iOS: <hermes.path>/destroot/bin/hermesc
  hermesc: string,
};

export type BundlerWatch = {
  readonly mode: 'watch',
  callback?: (metro: ExecaPromise) => void,
};

export type BundlerBuild = {
  readonly mode: 'bundle',
};

export type Bundler = BundlerWatch | BundlerBuild;

export type BundlerOptions = {
  // Metro's config: https://metrobundler.dev/docs/configuration/
  config?: string,
  // Typically index.{ios,android}.js
  entryFile: string,
  readonly platform: 'ios' | 'android' | string,
  dev: boolean,
  // Metro built main bundle
  outputJsBundle: string,
  minify: boolean,
  optimize: boolean,
  // Generate a source map file
  outputSourceMap: string,
  // Where to pass the final bundle. Typically this is the App's resource
  // folder, however this is app specific. React Native will need to know where
  // this is to bootstrap your application.  See:
  // - Android: https://reactnative.dev/docs/integration-with-existing-apps?language=kotlin#creating-a-release-build-in-android-studio
  // - iOS: https://reactnative.dev/docs/integration-with-existing-apps?language=swift#2-event-handler
  outputBundle: string,
  cwd: string,

  jsvm: 'hermes' | 'jsc',
  hermes?: HermesConfig,

  ...Bundler,
};

export type Bundle = {
  validate?: Task<void>,
  javascript: Task<ExecaPromise>,
  sourcemap?: Task<void>,
  validateHermesc?: Task<ExecaPromise>,
  convert?: Task<ExecaPromise>,
  compose?: Task<ExecaPromise>,
};

export type AppleBuildMode = 'Debug' | 'Release';

export type AppleDependencyManager = 'cocoapods' | 'swiftpm';

export type AppleOptions = {
  // The directory where the Xcode project is located
  cwd: string,
  // The environment variables to pass to the build command
  env?: {[key: string]: string | void, ...},
};

export type AppleBuildOptions = {
  isWorkspace: boolean,
  name: string,
  mode: AppleBuildMode,
  scheme?: string,
  destination: 'device' | 'simulator' | string,
  // How the project gets its native dependencies. Defaults to 'cocoapods'.
  dependencyManager?: AppleDependencyManager,
  ...AppleOptions,
};

export type AppleBootstrapOption = {
  // Enabled by default
  hermes: boolean,
  newArchitecture: boolean,
  frameworks?: 'static' | 'dynamic',
  ...AppleOptions,
};

export type AppleInstallApp = {
  // Install the app on a simulator or device, typically this is the description from
  // `xcrun simctl list devices`
  device: string,
  appPath: string,
  bundleId: string,
  ...AppleOptions,
};

export type BootstrapTasks = {
  cleanupBuildFolder: Task<void>,
  runCodegen: Task<void>,
  validate: Task<void>,
  installRubyGems: Task<ExecaPromise>,
  installDependencies: Task<ExecaPromise>,
};

export type BuildTasks = {
  validate: Task<void>,
  hasDependenciesInstalled: Task<void>,
  build: Task<ExecaPromise>,
};

export type InstallTasks = {
  validate: Task<void>,
  install: Task<ExecaPromise>,
};

export type CocoaPodsClean = {
  clean: Task<ExecaPromise>,
};

export type AndroidClean = {
  validate: Task<void>,
  run: Task<ExecaPromise>,
};

export type MetroClean = {
  metro: Task<Promise<void>>,
  haste: Task<Promise<void>>,
  react_native: Task<Promise<void>>,
};

export type NpmClean = {
  node_modules: Task<Promise<void>>,
  verify_cache: Task<ExecaPromise>,
};

export type WatchmanClean = {
  stop: Task<ExecaPromise>,
  cache: Task<ExecaPromise>,
};

export type YarnClean = {
  clean: Task<ExecaPromise>,
};

export type CleanTasks = {
  android: (andoirdSrcDir: ?string, opts?: ExecaOptions) => AndroidClean,
  cocoapods: CocoaPodsClean,
  metro: () => MetroClean,
  npm: (projectRootDir: string) => NpmClean,
  watchman: (projectRootDir: string) => WatchmanClean,
  yarn: (projectRootDir: string) => YarnClean,
  cocoapods?: (projectRootDir: string) => CocoaPodsClean,
};
