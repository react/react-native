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

const {
  generateFBReactNativeSpecIOS,
} = require('../codegen/generate-artifacts-executor/generateFBReactNativeSpecIOS');
const {stripLocalSymbols} = require('./strip-symbols');
const utils = require('./utils');
const childProcess = require('node:child_process');
const fs = require('node:fs');
const path = require('node:path');

const {execSync, execFileSync} = childProcess;
const {createLogger, findFirst} = utils;

const frameworkLog = createLogger('XCFramework');

/** @type {(buildFolder: string, required: boolean) => string | null | undefined} */
function resolveHermesHeaders(buildFolder, required) {
  const hermesArtifacts = path.join(buildFolder, 'artifacts', 'hermes');
  const baseInclude = path.join(hermesArtifacts, 'destroot', 'include');
  if (fs.existsSync(path.join(baseInclude, 'hermes', 'hermes.h'))) {
    return baseInclude;
  }

  const includeDir = findFirst(hermesArtifacts, name => name === 'include', 8);
  if (
    includeDir != null &&
    fs.existsSync(path.join(includeDir, 'hermes', 'hermes.h'))
  ) {
    return includeDir;
  }

  if (required) {
    throw new Error(
      'Cannot compose ReactNativeHeaders: <hermes/...> will not resolve because ' +
        "hermes/hermes.h is missing. Stage the hermes-ios tarball's " +
        'destroot/include into .build/artifacts/hermes before composing.',
    );
  }
  return null;
}

function buildXCFrameworks(
  /** @type {string} */ rootFolder,
  /** @type {string} */ buildFolder,
  /** @type {Array<string>} */ frameworkFolders,
  /** @type {import('./types').BuildFlavor} */ buildType,
  /** @type {string | null | undefined} */ identity,
  /** @type {boolean} */ requireHermes = false,
) {
  // Let's run codegen for FBReactNativeSpec otherwise some headers will be missing
  generateFBReactNativeSpecIOS('.');

  const outputPath = path.join(
    buildFolder,
    'output',
    'xcframeworks',
    buildType,
    'React.xcframework',
  );
  // Delete any previous output
  try {
    fs.rmSync(outputPath, {recursive: true, force: true});
  } catch (error) {
    frameworkLog(
      `Error deleting folder: ${outputPath}. Check if the folder exists.`,
      'error',
    );
    return;
  }

  // Build the XCFrameworks by using each framework folder as input
  const frameworks = frameworkFolders
    .map(frameworkFolder => {
      return `-framework "${frameworkFolder}"`;
    })
    .join(' ');

  const buildCommand = `xcodebuild -create-xcframework ${frameworks} -output ${outputPath} -allow-internal-distribution`;

  frameworkLog(buildCommand);
  try {
    execSync(buildCommand, {
      cwd: rootFolder,
      stdio: 'inherit',
    });
  } catch (error) {
    frameworkLog(
      `Error building XCFramework: ${error.message}. Check if the build was successful.`,
      'error',
    );
    return;
  }

  // Copy Symbols to symbols folder
  const symbolicatedSlices = copySymbols(outputPath, frameworkFolders);

  // Emit the headers-spec layout into every slice's React.framework and build
  // the ReactNativeHeaders headers-only xcframework beside it. This is the only
  // header surface consumers compile against — no root Headers/, no clang VFS
  // overlay. MUST run before signing (spec R7: the signature pins the manifest).
  const {
    buildReactNativeHeadersXcframework,
    computeSpecPlan,
    emitReactFrameworkHeaders,
  } = require('./headers-compose');
  const plan = computeSpecPlan(rootFolder);
  // Built header tree from the slice jobs (downloaded to `.build/headers`).
  // When present, the compose sources header CONTENT from here (see
  // stageEntries) so build-time generated/stamped headers — notably the
  // version-stamped ReactNativeVersion.h — ship without re-stamping this
  // checkout. Absent (e.g. a local compose with no prior build) → source tree.
  const builtHeadersDir = path.join(buildFolder, 'headers');
  const overlayDir = fs.existsSync(builtHeadersDir) ? builtHeadersDir : null;
  emitReactFrameworkHeaders(outputPath, plan, rootFolder, overlayDir);
  // ReactNativeHeaders is PURE-RN — the third-party deps namespaces ship in
  // the ReactNativeDependenciesHeaders sidecar built by the deps prebuild
  // (scripts/releases/ios-prebuild), so the core compose no longer needs the
  // deps artifact's headers.
  // Fold the Hermes public headers (`<hermes/...>`) into the PUBLISHED
  // ReactNativeHeaders so consumers resolve `<hermes/hermes.h>` out of the box
  // (same fold ensureHeadersLayout does consumer-side). The hermes-ios tarball
  // is staged at .build/artifacts/hermes/destroot/include by the hermes prebuild
  // step; pass it when its `hermes/` namespace is present, else null for local
  // development. CI release composition requires it and fails closed.
  const hermesHeaders = resolveHermesHeaders(buildFolder, requireHermes);
  const headersXcfw = buildReactNativeHeadersXcframework(
    path.dirname(outputPath),
    plan,
    rootFolder,
    true, // include the mac-catalyst slice in the real compose
    hermesHeaders,
    overlayDir,
  );

  // Strip only slices whose dSYM was copied (it is made from the unstripped
  // binary), and only after the headers are emitted: the re-sign seals the
  // framework's final contents.
  if (buildType === 'Release') {
    symbolicatedSlices.forEach(slice =>
      stripLocalSymbols(
        path.join(slice, 'React.framework'),
        'React',
        frameworkLog,
      ),
    );
  }

  if (identity) {
    signXCFramework(identity, outputPath);
    signXCFramework(identity, headersXcfw);
  }

  // Tar the output folder to a .tar.gz file
  const tarFilePath = path.join(
    buildFolder,
    'output',
    'xcframeworks',
    buildType,
    'React.xcframework.tar.gz',
  );
  frameworkLog('Creating tar file: ' + tarFilePath);
  try {
    // Ship ReactNativeHeaders.xcframework alongside React.xcframework in the
    // reactnative-core artifact so the React-Core-prebuilt pod can vend both
    // (React.framework -> <React/...>, ReactNativeHeaders -> every other
    // namespace). The headers-only xcframework is a sibling of React.xcframework.
    execFileSync(
      'tar',
      [
        '-czf',
        tarFilePath,
        '-C',
        path.dirname(outputPath),
        'React.xcframework',
        path.basename(headersXcfw),
      ],
      {stdio: 'inherit'},
    );
  } catch (error) {
    frameworkLog(
      `Error creating tar file: ${error.message}. Check if the tar command is available.`,
      'warning',
    );
  }

  // Publish ReactNativeHeaders alongside React.
  const headersTarPath = path.join(
    buildFolder,
    'output',
    'xcframeworks',
    buildType,
    'ReactNativeHeaders.xcframework.tar.gz',
  );
  frameworkLog('Creating tar file: ' + headersTarPath);
  try {
    execFileSync(
      'tar',
      [
        '-czf',
        headersTarPath,
        '-C',
        path.dirname(headersXcfw),
        'ReactNativeHeaders.xcframework',
      ],
      {stdio: 'inherit'},
    );
  } catch (error) {
    frameworkLog(
      `Error creating ReactNativeHeaders tar: ${error.message}`,
      'warning',
    );
  }
}

