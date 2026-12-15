/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @noflow
 * @format
 */

const {execFileSync} = require('node:child_process');
const fs = require('node:fs');
const os = require('node:os');
const path = require('node:path');

describe('RNTester iOS E2E retry policy', () => {
  let directory;

  beforeEach(() => {
    directory = fs.mkdtempSync(path.join(os.tmpdir(), 'rntester-e2e-retry-'));
  });

  afterEach(() => {
    fs.rmSync(directory, {recursive: true, force: true});
  });

  it.each([
    ['passed', 'passed', 'success', 'false'],
    ['failed', 'passed', 'failure', 'true'],
    ['passed', 'failed', 'failure', 'true'],
    ['failed', 'failed', 'failure', 'true'],
    ['incomplete', 'passed', 'failure', 'true'],
    ['passed', 'incomplete', 'failure', 'true'],
    ['', 'passed', 'failure', 'true'],
    ['passed', '', 'failure', 'true'],
    ['', '', 'failure', 'true'],
  ])(
    'reports Debug=%s and Release=%s as %s with retryable=%s',
    (debugResult, releaseResult, status, retryable) => {
      const workflow = fs.readFileSync(
        path.join(__dirname, '../../workflows/e2e-ios-rntester.yml'),
        'utf8',
      );
      const report = workflow.slice(workflow.indexOf('\n  report:\n'));
      const script = report
        .match(/^ {8}run: \|\n((?: {10}[^\n]*\n)+)/m)[1]
        .replace(/^ {10}/gm, '');
      const outputPath = path.join(directory, 'output');

      // Execute the workflow's actual result check so completed test failures
      // cannot accidentally become non-retryable again.
      execFileSync('/bin/bash', ['-e', '-c', script], {
        env: {
          ...process.env,
          DEBUG_RESULT: debugResult,
          RELEASE_RESULT: releaseResult,
          GITHUB_OUTPUT: outputPath,
        },
      });

      expect(fs.readFileSync(outputPath, 'utf8')).toBe(
        `status=${status}\nretryable=${retryable}\n`,
      );
    },
  );
});
