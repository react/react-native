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
const path = require('node:path');
const {runInNewContext} = require('node:vm');
const YAML = require('yaml');

// These workflow outputs only compare strings and combine booleans. Evaluate
// their actual expressions here; GitHub property names containing hyphens need
// bracket notation in JavaScript.
function output(name, jobs) {
  const workflow = fs.readFileSync(
    path.join(__dirname, '../../workflows/e2e-ios-rntester.yml'),
    'utf8',
  );
  const declaration = workflow
    .split('\njobs:\n')[0]
    .split(`      ${name}:\n`)[1];
  const value = declaration
    .split('\n')
    .find(line => line.startsWith('        value:'));
  const expression = value
    .match(/\$\{\{ (.+) \}\}/)[1]
    .replace(/jobs\.test\.outputs\.([a-z-]+)/g, 'jobs.test.outputs["$1"]');
  return String(runInNewContext(expression, {jobs}));
}

describe('RNTester iOS E2E retry policy', () => {
  it.each([false, true])(
    'keeps reporting failures soft only before the final attempt (fail-on-error=%s)',
    failOnError => {
      const workflow = YAML.parse(
        fs.readFileSync(
          path.join(__dirname, '../../workflows/e2e-ios-rntester.yml'),
          'utf8',
        ),
      );
      const reporting = workflow.jobs.test.steps.find(
        step => step.id === 'report-status',
      );
      const expression = reporting['continue-on-error']
        .match(/\$\{\{([\s\S]*)\}\}/)[1]
        .replace('inputs.fail-on-error', 'inputs["fail-on-error"]');
      expect(
        runInNewContext(expression, {inputs: {'fail-on-error': failOnError}}),
      ).toBe(!failOnError);
    },
  );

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
      const jobs = {
        test: {
          result: 'success',
          outputs: {
            'debug-result': debugResult,
            'release-result': releaseResult,
          },
        },
      };
      expect(output('status', jobs)).toBe(status);
      expect(output('retryable', jobs)).toBe(retryable);
    },
  );

  it.each(['failure', 'cancelled', 'skipped'])(
    'keeps a %s matrix job retryable when a configuration result is missing',
    result => {
      const jobs = {
        test: {
          result,
          outputs: {
            'release-result': 'passed',
          },
        },
      };
      expect(output('status', jobs)).toBe('failure');
      expect(output('retryable', jobs)).toBe('true');
    },
  );
});
