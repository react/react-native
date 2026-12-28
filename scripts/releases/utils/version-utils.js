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

const VERSION_REGEX = /^v?((\d+)\.(\d+)\.(\d+)(?:-(.+))?)$/;

/** @typedef {'dry-run' | 'release' | 'nightly'} BuildType */
/**
 * @typedef {{
 *   version: string,
 *   major: string,
 *   minor: string,
 *   patch: string,
 *   prerelease: string | null | void,
 * }} Version
 */

/**
 * Parses a version string and performs some checks to verify its validity.
 * A valid version is in the format vX.Y.Z[-KKK] where X, Y, Z are numbers and KKK can be something else.
 * The `builtType` is used to enforce that the major version can assume only specific
 * values.
 *
 * Some examples of valid versions are:
 * - stable: 0.68.1
 * - prerelease: 0.Y.Z-rc.K
 * - e2e-test: X.Y.Z-20221116-2018
 * - nightly: X.Y.Z-20221116-0bc4547fc
 * - dryrun: 1000.0.0
 *
 * @type {(versionStr: string, buildType?: BuildType | null | void) => Version}
 */
function parseVersion(versionStr, buildType) {
  const match = extractMatchIfValid(versionStr);
  const [, version, major, minor, patch, prerelease] = match;

  /** @type {Version} */
  const parsedVersion = {
    version,
    major,
    minor,
    patch,
    prerelease,
  };

  if (buildType != null) {
    if (!validateBuildType(buildType)) {
      throw new Error(`Unsupported build type: ${buildType}`);
    }
    validateVersion(parsedVersion, buildType);
  }

  return parsedVersion;
}

/** @type {(buildType: string) => buildType is BuildType} */
function validateBuildType(buildType) {
  const validBuildTypes = new Set(['release', 'dry-run', 'nightly']);

  // $FlowFixMe[incompatible-type-guard]
  return validBuildTypes.has(buildType);
}

function extractMatchIfValid(/** @type {string} */ versionStr) {
  const match = versionStr.match(VERSION_REGEX);
  if (!match) {
    throw new Error(
      `You must pass a correctly formatted version; couldn't parse ${versionStr}`,
    );
  }
  return match;
}

/** @type {(versionObject: Version, buildType: BuildType) => void} */
function validateVersion(versionObject, buildType) {
  const map = {
    release: validateRelease,
    'dry-run': validateDryRun,
    nightly: validateNightly,
  };

  const validationFunction = map[buildType];
  validationFunction(versionObject);
}

/**
 * Releases are in the form of 0.Y.Z[-RC.0]
 *
 * @type {(version: Version) => void}
 */
function validateRelease(version) {
  const validRelease = isStableRelease(version) || isStablePrerelease(version);
  if (!validRelease) {
    throw new Error(`Version ${version.version} is not valid for Release`);
  }
}

/** @type {(version: Version) => void} */
function validateDryRun(version) {
  if (
    !isMain(version) &&
    !isNightly(version) &&
    !isStableRelease(version) &&
    !isStablePrerelease(version)
  ) {
    throw new Error(`Version ${version.version} is not valid for dry-runs`);
  }
}

/** @type {(version: Version) => void} */
function validateNightly(version) {
  // a valid nightly is a prerelease
  if (!isNightly(version)) {
    throw new Error(`Version ${version.version} is not valid for nightlies`);
  }
}

/** @type {(version: Version) => boolean} */
function isStableRelease(version) {
  return (
    version.major === '0' &&
    !!version.minor.match(/^\d+$/) &&
    !!version.patch.match(/^\d+$/) &&
    version.prerelease == null
  );
}

/** @type {(version: Version) => boolean} */
function isStablePrerelease(version) {
  return !!(
    version.major === '0' &&
    version.minor.match(/^\d+$/) &&
    version.patch.match(/^\d+$/) &&
    (version.prerelease?.startsWith('rc.') ||
      version.prerelease?.startsWith('rc-') ||
      version.prerelease?.match(/^(\d{8})-(\d{4})$/))
  );
}

/** @type {(version: Version) => boolean} */
function isNightly(version) {
  // Check if older nightly version
  if (version.major === '0' && version.minor === '0' && version.patch === '0') {
    return true;
  }

  return version.version.includes('nightly');
}

/** @type {(version: Version) => boolean} */
function isMain(version) {
  return (
    version.major === '1000' && version.minor === '0' && version.patch === '0'
  );
}

/** @type {(branch: string) => boolean} */
function isReleaseBranch(branch) {
  return branch.endsWith('-stable');
}

module.exports = {
  validateBuildType,
  parseVersion,
  isNightly,
  isReleaseBranch,
  isMain,
  isStableRelease,
  isStablePrerelease,
};
