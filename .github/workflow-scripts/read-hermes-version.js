/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @noflow
 * @format
 */

const {
  validateHermesVersion,
} = require('../../packages/react-native/scripts/ios-prebuild/hermes-version');
const fs = require('node:fs');

// Run before dependency installation; validation requires only Node itself.
const filename = process.argv[2];
let version;
if (filename === '--properties') {
  const properties = fs.readFileSync(process.argv[3], 'utf8');
  // Generated properties use plain keys and values. Reject escapes and
  // continuations rather than resolve a different version than Properties.load.
  const lines = properties
    .split(/\r\n?|\n/)
    .filter(line => !/^\s*[#!]/.test(line));
  if (lines.some(line => line.includes('\\'))) {
    throw new Error(
      'Expected canonical Hermes properties without escapes or continuations',
    );
  }
  const declarations = lines.filter(line =>
    /^\s*HERMES_VERSION_NAME(?:[\s=:]|$)/.test(line),
  );
  if (declarations.length !== 1) {
    throw new Error('Expected exactly one Hermes version property');
  }
  const match = /^HERMES_VERSION_NAME=([^\r\n]*)$/.exec(declarations[0]);
  if (!match) throw new Error('Expected a canonical Hermes version property');
  version = match[1];
} else {
  const manifest = JSON.parse(fs.readFileSync(filename || 0, 'utf8'));
  version = filename
    ? manifest.dependencies?.['hermes-compiler']
    : manifest.version;
}
if (typeof version !== 'string' || version.length === 0) {
  throw new Error('Missing Hermes compiler version');
}
if ((!filename || filename === '--properties') && version === '0.0.0') {
  throw new Error('Hermes placeholder is only valid in the package manifest');
}
process.stdout.write(validateHermesVersion(version));
