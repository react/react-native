/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @noflow
 * @format
 */

const fs = require('node:fs');

// Read the compiler pin from a package manifest, or the version in npm's
// response from stdin. Node is already required by the workflows and tests.
const filename = process.argv[2];
const manifest = JSON.parse(fs.readFileSync(filename || 0, 'utf8'));
const version = filename
  ? manifest.dependencies?.['hermes-compiler']
  : manifest.version;
if (typeof version !== 'string' || version.length === 0) {
  throw new Error('Missing Hermes compiler version');
}
process.stdout.write(version);
