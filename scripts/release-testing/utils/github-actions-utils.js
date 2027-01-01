#!/usr/bin/env node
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

const fetch = require('node-fetch');
const {execSync: exec} = require('node:child_process');
const {styleText} = require('node:util');

/**
 * @typedef {{
 *   Authorization: string,
 *   Accept: string,
 *   'X-GitHub-Api-Version': string,
 * }} CIHeaders
 */
/**
 * @typedef {{
 *   id: number,
 *   name: string,
 *   run_number: number,
 *   status: 'queued' | 'in_progress' | 'completed',
 *   workflow_id: number,
 *   url: string,
 *   created_at: string,
 *   conclusion:
 *     | 'success'
 *     | 'failure'
 *     | 'neutral'
 *     | 'cancelled'
 *     | 'skipped'
 *     | 'timed_out'
 *     | 'action_required'
 *     | null,
 *   head_commit: {
 *     author: {
 *       name: string,
 *     },
 *     message: string,
 *     ...
 *   },
 *   triggering_actor: {
 *     login: string,
 *     ...
 *   },
 *   run_started_at: string,
 * }} WorkflowRun
 */
/**
 * @typedef {{
 *   id: number,
 *   name: string,
 *   url: string,
 *   archive_download_url: string,
 * }} Artifact
 */
/**
 * @typedef {{
 *   total_count: number,
 *   workflow_runs: Array<WorkflowRun>,
 * }} WorkflowRuns
 */
/**
 * @typedef {{
 *   total_count: number,
 *   artifacts: Array<Artifact>,
 * }} Artifacts
 */

let token;
let ciHeaders;
let artifacts;
let branch;
let baseTemporaryPath;

const reactNativeRepo = 'https://api.github.com/repos/facebook/react-native/';
const reactNativeActionsURL = `${reactNativeRepo}actions/runs`;

/** @type {() => Promise<WorkflowRuns>} */
async function _getActionRunsOnBranch() {
  const url = `${reactNativeActionsURL}?branch=${branch}&per_page=100`;
  const options = {
    method: 'GET',
    headers: ciHeaders,
  };

  // $FlowFixMe[prop-missing] Conflicting .flowconfig in Meta's monorepo
  // $FlowFixMe[incompatible-type]
  const response = await fetch(url, options);
  if (!response.ok) {
    throw new Error(JSON.stringify(await response.json()));
  }

  /** @type {WorkflowRuns} */
  const body = await response.json();
  return body;
}

/** @type {(run_id: number) => Promise<Artifacts>} */
async function _getArtifacts(run_id) {
  const url = `${reactNativeActionsURL}/${run_id}/artifacts?per_page=100`;
  const options = {
    method: 'GET',
    headers: ciHeaders,
  };

  // $FlowFixMe[prop-missing] Conflicting .flowconfig in Meta's monorepo
  // $FlowFixMe[incompatible-type]
  const response = await fetch(url, options);
  if (!response.ok) {
    throw new Error(JSON.stringify(await response.json()));
  }

  /** @type {Artifacts} */
  const body = await response.json();
  return body;
}

function quote(
  /** @type {string} */ text,
  /** @type {string} */ prefix = ' > ',
) {
  return text
    .split('\n')
    .map(line => prefix + line)
    .join('\n');
}

// === Public Interface === //
async function initialize(
  /** @type {string} */ ciToken,
  /** @type {string} */ baseTempPath,
  /** @type {string} */ branchName,
  /** @type {boolean} */ useLastSuccessfulPipeline = false,
) {
  console.info('Getting GHA information');
  baseTemporaryPath = baseTempPath;
  exec(`mkdir -p ${baseTemporaryPath}`);

  branch = branchName;

  token = ciToken;
  ciHeaders = {
    Authorization: `Bearer ${token}`,
    Accept: 'application/vnd.github+json',
    'X-GitHub-Api-Version': '2022-11-28',
  };

  const testAllWorkflows = (await _getActionRunsOnBranch()).workflow_runs
    .filter(w => w.name === 'Test All')
    .sort((a, b) => {
      // Date.getTime is needed to make Flow happy with arithmetic
      return (
        new Date(b.created_at).getTime() - new Date(a.created_at).getTime()
      );
    });

  if (testAllWorkflows.length === 0) {
    console.error('No Test-All workflow found');
    process.exit(1);
  }

  console.log(`\nUsing github workflow run ${testAllWorkflows[0].run_number}`);
  console.log(
    `https://github.com/facebook/react-native/actions/runs/${testAllWorkflows[0].id}\n`,
  );

  let workflow = testAllWorkflows[0];
  if (useLastSuccessfulPipeline) {
    workflow =
      testAllWorkflows.find(
        wf => wf.status === 'completed' && wf.conclusion === 'success',
      ) ?? workflow;
  }

  const commit = workflow.head_commit;
  const hours =
    (new Date().getTime() - new Date(workflow.run_started_at).getTime()) /
    (60 * 60 * 1000);
  const started_by = workflow.triggering_actor.login;

  console.log(
    styleText(
      'green',
      `The artifact being used is from a workflow started ${styleText(['bold', 'magentaBright'], hours.toFixed(0))} hours ago by ${styleText(['bold', 'magentaBright'], started_by)}:

Author: ${styleText('bold', commit.author.name)}
Message:
${styleText('magentaBright', quote(commit.message))}
  `,
    ),
  );

  artifacts = await _getArtifacts(workflow.id);
}

function downloadArtifact(
  /** @type {string} */ artifactURL,
  /** @type {string} */ destination,
) {
  exec(`rm -rf ${destination}`);

  const command = `curl ${artifactURL} \
    -Lo ${destination} \
    -H "Accept: application/vnd.github+json" \
    -H "Authorization: Bearer ${token}" \
    -H "X-GitHub-Api-Version: 2022-11-28"`;

  exec(command, {stdio: 'inherit'});
}

/** @type {() => Promise<string>} */
async function artifactURLForRNTesterAPK() {
  return getArtifactURL('rntester-debug');
}

/** @type {() => Promise<string>} */
async function artifactURLForHermesRNTesterApp() {
  return getArtifactURL('RNTesterApp-NewArch-Debug');
}

/** @type {() => Promise<string>} */
async function artifactURLForMavenLocal() {
  return getArtifactURL('maven-local');
}

/** @type {(artifactName: string) => Promise<string>} */
async function getArtifactURL(artifactName) {
  const filteredUrls = artifacts.artifacts.filter(a => a.name === artifactName);

  if (filteredUrls.length === 0) {
    console.error(
      `No artifact found with name ${artifactName}.\n\nAvailable artifacts: ${artifacts.artifacts.map(a => a.name).join('  ')}`,
    );
    process.exit(1);
  }
  return filteredUrls[0].archive_download_url;
}

/** @type {() => Promise<string>} */
async function artifactURLHermesDebug() {
  return getArtifactURL('hermes-darwin-bin-Debug');
}

/** @type {() => Promise<string>} */
async function artifactURLForReactNative() {
  return getArtifactURL('react-native-package');
}

/** @type {() => string} */
function baseTmpPath() {
  return baseTemporaryPath;
}

module.exports = {
  initialize,
  downloadArtifact,
  artifactURLForRNTesterAPK,
  artifactURLForHermesRNTesterApp,
  artifactURLForMavenLocal,
  artifactURLHermesDebug,
  artifactURLForReactNative,
  baseTmpPath,
};
