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

// Exact SemVer only: no ranges, whitespace, paths, or shell syntax.
const numeric = '(?:0|[1-9][0-9]*)';
const prerelease = `(?:${numeric}|[0-9A-Za-z-]*[A-Za-z-][0-9A-Za-z-]*)`;
const versionPattern = new RegExp(
  `^${numeric}\\.${numeric}\\.${numeric}(?:-${prerelease}(?:\\.${prerelease})*)?(?:\\+[0-9A-Za-z-]+(?:\\.[0-9A-Za-z-]+)*)?$`,
);

/** @type {(version: unknown) => string} */
function validateHermesVersion(version) {
  if (
    typeof version !== 'string' ||
    versionPattern.exec(version)?.[0] !== version
  ) {
    throw new Error('Hermes version must be an exact semantic version');
  }
  return version;
}

module.exports = {validateHermesVersion};
