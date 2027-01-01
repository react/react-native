/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow
 * @format
 */

const {
  validateHermesVersion,
} = require('../packages/react-native/scripts/ios-prebuild/hermes-version');
const {execFileSync} = require('node:child_process');
const fs = require('node:fs');
const path = require('node:path');

function main() {
  const packageJsonPath = path.join(
    __dirname,
    '../packages/react-native/package.json',
  );
  const packageJson = JSON.parse(fs.readFileSync(packageJsonPath, 'utf8'));
  const compilerVersion = packageJson.dependencies['hermes-compiler'];
  const suppliedVersion = process.env.REACT_NATIVE_CI_HERMES_VERSION;
  const resolvedVersion =
    suppliedVersion != null && suppliedVersion !== ''
      ? validateHermesVersion(suppliedVersion)
      : null;

  if (compilerVersion === '0.0.0') {
    const version = resolvedVersion ?? 'latest-v1';
    console.log(`Hermes compiler version not set. Updating to ${version}.`);
    const yarnPath = process.env.npm_execpath;
    execFileSync(
      yarnPath ? process.execPath : 'yarn',
      [
        ...(yarnPath ? [yarnPath] : []),
        'workspace',
        'react-native',
        'add',
        `hermes-compiler@${version}`,
        '--exact',
      ],
      {stdio: 'inherit'},
    );
  } else if (resolvedVersion != null && compilerVersion !== resolvedVersion) {
    throw new Error(
      `Pinned Hermes compiler ${compilerVersion} does not match resolved version ${resolvedVersion}`,
    );
  } else {
    console.log(
      `Hermes compiler version set to ${compilerVersion}. Not setting hermes.`,
    );
  }
}

main();
