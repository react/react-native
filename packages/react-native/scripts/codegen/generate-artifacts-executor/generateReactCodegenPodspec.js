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
  REACT_NATIVE_PACKAGE_ROOT_FOLDER,
  TEMPLATES_FOLDER_PATH,
  packageJson,
} = require('./constants');
const {codegenLog, writeFileSyncIfChanged} = require('./utils');
const {execFileSync} = require('node:child_process');
const fs = require('node:fs');
const path = require('node:path');

const REACT_CODEGEN_PODSPEC_TEMPLATE_PATH = path.join(
  TEMPLATES_FOLDER_PATH,
  'ReactCodegen.podspec.template',
);

function generateReactCodegenPodspec(
  /** @type {string} */ appPath,
  /** @type {$FlowFixMe} */ appPkgJson,
  /** @type {string} */ outputPath,
  /** @type {string} */ baseOutputPath,
) {
  const inputFiles = getInputFiles(appPath, appPkgJson);
  const codegenScript = codegenScripts(appPath, baseOutputPath);
  const template = fs.readFileSync(REACT_CODEGEN_PODSPEC_TEMPLATE_PATH, 'utf8');
  const finalPodspec = template
    .replace(/{react-native-version}/, packageJson.version)
    .replace(/{input-files}/, inputFiles)
    .replace(/{codegen-script}/, codegenScript);
  const finalPathPodspec = path.join(outputPath, 'ReactCodegen.podspec');
  writeFileSyncIfChanged(finalPathPodspec, finalPodspec);
  codegenLog(`Generated podspec: ${finalPathPodspec}`);
}

function getInputFiles(
  /** @type {string} */ appPath,
  /** @type {$FlowFixMe} */ appPkgJson,
) {
  const jsSrcsDir = appPkgJson.codegenConfig?.jsSrcsDir;
  if (!jsSrcsDir) {
    return '[]';
  }

  // Normalize appPath so any "Pods/.." segment is collapsed before find runs.
  // Otherwise every find result inherits the search-root prefix containing
  // "/Pods/" and gets dropped by the exclusion filter below.
  const resolvedAppPath = path.resolve(appPath);

  const xcodeproj = String(
    execFileSync('find', [resolvedAppPath, '-type', 'd', '-name', '*.xcodeproj']),
  )
    .trim()
    .split('\n')
    .filter(
      projectPath =>
        !projectPath.includes('/Pods/') && // exclude Pods/Pods.xcodeproj
        !projectPath.includes('/node_modules/'), // exclude all the xcodeproj in node_modules of libraries
    )[0];
  if (!xcodeproj) {
    throw new Error(
      `Cannot find .xcodeproj file inside ${resolvedAppPath}. This is required to determine codegen spec paths relative to native project.`,
    );
  }
  const searchRoot = path.resolve(resolvedAppPath, jsSrcsDir);
  const relativeToRoot = path.relative(resolvedAppPath, searchRoot);
  if (relativeToRoot.startsWith('..') || path.isAbsolute(relativeToRoot)) {
    throw new Error(
      `Invalid codegenConfig.jsSrcsDir outside appPath: ${jsSrcsDir}`,
    );
  }
  const list = String(
    execFileSync('find', [
      searchRoot,
      '-type',
      'f',
      '-not',
      '-path',
      '*/__mocks__/*',
      '-and',
      '(',
      '-name',
      'Native*.js',
      '-or',
      '-name',
      '*NativeComponent.js',
      '-or',
      '-name',
      'Native*.ts',
      '-or',
      '-name',
      '*NativeComponent.ts',
      ')',
    ]),
  )
    .trim()
    .split('\n')
    .filter(Boolean)
    .sort()
    .map(filepath => `"\${PODS_ROOT}/${path.relative(xcodeproj, filepath)}"`)
    .join(',\n');
  return `[${list}]`;
}

function codegenScripts(
  /** @type {string} */ appPath,
  /** @type {string} */ baseOutputPath,
) {
  const relativeAppPath = path.relative(baseOutputPath, appPath);
  const relativeReactNativeRootFolder = path.relative(
    baseOutputPath,
    REACT_NATIVE_PACKAGE_ROOT_FOLDER,
  );
  // Use PODFILE_DIR (set by react_native_post_install) to locate the Podfile
  // directory. PODS_ROOT/.. does not work when Pods/ is a symlink.
  return `<<-SCRIPT
if [ -n "$PODFILE_DIR" ]; then
  RCT_SCRIPT_POD_INSTALLATION_ROOT="$PODFILE_DIR"
else
  pushd "$PODS_ROOT/../" > /dev/null
  RCT_SCRIPT_POD_INSTALLATION_ROOT=$(pwd)
  popd >/dev/null
fi

export RCT_SCRIPT_RN_DIR="$RCT_SCRIPT_POD_INSTALLATION_ROOT/${relativeReactNativeRootFolder}"
export RCT_SCRIPT_APP_PATH="$RCT_SCRIPT_POD_INSTALLATION_ROOT/${relativeAppPath.length === 0 ? '.' : relativeAppPath}"
export RCT_SCRIPT_OUTPUT_DIR="$RCT_SCRIPT_POD_INSTALLATION_ROOT"
export RCT_SCRIPT_TYPE="withCodegenDiscovery"

export SCRIPT_PHASES_SCRIPT="$RCT_SCRIPT_RN_DIR/scripts/react_native_pods_utils/script_phases.sh"
export WITH_ENVIRONMENT="$RCT_SCRIPT_RN_DIR/scripts/xcode/with-environment.sh"
/bin/sh -c '"$WITH_ENVIRONMENT" "$SCRIPT_PHASES_SCRIPT"'
SCRIPT`;
}

module.exports = {
  generateReactCodegenPodspec,
};
