/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @check-jsdoc
 * @flow
 * @format
 */

const {createLogger} = require('./utils');
const {execSync} = require('node:child_process');
const fs = require('node:fs');
const path = require('node:path');
const {globSync} = require('tinyglobby');

const buildLog = createLogger('SPM');

/** @type {(outputFolder: string) => string} */
function computeProductsFolder(outputFolder) {
  return path.join(outputFolder, 'Build', 'Products');
}

/** @type {(productsFolder: string) => Array<string>} */
function computeFrameworkPaths(productsFolder) {
  // The frameworks are in the products folder under a platform/buildType folder and are directories ending with .framework
  const frameworks = globSync('**/*.framework', {
    cwd: productsFolder,
    expandDirectories: false,
    onlyDirectories: true,
    absolute: true,
  }).map(framework => {
    // NOTE: tinyglobby outputs a trailing slash for directories
    return framework[framework.length - 1] === '/'
      ? framework.slice(0, -1)
      : framework;
  });

  if (frameworks.length === 0) {
    throw new Error(
      `No frameworks found in the output folder: ${productsFolder}`,
    );
  }

  const frameworkPaths = frameworks.filter(p => p.endsWith('React.framework'));
  if (frameworkPaths.length === 0) {
    throw new Error(
      `No React.framework found in the output folder: ${productsFolder}`,
    );
  }

  return frameworkPaths;
}

// MERGEABLE_LIBRARY=YES would also reach static library targets such as glog
// and break their link, so enable it only where MACH_O_TYPE is mh_dylib.
const MERGEABLE_SETTINGS =
  "'MERGEABLE_LIBRARY=$(MERGEABLE_LIBRARY_$(MACH_O_TYPE))' MERGEABLE_LIBRARY_mh_dylib=YES";

/** @type {(buildType: import('./types').BuildFlavor, platform: import('./types').Destination, outputFolder: string, mergeable: boolean) => string} */
function getSwiftPackageBuildCommand(
  buildType,
  platform,
  outputFolder,
  mergeable,
) {
  const command =
    `xcodebuild -scheme React -destination "generic/platform=${platform}" -derivedDataPath "${outputFolder}" ` +
    `-configuration "${buildType}" SKIP_INSTALL=NO BUILD_LIBRARY_FOR_DISTRIBUTION=YES OTHER_SWIFT_FLAGS="-no-verify-emitted-module-interface" ` +
    `DEBUG_INFORMATION_FORMAT="dwarf-with-dsym"`;
  if (buildType !== 'Release') {
    return command;
  }
  // Xcode defaults Release to -Os. Android builds React Native at -O2 in
  // Release. A command-line setting applies to every configuration, so add it
  // only to Release builds.
  const releaseCommand = `${command} GCC_OPTIMIZATION_LEVEL=2`;
  return mergeable ? `${releaseCommand} ${MERGEABLE_SETTINGS}` : releaseCommand;
}

/** @type {(rootFolder: string, buildFolder: string, buildType: import('./types').BuildFlavor, platform: import('./types').Destination, outputFolder: string, mergeable: boolean) => void} */
function buildSwiftPackage(
  rootFolder,
  buildFolder,
  buildType,
  platform,
  outputFolder,
  mergeable,
) {
  const buildCommand = getSwiftPackageBuildCommand(
    buildType,
    platform,
    outputFolder,
    mergeable,
  );
  buildLog(`Building Swift package for ${buildType}`);
  buildLog(buildCommand);

  execSync(buildCommand, {
    cwd: rootFolder,
    stdio: 'inherit',
  });

  // Use glob to find all the frameworks in the output folder
  const productsFolder = computeProductsFolder(outputFolder);
  if (!fs.existsSync(productsFolder)) {
    throw new Error(
      `Output folder does not exist: ${productsFolder}. Did the build fail?`,
    );
  }

  const frameworkPaths = computeFrameworkPaths(productsFolder);
  buildLog('React.frameworks:');
  frameworkPaths.forEach(p => {
    buildLog('  ' + p);
  });
}

module.exports = {
  buildSwiftPackage,
  computeFrameworkPaths,
  computeProductsFolder,
  getSwiftPackageBuildCommand,
};
