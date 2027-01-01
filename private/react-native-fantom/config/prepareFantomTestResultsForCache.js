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

/** @type {(results: {readonly testResults: ReadonlyArray<{readonly numFailingTests: number, readonly testExecError?: unknown | null | undefined, ...}>, ...}) => {readonly testResults: ReadonlyArray<{readonly numFailingTests: number, readonly testExecError?: unknown | null | undefined, ...}>, ...}} */
function prepareFantomTestResultsForCache(results) {
  return {
    ...results,
    testResults: results.testResults.map(testResult =>
      testResult.testExecError != null && testResult.numFailingTests === 0
        ? {...testResult, numFailingTests: 1}
        : testResult,
    ),
  };
}

module.exports = prepareFantomTestResultsForCache;
