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

// Shared with the core prebuild (kept dependency-light for this cross-package
// require): the headers-only xcframework recipe and the deps namespace spec.
const {
  DEPS_NAMESPACES,
} = require('../../../packages/react-native/scripts/ios-prebuild/headers-spec');
const {
  buildDepsHeadersXcframework,
  stubSlicesFromXcframework,
} = require('../../../packages/react-native/scripts/ios-prebuild/headers-xcframework');
const {
  stripLocalSymbols,
} = require('../../../packages/react-native/scripts/ios-prebuild/strip-symbols');
const {HEADERS_FOLDER, TARGET_FOLDER} = require('./constants');
const {execSync} = require('node:child_process');
const fs = require('node:fs');
const path = require('node:path');

/**
 * Composes the final XCFramework from the artifacts in the build folder
 *
 * @type {(
 *   scheme: string,
 *   configuration: string,
 *   dependencies: ReadonlyArray<import('./types').Dependency>,
 *   rootFolder: string,
 *   buildFolder: string,
 *   identity: string | null | undefined,
 * ) => Promise<void>}
 */
async function createFramework(
  scheme,
  configuration,
  dependencies,
  rootFolder,
  buildFolder,
  identity,
) {
  console.log('✅ Composing iOS XCFramework...');

  // Get the build destination path from the prebuild step
  const frameworksOutputFolder = path.join(buildFolder, 'Build', 'Products');
  const frameworks = fs.readdirSync(frameworksOutputFolder);
  console.log('Frameworks found:', frameworks.join(', '));

  const frameworkPaths = frameworks.map(framework =>
    path.join(frameworksOutputFolder, framework),
  );

  const output = path.join(rootFolder, `${scheme}.xcframework`);

  // Check if output already exists and delete it
  fs.rmSync(output, {recursive: true, force: true});

  console.log('Output path:', output);

  const frameworksArgs = frameworkPaths
    .map(
      framework =>
        `-framework ${path.join(
          framework,
          'PackageFrameworks',
          `${scheme}.framework`,
        )}`,
    )
    .join(' ');

  const command = `xcodebuild -create-xcframework ${frameworksArgs} -output ${output} `;
  execSync(command, {stdio: 'inherit'});

  // Copy bundles into the framework
  copyBundles(scheme, dependencies, output, frameworkPaths);

  // Copy Symbols to symbols folder - copy before headers since we're using the folders inside the xcframework
  // to get the arch slices.
  copySymbols(scheme, output, frameworkPaths, configuration);

  // Copy headers to the framework - start by building the Header folder
  copyHeaders(scheme, dependencies, rootFolder);

  // Emit the headers-only ReactNativeDependenciesHeaders.xcframework sidecar
  // from the root Headers/ just assembled. The binary xcframework is
  // FRAMEWORK-type, so its root Headers/ is invisible to SwiftPM
  // (`HeadersPath` is rejected on framework entries) — the LIBRARY-type
  // sidecar is what auto-serves the deps namespaces. Root Headers/ is
  // slice-uniform (copied once after create-xcframework), so the sidecar
  // stages it per slice, with slice parity derived from the binary artifact.
  const headersXcfw = buildDepsHeadersXcframework(
    rootFolder,
    path.join(output, 'Headers'),
    DEPS_NAMESPACES,
    stubSlicesFromXcframework(output),
  );

  if (identity) {
    signXCFramework(identity, output);
    signXCFramework(identity, headersXcfw);
  }
}

/**
 * Copies headers needed from the package to a Header folder that we'll pass to
 * each framework arch type
 *
 * @type {(
 *   scheme: string,
 *   dependencies: ReadonlyArray<import('./types').Dependency>,
 *   rootFolder: string,
 * ) => void}
 */
function copyHeaders(scheme, dependencies, rootFolder) {
  console.log('Copying header files for dependencies...');

  // Create and clean the header folder
  const headeDestinationFolder = path.join(
    rootFolder,
    `${scheme}.xcframework`,
    'Headers',
  );
  fs.rmSync(headeDestinationFolder, {force: true, recursive: true});
  fs.mkdirSync(headeDestinationFolder, {recursive: true});

  // Now we can go through all dependencies and copy header files for each depencendy
  dependencies.forEach(dep => {
    const depHeaders = path.join(
      rootFolder,
      dep.name,
      TARGET_FOLDER,
      HEADERS_FOLDER,
    );

    // Copy all header files from the dependency to headerTempFolder
    execSync(`cp -r ${depHeaders}/* ${headeDestinationFolder}/`);
  });
}

/**
 * Copies the bundles in the source frameworks to the target xcframework inside the xcframework's Resources folder
 *
 * @type {(
 *   scheme: string,
 *   dependencies: ReadonlyArray<import('./types').Dependency>,
 *   outputFolder: string,
 *   frameworkPaths: Array<string>,
 * ) => void}
 */
