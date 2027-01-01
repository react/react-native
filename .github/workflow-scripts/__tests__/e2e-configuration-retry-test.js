/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @noflow
 * @format
 */

const {spawnSync} = require('node:child_process');
const fs = require('node:fs');
const path = require('node:path');
const {runInNewContext} = require('node:vm');
const YAML = require('yaml');

function readWorkflow(filename) {
  return YAML.parse(
    fs.readFileSync(path.join(__dirname, '../../workflows', filename), 'utf8'),
  );
}

const caller = readWorkflow('test-all.yml');

// Evaluate the actual YAML expressions, including JSON passed to each retry.
function evaluate(expression, context) {
  const source = expression
    .match(/\$\{\{([\s\S]*)\}\}/)[1]
    .replace(/\.([a-z]+(?:-[a-z]+)+)/g, '["$1"]');
  return runInNewContext(source, {
    contains: (array, item) => array.includes(item),
    fromJSON: JSON.parse,
    format: (pattern, ...args) =>
      pattern.replace(/\{\{|\}\}|\{(\d+)\}/g, (match, index) =>
        index == null ? match[0] : args[Number(index)],
      ),
    cancelled: () => false,
    ...context,
  });
}

describe('RNTester iOS reporting failures', () => {
  it.each([false, true])(
    'keeps reporting failures soft only before the final attempt (fail-on-error=%s)',
    failOnError => {
      const workflow = readWorkflow('e2e-ios-rntester.yml');
      const reporting = workflow.jobs.test.steps.find(
        step => step.id === 'report-status',
      );
      expect(
        evaluate(reporting['continue-on-error'], {
          inputs: {'fail-on-error': failOnError},
        }),
      ).toBe(!failOnError);
    },
  );
});