/** @type {(outputPath: string, frameworkFolders: Array<string>) => Array<string>} */
function copySymbols(outputPath, frameworkFolders) {
  frameworkLog('Copying symbols to symbols folder...');
  const targetArchFolders = fs
    .readdirSync(outputPath)
    .map(p => path.join(outputPath, p))
    .filter(folder => {
      return (
        fs.statSync(folder).isDirectory() &&
        !folder.endsWith('Headers') &&
        !folder.endsWith('Modules')
      );
    });

  const symbolOutput = path.join(outputPath, '..', 'Symbols');
  const symbolicatedSlices = [];
  frameworkFolders.forEach(frameworkFolder => {
    // Get archs for current symbol slice
    const frameworkPlatforms = getArchsFromFramework(
      path.join(frameworkFolder, 'React'),
    );
    if (frameworkPlatforms) {
      const targetFolder = targetArchFolders.find(
        targetArchFolder =>
          getArchsFromFramework(
            path.join(targetArchFolder, 'React.framework', 'React'),
          ) === frameworkPlatforms,
      );
      if (!targetFolder) {
        frameworkLog(
          `No target folder found for symbol slice: ${frameworkFolder}`,
          'error',
        );
        return;
      }
      const targetSymbolPath = path.join(
        symbolOutput,
        path.basename(targetFolder),
      );
      const sourceSymbolPath = path.join(
        frameworkFolder,
        '..',
        '..',
        'React.framework.dSYM',
      );
      if (!fs.existsSync(sourceSymbolPath)) {
        throw new Error(`dSYM folder ${sourceSymbolPath} not found`);
      }
      console.log(
        `  ${path.relative(outputPath, sourceSymbolPath)} → ${path.basename(targetFolder)}`,
      );
      fs.mkdirSync(targetSymbolPath, {recursive: true});
      execSync(`cp -r ${sourceSymbolPath} ${targetSymbolPath}`);
      symbolicatedSlices.push(targetFolder);
    }
  });
  return symbolicatedSlices;
}

function getArchsFromFramework(/** @type {string} */ frameworkPath) {
  try {
    return execSync(`vtool -show-build ${frameworkPath}|grep platform`)
      .toString()
      .split('\n')
      .map(p => p.trim().split(' ')[1])
      .sort((a, b) => a.localeCompare(b))
      .join(' ');
  } catch (error) {
    return '';
  }
}

function signXCFramework(
  /** @type {string} */ identity,
  /** @type {string} */ xcframeworkPath,
) {
  frameworkLog('Signing XCFramework...');
  const command = `codesign --timestamp --sign "${identity}" ${xcframeworkPath}`;
  execSync(command, {stdio: 'inherit'});
}

module.exports = {
  buildXCFrameworks,
  resolveHermesHeaders,
};
