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
  validateHermesVersion,
} = require('../../../packages/react-native/scripts/ios-prebuild/hermes-version');
const {REACT_NATIVE_PACKAGE_DIR} = require('../../shared/consts');
const {
  getPackages,
  getReactNativePackage,
  getWorkspaceRoot,
  updatePackageJson,
} = require('../../shared/monorepoUtils');
const {getPackageVersionStrByTag} = require('./npm-utils');
const {promises: fs} = require('node:fs');
const path = require('node:path');

const MAVEN_VERSIONS_FILE_PATH = path.join(
  REACT_NATIVE_PACKAGE_DIR,
  'sdks',
  'hermes-engine',
  'version.properties',
);

const GRADLE_PROPERTIES_PATH = path.join(
  REACT_NATIVE_PACKAGE_DIR,
  '..',
  '..',
  'gradle.properties',
);

// TODO: rename 'latest-v1' to 'latest' once V1 is the only Hermes on npm
/** @type {() => Promise<string>} */
async function getLatestHermesVersion() {
  return getPackageVersionStrByTag('hermes-compiler', 'latest-v1');
}

/**
 * Updates gradle.properties to use stable Hermes instead of nightly.
 * This is needed because main uses nightly Hermes, but release branches
 * should use stable Hermes from Maven Central.
 */
async function setStableHermesForReleaseBranch() {
  let content = await fs.readFile(GRADLE_PROPERTIES_PATH, 'utf8');

  content = content.replace(
    'react.internal.useHermesStable=false',
    'react.internal.useHermesStable=true',
  );
  content = content.replace(
    'react.internal.useHermesNightly=true',
    'react.internal.useHermesNightly=false',
  );

  await fs.writeFile(GRADLE_PROPERTIES_PATH, content, 'utf8');
  console.info('Switched gradle.properties to use stable Hermes');
}

/** @type {(hermesVersion: string) => Promise<void>} */
async function updateHermesCompilerVersionInDependencies(hermesVersion) {
  const packages = await getPackages({
    includePrivate: true,
    includeReactNative: true,
  });

  const packagesToUpdate = [
    await getWorkspaceRoot(),
    ...Object.values(packages),
  ];

  // Update generated files in packages/react-native/
  await Promise.all(
    packagesToUpdate.map(pkg =>
      updatePackageJson(pkg, {'hermes-compiler': hermesVersion}),
    ),
  );
}

/** @type {(hermesVersion: string) => Promise<void>} */
async function updateHermesRuntimeDependenciesVersions(hermesVersion) {
  const newVersionsFile = `HERMES_VERSION_NAME=${hermesVersion}`;

  await fs.writeFile(MAVEN_VERSIONS_FILE_PATH, newVersionsFile.trim() + '\n');
}

/** @type {(hermesVersion: string | null | undefined) => Promise<void>} */
async function updateHermesVersionsToPrebuilt(hermesVersion) {
  let version = hermesVersion;
  if (version == null || version === '') {
    const {packageJson} = await getReactNativePackage();
    const pin = packageJson.dependencies?.['hermes-compiler'];
    version =
      pin != null && pin !== '' && pin !== '0.0.0'
        ? pin
        : await getLatestHermesVersion();
  }
  version = validateHermesVersion(version);
  await updateHermesCompilerVersionInDependencies(version);
  await updateHermesRuntimeDependenciesVersions(version);
}

module.exports = {
  setStableHermesForReleaseBranch,
  updateHermesVersionsToPrebuilt,
  updateHermesCompilerVersionInDependencies,
  updateHermesRuntimeDependenciesVersions,
};
