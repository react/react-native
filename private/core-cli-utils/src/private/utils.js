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

const execa = require('execa');
const os = require('node:os');

/**
 * @type {<R>(
 *   order: number,
 *   label: string,
 *   action: import('./types').Task<R>['action'],
 * ) => import('./types').Task<R>}
 */
function task(order, label, action) {
  return {
    action,
    label,
    order,
  };
}

const isWindows = os.platform() === 'win32';
const isMacOS = os.platform() === 'darwin';

/** @type {(label: string) => string} */
const toPascalCase = label =>
  label.length === 0 ? '' : label[0].toUpperCase() + label.slice(1);

/**
 * @type {(
 *   dep: string,
 *   description: string,
 * ) => import('./types').PathCheckResult}
 */
function isOnPath(dep, description) {
  /** @type {[string, Array<string>]} */
  const cmd = isWindows ? ['where', [dep]] : ['command', ['-v', dep]];
  try {
    return {
      dep,
      description,
      found: execa.sync(...cmd).exitCode === 0,
    };
  } catch {
    return {
      dep,
      description,
      found: false,
    };
  }
}

/** @type {(...deps: ReadonlyArray<ReturnType<typeof isOnPath>>) => void} */
function assertDependencies(...deps) {
  for (const {found, dep, description} of deps) {
    if (!found) {
      throw new Error(`"${dep}" not found, ${description}`);
    }
  }
}

module.exports = {
  assertDependencies,
  isMacOS,
  isOnPath,
  isWindows,
  task,
  toPascalCase,
};
