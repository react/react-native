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

function readWorkflow(filename) {
  return YAML.parse(
    fs.readFileSync(path.join(__dirname, '../../workflows', filename), 'utf8'),
  );
}

const workflow = readWorkflow('build-ios-templateapp.yml');
const caller = readWorkflow('test-all.yml');

describe('one iOS template build attempt', () => {
  it('builds both configurations once and gates E2E on the result', () => {
    expect(workflow.jobs.build.strategy.matrix.flavor).toEqual([
      'Debug',
      'Release',
    ]);
    expect(
      Object.entries(caller.jobs)
        .filter(
          ([, job]) =>
            job.uses === './.github/workflows/build-ios-templateapp.yml',
        )
        .map(([name]) => name),
    ).toEqual(['build_ios_templateapp']);
    expect(caller.jobs.test_e2e_ios_templateapp.needs).toBe(
      'build_ios_templateapp',
    );
    expect(caller.jobs.test_e2e_ios_templateapp.if).toBe(
      "needs.build_ios_templateapp.outputs.status == 'success'",
    );
    expect(caller.jobs.test_e2e_ios_templateapp_retry_1).toBeDefined();
    expect(caller.jobs.test_e2e_ios_templateapp_retry_2).toBeDefined();
  });

  it.each(
    ['passed', 'failed', '', undefined].flatMap(debug =>
      ['passed', 'failed', '', undefined].flatMap(release =>
        ['success', 'failure'].map(result => [debug, release, result]),
      ),
    ),
  )(
    'reports Debug=%s and Release=%s with final job result=%s',
    (debug, release, result) => {
      const expression = workflow.on.workflow_call.outputs.status.value
        .match(/\$\{\{([\s\S]*)\}\}/)[1]
        .replace(/\.([a-z]+(?:-[a-z]+)+)/g, '["$1"]');
      expect(
        runInNewContext(expression, {
          jobs: {
            build: {
              result,
              outputs: {'debug-result': debug, 'release-result': release},
            },
          },
        }),
      ).toBe(
        result === 'success' && debug === 'passed' && release === 'passed'
          ? 'success'
          : 'failure',
      );
    },
  );
});