function copyBundles(scheme, dependencies, outputFolder, frameworkPaths) {
  console.log('Copying bundles to the framework...');
  // Let's precalculate the target folder. It is the xcframework's output folder with
  // all its targets.
  const targetArchFolders = fs
    .readdirSync(outputFolder)
    .map(p => path.join(outputFolder, p))
    .filter(p => fs.statSync(p).isDirectory());
  // For each framework (in frameworkPaths), copy the bundles from the source folder.
  // A bundle is the name of the framework + _ + target name + .bundle. We can
  // check if the target has a bundle by checking if it defines one or more resources.
  frameworkPaths.forEach(frameworkPath => {
    const frameworkPlatforms = getArchsFromFramework(
      path.join(
        frameworkPath,
        'PackageFrameworks',
        scheme + '.framework',
        scheme,
      ),
    );

    dependencies.forEach(dep => {
      const resources = dep.files.resources;
      if (!resources || resources.length === 0) {
        return;
      }
      // Get bundle source folder
      const bundleName = `${scheme}_${dep.name}.bundle`;
      const sourceBundlePath = path.join(frameworkPath, bundleName);
      if (fs.existsSync(sourceBundlePath)) {
        // Target folder - needs to be copied to the resulting framework
        const targetFolder = targetArchFolders.find(
          targetArchFolder =>
            getArchsFromFramework(
              path.join(targetArchFolder, scheme + '.framework', scheme),
            ) === frameworkPlatforms,
        );
        if (targetFolder) {
          console.log(
            `  ${path.relative(outputFolder, sourceBundlePath)} → ${path.basename(targetFolder)}`,
          );
          const targetBundlePath = path.join(
            targetFolder,
            `${scheme}.framework`,
            bundleName,
          );

          // A bundle is a directory, so we need to copy the whole directory
          execSync(`cp -r "${sourceBundlePath}/" "${targetBundlePath}"`);
        } else {
          throw Error(
            `Could not find target architecture for folder ${path.relative(outputFolder, frameworkPath)}. Expected to find ${frameworkPlatforms}`,
          );
        }
      } else {
        console.warn(`Bundle ${sourceBundlePath} not found`);
      }
    });
  });
}

/**
 * @type {(
 *   scheme: string,
 *   outputFolder: string,
 *   frameworkPaths: Array<string>,
 *   configuration: string,
 * ) => void}
 */
function copySymbols(scheme, outputFolder, frameworkPaths, configuration) {
  console.log('Copying dSym files...');

  const targetArchFolders = fs
    .readdirSync(outputFolder)
    .map(p => path.join(outputFolder, p))
    .filter(p => fs.statSync(p).isDirectory());

  // For each framework (in frameworkPaths), copy the symbols from the source folder.
  frameworkPaths.forEach(frameworkPath => {
    const frameworkPlatforms = getArchsFromFramework(
      path.join(
        frameworkPath,
        'PackageFrameworks',
        scheme + '.framework',
        scheme,
      ),
    );

    // Find the correct target folder based on the current architectures
    const targetFolder = targetArchFolders.find(
      targetArchFolder =>
        frameworkPlatforms ===
        getArchsFromFramework(
          path.join(targetArchFolder, scheme + '.framework', scheme),
        ),
    );

    if (!targetFolder) {
      throw new Error(`Could not find target folder for ${frameworkPath}`);
    }
    const sourceSymbolPath = path.join(
      frameworkPath,
      scheme + '.framework.dSYM',
    );
    if (!fs.existsSync(sourceSymbolPath)) {
      throw new Error(`dSYM folder ${sourceSymbolPath} not found`);
    }

    const archName = path.basename(targetFolder);
    console.log(
      ` ${path.relative(outputFolder, sourceSymbolPath)} → ${archName}`,
    );

    const targetSymbolPath = path.join(
      outputFolder,
      '..',
      'Symbols',
      archName,
      scheme + '.framework.dSYM',
    );
    fs.mkdirSync(targetSymbolPath, {recursive: true});
    execSync(`cp -r "${sourceSymbolPath}/" "${targetSymbolPath}"`);
    // Strip only once the slice's dSYM is safely copied: it is generated
    // from the unstripped binary and is the only source of those symbols.
    if (configuration === 'Release') {
      stripLocalSymbols(
        path.join(targetFolder, `${scheme}.framework`),
        scheme,
        message => console.log(` ${message}`),
      );
    }
  });
}

/** @type {(frameworkPath: string) => string} */
function getArchsFromFramework(frameworkPath) {
  return execSync(`vtool -show-build ${frameworkPath}|grep platform`)
    .toString()
    .split('\n')
    .map(p => p.trim().split(' ')[1])
    .sort((a, b) => a.localeCompare(b))
    .join(' ');
}

/** @type {(identity: string, xcframeworkPath: string) => void} */
function signXCFramework(identity, xcframeworkPath) {
  console.log('Signing XCFramework...');
  const command = `codesign --timestamp --sign "${identity}" ${xcframeworkPath}`;
  execSync(command, {stdio: 'inherit'});
}

module.exports = {createFramework};
