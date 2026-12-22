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

// As far as Flow is concerned, this package is Node-only.
/** @typedef {import('./node').DebuggerShellPreparationResult} DebuggerShellPreparationResult */

// Because Electron doesn't support package.json `exports`, we need to
// switch at runtime.
/** @type {typeof import('./node')} */
module.exports =
  'electron' in process.versions
    ? // $FlowFixMe[incompatible-type]
      require('./electron')
    : require('./node');
