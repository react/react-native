/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @check-jsdoc
 * @flow strict
 * @format
 */

const path = require('node:path');

/**
 * The absolute path to the repo root.
 * @type {string}
 */
const REPO_ROOT = path.resolve(__dirname, '../..');

/**
 * The absolute path to the packages directory (note: this directory alone may
 * not match the "workspaces" config in package.json).
 * @type {string}
 */
const PACKAGES_DIR = path.join(REPO_ROOT, 'packages');

/**
 * The absolute path to the repo private directory.
 * @type {string}
 */
const PRIVATE_DIR = path.join(REPO_ROOT, 'private');

/**
 * The absolute path to the repo scripts directory.
 * @type {string}
 */
const SCRIPTS_DIR = path.join(REPO_ROOT, 'scripts');

/**
 * The absolute path to the react-native package.
 * @type {string}
 */
const REACT_NATIVE_PACKAGE_DIR = path.join(
  REPO_ROOT,
  'packages',
  'react-native',
);

/**
 * The absolute path to the rn-tester package.
 * @type {string}
 */
const RN_TESTER_DIR = path.join(REPO_ROOT, 'packages', 'rn-tester');

module.exports = {
  PACKAGES_DIR,
  PRIVATE_DIR,
  REACT_NATIVE_PACKAGE_DIR,
  REPO_ROOT,
  RN_TESTER_DIR,
  SCRIPTS_DIR,
};
