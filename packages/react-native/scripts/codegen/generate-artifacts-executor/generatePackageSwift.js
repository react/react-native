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
const {TEMPLATES_FOLDER_PATH} = require('./constants');
const {codegenLog, writeFileSyncIfChanged} = require('./utils');
const fs = require('node:fs');
const path = require('node:path');

const PACKAGE_SWIFT_TEMPLATE_PATH = path.join(
  TEMPLATES_FOLDER_PATH,
  'Package.swift.template',
);
// A line of Package.swift.spm-template, the manifest the SwiftPM scripts install.
const SPM_TEMPLATE_MARKER =
  'This SPM-specific template replaces the CocoaPods codegen template';

function generatePackageSwift(
  /** @type {string} */ projectRoot,
  /** @type {string} */ outputDir,
  /** @type {string} */ reactNativePath,
) {
  const fullOutputPath = path.join(projectRoot, outputDir);
  fs.mkdirSync(outputDir, {recursive: true});
  // Generate PAckage.swift File
  codegenLog('Generating Package.swift');
  const templateH = fs
    .readFileSync(PACKAGE_SWIFT_TEMPLATE_PATH, 'utf8')
    .replace(
      /{reactNativePath}/,
      path.relative(fullOutputPath, reactNativePath),
    );
  const finalPathH = path.join(outputDir, 'Package.swift');
  // The SwiftPM scripts own this file in a SwiftPM app. Overwriting it, even
  // until they restore it, lets an open Xcode cache a broken package graph.
  if (
    fs.existsSync(finalPathH) &&
    fs.readFileSync(finalPathH, 'utf8').includes(SPM_TEMPLATE_MARKER)
  ) {
    codegenLog(`Kept the SwiftPM ${finalPathH}`);
    return;
  }
  writeFileSyncIfChanged(finalPathH, templateH);
  codegenLog(`Generated artifact: ${finalPathH}`);
}

module.exports = {
  generatePackageSwift,
};
