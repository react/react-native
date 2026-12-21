/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @noflow
 * @format
 */

const {collectFlows, loadState} = require('./maestro-ios');
const fs = require('node:fs');
const path = require('node:path');

function prepareTestState(statePath, flowPath) {
  let state;
  try {
    state = loadState(statePath);
  } catch {
    // A missing/invalid state download is recoverable: execute the flows
    // again, and replace malformed JSON before the Maestro runner reads it.
    fs.rmSync(statePath, {force: true});
    return true;
  }
  const flows = collectFlows(flowPath);
  return !(
    flows.length > 0 &&
    flows.every(flow => {
      const key = path
        .relative(process.cwd(), path.resolve(flow))
        .split(path.sep)
        .join('/');
      return state.flows[key]?.status === 'passed';
    })
  );
}

module.exports = {
  prepareTestState,
};