describe.each([
  ['e2e-ios-rntester.yml', 'test_e2e_ios_rntester', ['Debug', 'Release']],
  [
    'e2e-android-rntester.yml',
    'test_e2e_android_rntester',
    ['debug', 'release'],
  ],
  ['e2e-ios-templateapp.yml', 'test_e2e_ios_templateapp', ['Debug', 'Release']],
  [
    'e2e-android-templateapp.yml',
    'test_e2e_android_templateapp',
    ['debug', 'release'],
  ],
])('%s configuration retries', (filename, family, bothFlavors) => {
  const workflow = readWorkflow(filename);
  const [debug, release] = bothFlavors;
  const passes = {[debug]: 'passed', [release]: 'passed'};

  function results(
    outputs,
    flavors = bothFlavors,
    previousResults = {},
    jobResult = 'success',
  ) {
    return Object.fromEntries(
      Object.entries(workflow.on.workflow_call.outputs).map(
        ([name, output]) => {
          const value = evaluate(output.value, {
            jobs: {test: {outputs, result: jobResult}},
            inputs: {
              flavors: JSON.stringify(flavors),
              'previous-results': JSON.stringify(previousResults),
            },
          });
          return [name, name === 'status' ? value : JSON.parse(value)];
        },
      ),
    );
  }

  if (filename === 'e2e-ios-templateapp.yml') {
    it('retries both attempted configurations when a post step fails after reporting passes', () => {
      expect(
        results(
          {'debug-result': 'passed', 'release-result': 'passed'},
          bothFlavors,
          {},
          'failure',
        ),
      ).toEqual({
        status: 'failure',
        results: {Debug: 'failed', Release: 'failed'},
        'failed-flavors': bothFlavors,
      });
    });

    it.each(bothFlavors)(
      'retries only attempted %s after a post step fails, retaining the omitted pass',
      flavor => {
        const other = flavor === 'Debug' ? 'Release' : 'Debug';
        expect(
          results(
            {[`${flavor.toLowerCase()}-result`]: 'passed'},
            [flavor],
            {[other]: 'passed'},
            'failure',
          ),
        ).toEqual({
          status: 'failure',
          results: {[flavor]: 'failed', [other]: 'passed'},
          'failed-flavors': [flavor],
        });
      },
    );

    it('retains known passes when the matrix already reports a failed configuration', () => {
      expect(
        results(
          {'debug-result': 'passed', 'release-result': 'failed'},
          bothFlavors,
          {},
          'failure',
        ),
      ).toEqual({
        status: 'failure',
        results: {Debug: 'passed', Release: 'failed'},
        'failed-flavors': ['Release'],
      });
    });
  }

  it('does not retry when both configurations pass', () => {
    expect(
      results({'debug-result': 'passed', 'release-result': 'passed'}),
    ).toEqual({results: passes, 'failed-flavors': [], status: 'success'});
  });

  it.each(bothFlavors)('retries only the failed %s configuration', flavor => {
    const outputs = {'debug-result': 'passed', 'release-result': 'passed'};
    outputs[`${flavor.toLowerCase()}-result`] = 'failed';
    expect(results(outputs)['failed-flavors']).toEqual([flavor]);
  });

  it('retains a successful configuration across multiple retries', () => {
    const first = results({
      'debug-result': 'passed',
      'release-result': 'failed',
    });
    const second = results(
      {'release-result': 'failed'},
      first['failed-flavors'],
      first.results,
    );
    const third = results(
      {'release-result': 'passed'},
      second['failed-flavors'],
      second.results,
    );
    expect(second['failed-flavors']).toEqual([release]);
    expect(third.status).toBe('success');
    expect(third.results).toEqual(passes);
  });

  it.each(bothFlavors)(
    'keeps %s retryable if setup or reporting loses its result',
    flavor => {
      const other = flavor === debug ? release : debug;
      const result = results({}, [flavor], passes);
      expect(result.status).toBe('failure');
      expect(result.results).toEqual({[flavor]: 'failed', [other]: 'passed'});
      expect(result['failed-flavors']).toEqual([flavor]);
    },
  );

  it('retries both configurations when neither result is available', () => {
    expect(results({})['failed-flavors']).toEqual(bothFlavors);
  });

  it('does not treat an omitted configuration without a prior pass as passed', () => {
    expect(
      results({'release-result': 'passed'}, [release])['failed-flavors'],
    ).toEqual([debug]);
  });

  it.each(['incomplete', 'unknown', ''])(
    'normalizes a %s current result to failure',
    result => {
      expect(
        results({'debug-result': result, 'release-result': 'passed'}, [debug], {
          [release]: 'passed',
        })['failed-flavors'],
      ).toEqual([debug]);
    },
  );

  it('creates only failed configuration jobs in both caller retries', () => {
    let previous = results({
      'debug-result': 'failed',
      'release-result': 'passed',
    });
    for (const attempt of [1, 2]) {
      const predecessor = family + (attempt === 1 ? '' : '_retry_1');
      const job = caller.jobs[`${family}_retry_${attempt}`];
      const context = {
        needs: {
          [predecessor]: {
            result: 'success',
            outputs: {
              status: previous.status,
              results: JSON.stringify(previous.results),
              'failed-flavors': JSON.stringify(previous['failed-flavors']),
            },
          },
        },
      };
      expect(evaluate(job.if, context)).toBe(true);
      const inputs = {
        flavors: evaluate(job.with.flavors, context),
        'previous-results': evaluate(job.with['previous-results'], context),
      };
      expect(
        evaluate(workflow.jobs.test.strategy.matrix.flavor, {inputs}),
      ).toEqual([debug]);
      expect(JSON.parse(inputs['previous-results'])[release]).toBe('passed');
      expect(job.with['retry-attempt']).toBe(attempt);
      expect(job.with['fail-on-error'] === true).toBe(attempt === 2);
      previous = results(
        {'debug-result': attempt === 1 ? 'failed' : 'passed'},
        JSON.parse(inputs.flavors),
        JSON.parse(inputs['previous-results']),
      );
    }
    expect(previous).toEqual({
      status: 'success',
      results: passes,
      'failed-flavors': [],
    });
  });

  it('recovers when a failed workflow has no outputs', () => {
    for (const attempt of [1, 2]) {
      const predecessor = family + (attempt === 1 ? '' : '_retry_1');
      const job = caller.jobs[`${family}_retry_${attempt}`];
      const context = {
        needs: {[predecessor]: {result: 'failure', outputs: {}}},
      };
      expect(evaluate(job.if, context)).toBe(true);
      expect(JSON.parse(evaluate(job.with.flavors, context))).toEqual(
        bothFlavors,
      );
      expect(evaluate(job.with['previous-results'], context)).toBe('{}');
    }
  });

  it('falls back to a nonempty matrix when a failed job reports all passes and an empty retry list', () => {
    for (const attempt of [1, 2]) {
      const predecessor = family + (attempt === 1 ? '' : '_retry_1');
      const job = caller.jobs[`${family}_retry_${attempt}`];
      const context = {
        needs: {
          [predecessor]: {
            result: 'failure',
            outputs: {
              status: 'success',
              results: JSON.stringify(passes),
              'failed-flavors': '[]',
            },
          },
        },
      };
      expect(evaluate(job.if, context)).toBe(true);
      expect(JSON.parse(evaluate(job.with.flavors, context))).toEqual(
        bothFlavors,
      );
      expect(
        JSON.parse(evaluate(job.with['previous-results'], context)),
      ).toEqual(passes);
    }
  });

  it.each([
    ['success', false],
    ['cancellation', true],
  ])('does not retry after %s', (_reason, cancelled) => {
    for (const attempt of [1, 2]) {
      const predecessor = family + (attempt === 1 ? '' : '_retry_1');
      const job = caller.jobs[`${family}_retry_${attempt}`];
      expect(
        evaluate(job.if, {
          needs: {
            [predecessor]: {
              result: cancelled ? 'failure' : 'success',
              outputs: {status: cancelled ? 'failure' : 'success'},
            },
          },
          cancelled: () => cancelled,
        }),
      ).toBe(false);
    }
  });
});

