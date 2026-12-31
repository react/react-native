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

'use strict';

const isGitRepo = require('../../shared/isGitRepo');
const {execFileSync} = require('node:child_process');
const {echo, exec, exit} = require('shelljs');

// $FlowFixMe[incompatible-type] Asserts return value
/** @type {<T>(command: () => T, errorMessage: string, gracefulExit?: boolean) => T} */
function exitIfNotOnGit(command, errorMessage, gracefulExit = false) {
  if (isGitRepo()) {
    return command();
  } else {
    echo(errorMessage);
    exit(gracefulExit ? 0 : 1);
  }
}

/** @type {(commitSha: string) => boolean} */
function isTaggedLatest(commitSha) {
  if (!/^[0-9a-f]{40}$/i.test(commitSha)) {
    return false;
  }
  return (
    execFileSync('git', ['rev-list', '-1', 'latest'], {
      encoding: 'utf8',
      stdio: ['ignore', 'pipe', 'pipe'],
    }).trim() === commitSha
  );
}

/** @type {() => string} */
function getBranchName() {
  return exec('git rev-parse --abbrev-ref HEAD', {
    silent: true,
  }).stdout.trim();
}

/** @type {() => string} */
function getCurrentCommit() {
  return isGitRepo()
    ? exec('git rev-parse HEAD', {
        silent: true,
      }).stdout.trim()
    : 'TEMP';
}

module.exports = {
  exitIfNotOnGit,
  getCurrentCommit,
  getBranchName,
  isTaggedLatest,
};
