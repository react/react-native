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

const {
  exitIfNotOnGit,
  getCurrentCommit,
  isTaggedLatest,
} = require('./scm-utils');
const {parseVersion} = require('./version-utils');
const {spawnSync} = require('node:child_process');

const VALID_NPM_TAG_REGEX = /^[A-Za-z0-9._-]+$/;
const VALID_PACKAGE_NAME_REGEX = /^(?:@[a-z0-9._-]+\/)?[a-z0-9._-]+$/i;

// Get `next` version from npm and +1 on the minor for `main` version
function getMainVersion() {
  const versionStr = getPackageVersionStrByTag('react-native', 'next');
  const {major, minor} = parseVersion(versionStr, 'release');
  return `${major}.${parseInt(minor, 10) + 1}.0`;
}

/**
 * @type {(buildType: 'dry-run' | 'release' | 'nightly') => {
 *   version: string,
 *   tag: string | null | undefined,
 * }}
 */
function getNpmInfo(buildType) {
  const currentCommit = getCurrentCommit();
  const shortCommit = currentCommit.slice(0, 9);

  if (buildType === 'dry-run') {
    return {
      version: `1000.0.0-${shortCommit}`,
      tag: null, // We never end up publishing this
    };
  }

  if (buildType === 'nightly') {
    const mainVersion = getMainVersion();
    const dateIdentifier = new Date()
      .toISOString()
      .slice(0, -14)
      .replace(/[-]/g, '');
    return {
      version: `${mainVersion}-nightly-${dateIdentifier}-${shortCommit}`,
      tag: 'nightly',
    };
  }

  if (buildType === 'release') {
    /** @type {string} */
    let versionTag = '';
    if (
      process.env.GITHUB_REF != null &&
      process.env.GITHUB_REF.includes('/tags/') &&
      process.env.GITHUB_REF_NAME != null &&
      process.env.GITHUB_REF_NAME !== ''
    ) {
      // GITHUB_REF contains the fully qualified ref, for example refs/tags/v0.75.0-rc.0
      // GITHUB_REF_NAME contains the short name, for example v0.75.0-rc.0
      versionTag = process.env.GITHUB_REF_NAME;
    }

    if (versionTag === '') {
      throw new Error(
        'No version tag found in CI. It looks like this script is running in release mode, but the GITHUB_REF_NAME are missing.',
      );
    }

    const {version, major, minor, patch, prerelease} = parseVersion(
      versionTag,
      buildType,
    );

    // See if releaser indicated that this version should be tagged "latest"
    // Set in `trigger-react-native-release`
    const isLatest = exitIfNotOnGit(
      () => isTaggedLatest(currentCommit),
      'Not in git. We do not want to publish anything',
    );

    const releaseBranchTag = `${major}.${minor}-stable`;
    let tag = releaseBranchTag;
    // npm will automatically tag the version as `latest` if no tag is set when we publish
    // To prevent this, use `releaseBranchTag` when we don't want that (ex. releasing a patch on older release)
    if (prerelease != null) {
      if (patch === '0') {
        // Set `next` tag only on prereleases of 0.m.0-RC.k.
        tag = 'next';
      } else {
        tag = '--no-tag';
      }
    } else if (isLatest === true) {
      tag = 'latest';
    }

    return {
      version,
      tag,
    };
  }

  throw new Error(`Unsupported build type: ${buildType}`);
}

/**
 * @type {(
 *   packagePath: string,
 *   packageOptions: {
 *     tags: Array<string> | null | undefined | Array<string | null | undefined>,
 *     access?: 'public' | 'restricted' | null | undefined,
 *   },
 *   execOptions: {silent?: boolean, cwd?: string} | null | undefined,
 * ) => {code: number, stdout: string, stderr: string}}
 */
function publishPackage(packagePath, packageOptions, execOptions) {
  const {tags, access} = packageOptions;
  const args = ['publish'];

  if (tags != null) {
    if (tags.includes('--no-tag')) {
      args.push('--no-tag');
    } else {
      for (const t of tags) {
        if (!t) {
          continue;
        }
        if (!VALID_NPM_TAG_REGEX.test(t)) {
          throw new Error(`Invalid npm tag: ${t}`);
        }
        args.push('--tag', t);
      }
    }
  }

  if (access != null) {
    if (access !== 'public' && access !== 'restricted') {
      throw new Error(`Invalid npm access level: ${access}`);
    }
    args.push('--access', access);
  }

  const npmBin = process.platform === 'win32' ? 'npm.cmd' : 'npm';
  const result = spawnSync(npmBin, args, {
    cwd: packagePath,
    encoding: 'utf8',
    stdio: execOptions?.silent === true ? 'pipe' : 'inherit',
  });

  return {
    code: result.status ?? 1,
    stdout: result.stdout ?? '',
    stderr: result.stderr ?? result.error?.message ?? '',
  };
}

/**
 * `packageName`: name of npm package
 * `tag`: npm tag like `latest` or `next`
 *
 * This will fetch version of `packageName` with npm tag specified
 *
 * @type {(packageName: string, tag: string | null | undefined) => string}
 */
function getPackageVersionStrByTag(packageName, tag) {
  if (!VALID_PACKAGE_NAME_REGEX.test(packageName)) {
    throw new Error(`Invalid npm package name: ${packageName}`);
  }
  if (tag != null && !VALID_NPM_TAG_REGEX.test(tag)) {
    throw new Error(`Invalid npm tag: ${tag}`);
  }
  const packageSpec = tag != null ? `${packageName}@${tag}` : packageName;
  const npmBin = process.platform === 'win32' ? 'npm.cmd' : 'npm';
  const result = spawnSync(npmBin, ['view', packageSpec, 'version'], {
    encoding: 'utf8',
    stdio: 'pipe',
  });

  if (result.status !== 0) {
    throw new Error(
      `Failed to run 'npm view ${packageSpec} version'\n${result.stderr ?? result.error?.message ?? ''}`,
    );
  }
  return (result.stdout ?? '').trim();
}

module.exports = {
  getNpmInfo,
  publishPackage,
  getPackageVersionStrByTag,
};
