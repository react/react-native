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

require('../../../scripts/shared/babelRegister').registerForMonorepo();

/** @type {typeof import('./ScreenshotReporter').default} */
const createScreenshotReporter = require('./ScreenshotReporter').default;

module.exports = createScreenshotReporter;
