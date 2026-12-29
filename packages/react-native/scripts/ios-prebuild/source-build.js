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

/**
 * What an app needs staged to build React Native from source, from the
 * react-native package it installed: the internal header tree, the public
 * header trees, React.framework's resources and the core codegen. The stage
 * functions take the package root explicitly, never the working directory,
 * and a second run with unchanged sources changes nothing.
 *
 * Everything this module loads ships in the npm package (see `files` in
 * package.json); __tests__/source-build-test.js keeps the two in step.
 */

const {
  CORE_LIBRARIES_WITH_OUTPUT_FOLDER,
  REACT_NATIVE_PACKAGE_ROOT_FOLDER,
} = require('../codegen/generate-artifacts-executor/constants');
const {
  generateFBReactNativeSpecIOS,
} = require('../codegen/generate-artifacts-executor/generateFBReactNativeSpecIOS');
const {stageReactResources} = require('./framework-resources');
const {
  REACT_FRAMEWORK_DIR,
  REACT_NATIVE_HEADERS_DIR,
  stagePublicHeaders,
} = require('./headers-stage');
const {stageInternalHeaders} = require('./internal-headers');
const path = require('node:path');

/**
 * Generates FBReactNativeSpec into React/FBReactNativeSpec of the react-native
 * package these scripts belong to, where the CocoaPods build and prepack put it
 * too. Codegen always writes there, so the package is not a parameter.
 *
 * @type {() => {root: string, outputDir: string}}
 */
function prepareCoreCodegen() {
  const root = path.resolve(REACT_NATIVE_PACKAGE_ROOT_FOLDER);
  generateFBReactNativeSpecIOS(root);
  return {
    root,
    outputDir: CORE_LIBRARIES_WITH_OUTPUT_FOLDER.FBReactNativeSpec.ios,
  };
}

module.exports = {
  REACT_FRAMEWORK_DIR,
  REACT_NATIVE_HEADERS_DIR,
  prepareCoreCodegen,
  stageInternalHeaders,
  stagePublicHeaders,
  stageReactResources,
};
