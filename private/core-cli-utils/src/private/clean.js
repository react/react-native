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

const {
  assertDependencies,
  isMacOS,
  isOnPath,
  isWindows,
  task,
} = require('./utils');
const execa = require('execa');
const {existsSync, readdirSync, rm} = require('node:fs');
const os = require('node:os');
const path = require('node:path');

const FIRST = 1,
  SECOND = 2;

/** @type {(pathname: string) => void} */
const rmrf = pathname => {
  if (!existsSync(pathname)) {
    return;
  }
  rm(pathname, {force: true, maxRetries: 3, recursive: true});
};

/**
 * Removes the contents of a directory matching a given pattern, but keeps the directory.
 * @private
 * @type {(directory: string, filePattern: RegExp) => () => Promise<void>}
 */
function deleteDirectoryContents(directory, filePattern) {
  return async function deleteDirectoryContentsAction() {
    const base = path.dirname(directory);
    const files = readdirSync(base).filter((/** @type {string} */ filename) =>
      filePattern.test(filename),
    );
    for (const filename of files) {
      rmrf(path.join(base, filename));
    }
  };
}

/**
 * Removes a directory recursively.
 * @private
 * @type {(directory: string) => () => Promise<void>}
 */
function deleteDirectory(directory) {
  return async function cleanDirectoryAction() {
    rmrf(directory);
  };
}

/**
 * Deletes the contents of the tmp directory matching a given pattern.
 * @private
 * @type {(filepattern: RegExp) => () => Promise<void>}
 */
function deleteTmpDirectoryContents(filepattern) {
  return deleteDirectoryContents(os.tmpdir(), filepattern);
}

const platformGradlew = isWindows ? 'gradlew.bat' : 'gradlew';

// The tasks that cleanup various build artefacts.
/* eslint sort-keys: "off" */
/** @type {import('./types').CleanTasks} */
const tasks = {
  /**
   * Cleans up the Android Gradle cache
   */
  android: (androidSrcDir, opts) => ({
    validate: task(FIRST, 'Check gradlew is available', () => {
      assertDependencies(isOnPath(platformGradlew, 'Gradle wrapper'));
    }),
    run: task(SECOND, '🧹 Clean Gradle cache', () => {
      const gradlew = path.join(androidSrcDir ?? 'android', platformGradlew);
      const script = path.basename(gradlew);
      const cwd = path.dirname(gradlew);
      return execa(isWindows ? script : './' + script, ['clean'], {
        cwd,
        ...opts,
      });
    }),
  }),

  /**
   * Aggressively cleans up all Metro caches.
   */
  metro: () => ({
    metro: task(
      FIRST,
      '🧹 Clean Metro cache',
      deleteTmpDirectoryContents(/^metro-.+/),
    ),
    haste: task(
      FIRST,
      '🧹 Clean Haste cache',
      deleteTmpDirectoryContents(/^haste-map-.+/),
    ),
    react_native: task(
      FIRST,
      '🧹 Clean React Native cache',
      deleteTmpDirectoryContents(/^react-.+/),
    ),
  }),

  /**
   * Cleans up the `node_modules` folder and optionally garbage collects the npm cache.
   */
  npm: projectRootDir => ({
    node_modules: task(
      FIRST,
      '🧹 Clean node_modules',
      deleteDirectory(path.join(projectRootDir, 'node_modules')),
    ),
    verify_cache: task(
      SECOND,
      '🔬 Verify npm cache',
      (/** @type {import('execa').Options | null | undefined} */ opts) =>
        execa('npm', ['cache', 'verify'], {cwd: projectRootDir, ...opts}),
    ),
  }),

  /**
   * Stops Watchman and clears its cache
   */
  watchman: projectRootDir => ({
    stop: task(
      FIRST,
      '✋ Stop Watchman',
      (/** @type {import('execa').Options | null | undefined} */ opts) =>
        execa(isWindows ? 'tskill' : 'killall', ['watchman'], {
          cwd: projectRootDir,
          ...opts,
        }),
    ),
    cache: task(
      SECOND,
      '🧹 Delete Watchman cache',
      (/** @type {import('execa').Options | null | undefined} */ opts) =>
        execa('watchman', ['watch-del-all'], {cwd: projectRootDir, ...opts}),
    ),
  }),

  /**
   * Cleans up the Yarn cache
   */
  yarn: projectRootDir => ({
    clean: task(
      FIRST,
      '🧹 Clean Yarn cache',
      (/** @type {import('execa').Options | null | undefined} */ opts) =>
        execa('yarn', ['cache', 'clean'], {cwd: projectRootDir, ...opts}),
    ),
  }),
};

if (isMacOS) {
  /**
   * Cleans up the local and global CocoaPods cache
   */
  tasks.cocoapods = projectRootDir => ({
    clean: task(
      FIRST,
      '🧹 Clean CocoaPods pod cache',
      (/** @type {import('execa').Options | null | undefined} */ opts) =>
        execa('bundle', ['exec', 'pod', 'deintegrate'], {
          cwd: projectRootDir,
          ...opts,
        }),
    ),
  });
}

module.exports = {
  deleteDirectory,
  deleteDirectoryContents,
  deleteTmpDirectoryContents,
  tasks,
};