describe.each([
  'e2e-ios-rntester.yml',
  'e2e-android-rntester.yml',
  'e2e-ios-templateapp.yml',
  'e2e-android-templateapp.yml',
])('%s input boundary', filename => {
  const workflow = readWorkflow(filename);
  const validate = workflow.jobs.test.steps[0];
  it.each([
    '$(touch /tmp/rn-flavor-injection)',
    'debug; exit 0',
    'Debug\nRelease',
    '../release',
    'unknown',
    '',
  ])('rejects invalid flavor %s before setup', flavor => {
    const result = spawnSync('/bin/bash', ['-e', '-c', validate.run], {
      env: {...process.env, TEST_FLAVOR: flavor},
      encoding: 'utf8',
    });
    expect(result.status).toBe(1);
  });
  it.each(
    filename.includes('-ios-') ? ['Debug', 'Release'] : ['debug', 'release'],
  )('accepts existing flavor %s', flavor => {
    expect(
      spawnSync('/bin/bash', ['-e', '-c', validate.run], {
        env: {...process.env, TEST_FLAVOR: flavor},
      }).status,
    ).toBe(0);
  });
  it('passes the flavor through env and never interpolates it in shell source', () => {
    expect(workflow.jobs.test.env.TEST_FLAVOR).toBe('${{ matrix.flavor }}');
    for (const step of workflow.jobs.test.steps)
      expect(step.run || '').not.toMatch(/\$\{\{\s*matrix\.flavor/);
  });
});

it.each([
  'e2e-ios-rntester.yml',
  'e2e-android-rntester.yml',
  'e2e-ios-templateapp.yml',
  'e2e-android-templateapp.yml',
])(
  'guards flavor-dependent cleanup and reporting after invalid input in %s',
  filename => {
    const workflow = readWorkflow(filename);
    expect(workflow.jobs.test.steps[0].id).toBe('validate-flavor');
    const cleanup = workflow.jobs.test.steps.filter(step =>
      step.if?.includes('always()'),
    );
    expect(cleanup.length).toBeGreaterThan(0);
    for (const step of cleanup) {
      for (const outcome of ['failure', 'skipped', 'success']) {
        expect(
          evaluate(step.if, {
            always: () => true,
            steps: {'validate-flavor': {outcome}},
            job: {status: 'failure'},
          }),
        ).toBe(outcome === 'success');
      }
    }
  },
);
