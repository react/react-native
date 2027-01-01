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

const {REACT_NATIVE_PACKAGE_DIR, REPO_ROOT} = require('./consts');
const {promises: fs} = require('node:fs');
const path = require('node:path');
const {globSync} = require('tinyglobby');

const WORKSPACES_CONFIG = '{packages,private}/*';

/**
 * @typedef {{
 *   name: string,
 *   version: string,
 *   dependencies?: Record<string, string>,
 *   devDependencies?: Record<string, string>,
 *   files?: ReadonlyArray<string>,
 *   license?: string,
 *   main?: string,
 *   peerDependencies?: Record<string, string>,
 *   private?: boolean,
 *   repository?: {type?: string, url?: string, directory?: string, ...},
 *   ...
 * }} PackageJson
 */
/**
 * @typedef {Readonly<{
 *   // Include the main react-native package
 *   includeReactNative: boolean,
 *
 *   // Include packages marked with `private: true`
 *   includePrivate?: boolean,
 *
 *   // Force include the rn-tester package. Special case of a private package
 *   // that we version and depend on in fbsource.
 *   forceIncludeRNTester?: boolean,
 * }>} PackagesFilter
 */
/**
 * @typedef {{
 *   // The name of the package
 *   name: string,
 *
 *   // The absolute path to the package
 *   path: string,
 *
 *   // The package version
 *   version: string,
 *
 *   // The parsed package.json contents
 *   packageJson: PackageJson,
 * }} PackageInfo
 */
/**
 * @typedef {{
 *   [packageName: string]: PackageInfo,
 * }} ProjectInfo
 */

/**
 * Locates monorepo packages and returns a mapping of package names to their
 * metadata. Considers Yarn workspaces under `packages/` and `private/`.
 *
 * @type {(filter: PackagesFilter) => Promise<ProjectInfo>}
 */
async function getPackages(filter) {
  const {
    includeReactNative,
    includePrivate = false,
    forceIncludeRNTester = false,
  } = filter;

  const packagesEntries = await Promise.all(
    globSync(`${WORKSPACES_CONFIG}/package.json`, {
      cwd: REPO_ROOT,
      absolute: true,
      ignore: includeReactNative ? [] : ['packages/react-native/package.json'],
      expandDirectories: false,
    }).map(parsePackageInfo),
  );

  return Object.fromEntries(
    packagesEntries.filter(([_, {name, packageJson}]) => {
      if (name === '@react-native/tester') {
        return forceIncludeRNTester;
      }
      return packageJson.private !== true || includePrivate;
    }),
  );
}

/**
 * Get the parsed package metadata for the workspace root.
 *
 * @type {() => Promise<PackageInfo>}
 */
async function getWorkspaceRoot() {
  const [, packageInfo] = await parsePackageInfo(
    path.join(REPO_ROOT, 'package.json'),
  );

  return packageInfo;
}

/**
 * Get the parsed package metadata for the main react-native package.
 *
 * @type {() => Promise<PackageInfo>}
 */
async function getReactNativePackage() {
  const [, packageInfo] = await parsePackageInfo(
    path.join(REACT_NATIVE_PACKAGE_DIR, 'package.json'),
  );
  return packageInfo;
}

/** @type {(packageJsonPath: string) => Promise<[string, PackageInfo]>} */
async function parsePackageInfo(packageJsonPath) {
  const packagePath = path.dirname(packageJsonPath);
  /** @type {PackageJson} */
  const packageJson = JSON.parse(await fs.readFile(packageJsonPath, 'utf-8'));

  return [
    packageJson.name,
    {
      name: packageJson.name,
      path: packagePath,
      version: packageJson.version,
      packageJson,
    },
  ];
}

/**
 * Update a given package with the package versions.
 *
 * @type {(packageInfo: PackageInfo, newPackageVersions: Readonly<{[key: string]: string}>) => Promise<void>}
 */
async function updatePackageJson(
  {path: packagePath, packageJson},
  newPackageVersions,
) {
  const packageName = packageJson.name;

  if (packageName in newPackageVersions) {
    packageJson.version = newPackageVersions[packageName];
  }

  /** @type {ReadonlyArray<'dependencies' | 'devDependencies' | 'peerDependencies'>} */
  const dependencyFields = [
    'dependencies',
    'devDependencies',
    'peerDependencies',
  ];
  for (const dependencyField of dependencyFields) {
    const deps = packageJson[dependencyField];

    if (deps == null) {
      continue;
    }

    for (const dependency in newPackageVersions) {
      if (
        dependency in deps &&
        // Preserve wildcard specifiers
        deps[dependency] !== '*'
      ) {
        deps[dependency] = newPackageVersions[dependency];
      }
    }
  }

  return writePackageJson(path.join(packagePath, 'package.json'), packageJson);
}

/**
 * Write a `package.json` file to disk.
 *
 * @type {(packageJsonPath: string, packageJson: PackageJson) => Promise<void>}
 */
async function writePackageJson(packageJsonPath, packageJson) {
  return fs.writeFile(
    packageJsonPath,
    JSON.stringify(packageJson, null, 2) + '\n',
  );
}

module.exports = {
  getPackages,
  getWorkspaceRoot,
  updatePackageJson,
  getReactNativePackage,
};
