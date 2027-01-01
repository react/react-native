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

const generateSpecsCLIExecutor = require('../generate-specs-cli-executor');
const {CORE_LIBRARIES_WITH_OUTPUT_FOLDER} = require('./constants');
const {codegenLog, cpSyncRecursiveIfChanged} = require('./utils');
const fs = require('node:fs');
const os = require('node:os');
const path = require('node:path');

/** @type {(outputPath: string, schemaInfos: ReadonlyArray<$FlowFixMe>, includesGeneratedCode: boolean, platform: string, forceOutputPath?: boolean) => Array<void>} */
function generateNativeCode(
  outputPath,
  schemaInfos,
  includesGeneratedCode,
  platform,
  forceOutputPath = false,
) {
  return schemaInfos.map(schemaInfo => {
    generateCode(
      outputPath,
      schemaInfo,
      includesGeneratedCode,
      platform,
      forceOutputPath,
    );
  });
}

function generateCode(
  /** @type {string} */ outputPath,
  /** @type {$FlowFixMe} */ schemaInfo,
  /** @type {boolean} */ includesGeneratedCode,
  /** @type {string} */ platform,
  /** @type {boolean} */ forceOutputPath = false,
) {
  if (shouldSkipGenerationForFBReactNativeSpec(schemaInfo, platform)) {
    codegenLog(
      '[Codegen - FBReactNativeSpec] Skipping iOS code generation for FBReactNativeSpec as it has been generated already.',
      true,
    );
    return;
  }

  const {name: libraryName, type, android} = schemaInfo.library.config;
  const javaPackageName =
    platform === 'android' ? android?.javaPackageName : undefined;
  const tmpDir = fs.mkdtempSync(
    path.join(os.tmpdir(), 'react-native-codegen-'),
  );
  try {
    const tmpOutputDir = path.join(tmpDir, 'out');
    fs.mkdirSync(tmpOutputDir, {recursive: true});

    codegenLog(`Generating Native Code for ${libraryName} - ${platform}`);
    const useLocalIncludePaths = includesGeneratedCode;
    generateSpecsCLIExecutor.generateSpecFromInMemorySchema(
      platform,
      schemaInfo.schema,
      tmpOutputDir,
      libraryName,
      javaPackageName ?? 'com.facebook.fbreact.specs',
      type,
      useLocalIncludePaths,
    );

    // Finally, copy artifacts to the final output directory.
    const outputDir = forceOutputPath
      ? outputPath
      : (reactNativeCoreLibraryOutputPath(libraryName, platform) ?? outputPath);
    fs.mkdirSync(outputDir, {recursive: true});
    cpSyncRecursiveIfChanged(tmpOutputDir, outputDir);
    codegenLog(`Generated artifacts: ${outputDir}`);
  } finally {
    fs.rmSync(tmpDir, {recursive: true, force: true});
  }
}

function reactNativeCoreLibraryOutputPath(
  /** @type {string} */ libraryName,
  /** @type {string} */ platform,
) {
  return CORE_LIBRARIES_WITH_OUTPUT_FOLDER[libraryName]
    ? CORE_LIBRARIES_WITH_OUTPUT_FOLDER[libraryName][platform]
    : null;
}

function shouldSkipGenerationForFBReactNativeSpec(
  /** @type {$FlowFixMe} */ schemaInfo,
  /** @type {string} */ platform,
) {
  if (
    platform !== 'ios' ||
    schemaInfo.library.config.name !== 'FBReactNativeSpec'
  ) {
    return false;
  }

  const fbReactNativeSpecOutputPath =
    CORE_LIBRARIES_WITH_OUTPUT_FOLDER.FBReactNativeSpec.ios;
  const fbReactNativeSpecAbsolutePath = path.resolve(
    fbReactNativeSpecOutputPath,
  );
  return (
    fbReactNativeSpecAbsolutePath.includes('node_modules') &&
    fs.existsSync(fbReactNativeSpecAbsolutePath) &&
    fs.readdirSync(fbReactNativeSpecAbsolutePath).length > 0
  );
}

module.exports = {
  generateNativeCode,
  generateCode,
};
