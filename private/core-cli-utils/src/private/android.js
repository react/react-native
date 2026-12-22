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

const {isWindows, task} = require('./utils');
const execa = require('execa');

/**
 * @type {(
 *   taskName: string,
 *   args: import('./types').AndroidArgs,
 *   options: {cwd: string, env?: {[k: string]: string | void}},
 * ) => import('execa').ExecaPromise}
 */
function gradle(taskName, args, options) {
  const gradlew = isWindows ? 'gradlew.bat' : './gradlew';
  return execa(gradlew, [taskName, ...args], {
    cwd: options.cwd,
    env: options.env,
  });
}

/** @type {(sdk: string | null | undefined) => string} */
function androidSdkPath(sdk) {
  return sdk ?? process.env.ANDROID_HOME ?? process.env.ANDROID_SDK ?? '';
}

/** @type {(value: boolean) => string} */
function boolToStr(value) {
  return value ? 'true' : 'false';
}

const FIRST = 1;

//
// Android Tasks
//

/** @type {(config: import('./types').AndroidConfig) => import('./types').AndroidTasks} */
const tasks = config => ({
  assemble: (...gradleArgs) => ({
    run: task(FIRST, 'Assemble Android App', () => {
      const args = [];
      if (config.hermes != null) {
        args.push(`-PhermesEnabled=${boolToStr(config.hermes)}`);
      }
      if (config.newArchitecture != null) {
        args.push(`-PnewArchEnabled=${boolToStr(config.newArchitecture)}`);
      }
      args.push(...gradleArgs);
      return gradle(`${config.name}:assemble${config.mode}`, gradleArgs, {
        cwd: config.cwd,
        env: {ANDROID_HOME: androidSdkPath(config.sdk)},
      });
    }),
  }),
  build: (...gradleArgs) => ({
    run: task(FIRST, 'Assembles and tests Android App', () => {
      const args = [];
      if (config.hermes != null) {
        args.push(`-PhermesEnabled=${boolToStr(config.hermes)}`);
      }
      if (config.newArchitecture != null) {
        args.push(`-PnewArchEnabled=${boolToStr(config.newArchitecture)}`);
      }
      args.push(...gradleArgs);
      return gradle(`${config.name}:bundle${config.mode}`, args, {
        cwd: config.cwd,
        env: {ANDROID_HOME: androidSdkPath(config.sdk)},
      });
    }),
  }),
  /**
   * Useful extra gradle arguments:
   *
   *
   * -PreactNativeDevServerPort=8081 sets the port for the installed app to point towards a Metro
   *                                 server on (for example) 8081.
   */
  install: (...gradleArgs) => ({
    run: task(FIRST, 'Installs the assembled Android App', () =>
      gradle(`${config.name}:install${config.mode}`, gradleArgs, {
        cwd: config.cwd,
        env: {ANDROID_HOME: androidSdkPath(config.sdk)},
      }),
    ),
  }),

  // We are not supporting launching the app and setting up the tunnel for metro <-> app, this is
  // a framework concern. For an example of how one could do this, please look at the community
  // CLI's code:
  // https://github.com/react-native-community/cli/blob/54d48a4e08a1aef334ae6168788e0157a666b4f5/packages/cli-platform-android/src/commands/runAndroid/index.ts#L272C1-L290C2
});

module.exports = {tasks};
