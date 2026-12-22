/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @noflow
 * @format
 */

const {
  recordJobFailure,
  reportFinalAttemptResults,
  reportJobResult,
  reportTestResults,
} = require('../report-test-results');

const context = {
  serverUrl: 'https://github.com',
  repo: {owner: 'react', repo: 'react-native'},
  runId: 40446700902,
  job: 'test',
};
const jobUrl =
  'https://github.com/react/react-native/actions/runs/40446700902/job/122302861049';
const failedTest = {outcome: 'failure', conclusion: 'success'};

function createCore() {
  const core = {
    setOutput: jest.fn(),
    setFailed: jest.fn(),
    warning: jest.fn(),
    summary: {addRaw: jest.fn(), write: jest.fn().mockResolvedValue(undefined)},
  };
  core.summary.addRaw.mockReturnValue(core.summary);
  return core;
}

function createGithub(jobs) {
  return {
    paginate: jest.fn().mockResolvedValue(jobs),
    rest: {actions: {listJobsForWorkflowRunAttempt: jest.fn()}},
  };
}

function job(name, url = jobUrl) {
  return {name, html_url: url, runner_name: 'runner', status: 'in_progress'};
}

function recordArguments(core, github, steps = {'run-tests': failedTest}) {
  return {
    context,
    core,
    github,
    steps,
    flavor: 'debug',
    runnerName: 'runner',
    attempt: 2,
    jobStatus: 'success',
  };
}

async function render(needs, failOnError = true) {
  const core = createCore();
  await reportTestResults({context, core, needs, failOnError, attempt: 3});
  return core;
}

describe('test job failure recording', () => {
  it('records tolerated test failures with their exact job name and log link', async () => {
    const core = createCore();
    const name = 'test_e2e_android_rntester_retry_2 / test (debug)';
    const github = createGithub([job(name)]);
    await recordJobFailure(recordArguments(core, github));
    expect(core.setOutput).toHaveBeenCalledWith('status', 'failure');
    expect(core.setOutput).toHaveBeenCalledWith(
      'failure-debug',
      JSON.stringify({name, url: jobUrl, steps: ['run-tests']}),
    );
    expect(github.paginate).toHaveBeenCalledWith(
      github.rest.actions.listJobsForWorkflowRunAttempt,
      {
        owner: 'react',
        repo: 'react-native',
        run_id: context.runId,
        attempt_number: 2,
        per_page: 100,
      },
    );
  });

  it('records failures in steps without an explicit id using the job status and API', async () => {
    const core = createCore();
    const github = createGithub([
      {
        ...job('template / build (Debug)'),
        steps: [{name: 'Build the app', conclusion: 'failure'}],
      },
    ]);
    await recordJobFailure({
      ...recordArguments(core, github, {}),
      context: {...context, job: 'build'},
      flavor: 'Debug',
      jobStatus: 'failure',
    });
    expect(JSON.parse(core.setOutput.mock.calls[1][1])).toEqual({
      name: 'template / build (Debug)',
      url: jobUrl,
      steps: ['Build the app'],
    });
  });

  it('does not overwrite matrix failures when another configuration passes', async () => {
    const core = createCore();
    const github = createGithub([]);
    await recordJobFailure(
      recordArguments(core, github, {
        'run-tests': {outcome: 'success', conclusion: 'success'},
      }),
    );
    expect(core.setOutput).not.toHaveBeenCalled();
    expect(github.paginate).not.toHaveBeenCalled();
  });

  it('ignores tolerated state-download failures when tests pass', async () => {
    const core = createCore();
    const github = createGithub([]);
    await recordJobFailure(
      recordArguments(core, github, {
        download: {outcome: 'failure', conclusion: 'success'},
        'run-tests': {outcome: 'success', conclusion: 'success'},
      }),
    );
    expect(core.setOutput).not.toHaveBeenCalled();
  });

  it.each(['failure', 'cancelled'])(
    'records an upstream step with outcome %s',
    async outcome => {
      const core = createCore();
      const github = createGithub([job('test (debug)')]);
      await recordJobFailure(
        recordArguments(core, github, {
          setup: {outcome, conclusion: outcome},
          'run-tests': {outcome: 'skipped', conclusion: 'skipped'},
        }),
      );
      expect(JSON.parse(core.setOutput.mock.calls[1][1]).steps).toEqual([
        'setup',
      ]);
    },
  );

  it('preserves the failure when the API lookup fails', async () => {
    const core = createCore();
    const github = createGithub([]);
    github.paginate.mockRejectedValue(new Error('permission denied'));
    await recordJobFailure(recordArguments(core, github));
    expect(core.setOutput).toHaveBeenCalledWith('status', 'failure');
    expect(JSON.parse(core.setOutput.mock.calls[1][1])).toEqual({
      name: 'test (debug)',
      url: `${context.serverUrl}/react/react-native/actions/runs/${context.runId}/attempts/2`,
      steps: ['run-tests'],
    });
    expect(core.warning).toHaveBeenCalled();
  });

  it.each(['debug', 'release'])(
    'identifies the %s job when concurrent matrix jobs share a runner name',
    async flavor => {
      const core = createCore();
      const name = `caller / test (${flavor})`;
      const url = `${jobUrl}-${flavor}`;
      const github = createGithub([
        job('caller / test (release)', `${jobUrl}-release`),
        job('caller / test (debug)', `${jobUrl}-debug`),
      ]);
      await recordJobFailure({...recordArguments(core, github), flavor});
      expect(core.setOutput).toHaveBeenCalledWith(
        `failure-${flavor}`,
        JSON.stringify({name, url, steps: ['run-tests']}),
      );
      expect(core.warning).not.toHaveBeenCalled();
    },
  );

  it('distinguishes build and test jobs on the same runner', async () => {
    const core = createCore();
    const github = createGithub([
      job('caller / test (debug)'),
      job('caller / build (debug)', `${jobUrl}-build`),
    ]);
    await recordJobFailure({
      ...recordArguments(core, github, {}),
      context: {...context, job: 'build'},
      jobStatus: 'failure',
    });
    expect(JSON.parse(core.setOutput.mock.calls[1][1])).toEqual({
      name: 'caller / build (debug)',
      url: `${jobUrl}-build`,
      steps: ['job failure'],
    });
  });

  it('does not link a completed retry when the current job is not listed', async () => {
    const core = createCore();
    const github = createGithub([
      {...job('earlier / test (debug)'), status: 'completed'},
    ]);
    await recordJobFailure(recordArguments(core, github));
    expect(JSON.parse(core.setOutput.mock.calls[1][1]).url).toBe(
      `${context.serverUrl}/react/react-native/actions/runs/${context.runId}/attempts/2`,
    );
    expect(core.warning).toHaveBeenCalled();
  });

  it('selects only the current job on a reused runner', async () => {
    const core = createCore();
    const github = createGithub([
      {...job('earlier / test (debug)'), status: 'completed'},
      job('current / test (debug)'),
      {...job('other / test (debug)'), runner_name: 'other-runner'},
    ]);
    await recordJobFailure(recordArguments(core, github));
    expect(JSON.parse(core.setOutput.mock.calls[1][1]).name).toBe(
      'current / test (debug)',
    );
  });

  it('falls back rather than linking to an ambiguous job', async () => {
    const core = createCore();
    const github = createGithub([
      job('first / test (debug)'),
      job('second / test (debug)'),
    ]);
    await recordJobFailure(recordArguments(core, github));
    expect(JSON.parse(core.setOutput.mock.calls[1][1]).name).toBe(
      'test (debug)',
    );
    expect(core.warning).toHaveBeenCalled();
  });

  it('normalises iOS matrix names and supports non-matrix jobs', async () => {
    const core = createCore();
    const args = recordArguments(
      core,
      createGithub([job('caller / test (Release)'), job('caller / test')]),
    );
    await recordJobFailure({...args, flavor: 'Release'});
    expect(core.setOutput.mock.calls[1][0]).toBe('failure-release');
    expect(JSON.parse(core.setOutput.mock.calls[1][1]).name).toBe(
      'caller / test (Release)',
    );
    await recordJobFailure({...args, flavor: undefined});
    expect(core.setOutput.mock.calls[3][0]).toBe('failure');
    expect(JSON.parse(core.setOutput.mock.calls[3][1]).name).toBe(
      'caller / test',
    );
  });
});

describe('reporting inside test jobs', () => {
  async function report({
    passed = false,
    steps = {'run-tests': failedTest},
    failOnError = false,
    jobStatus = 'success',
    flavor = 'debug',
    github = createGithub([
      job(`caller / test${flavor ? ` (${flavor})` : ''}`),
    ]),
  } = {}) {
    const core = createCore();
    await reportJobResult({
      ...recordArguments(core, github, steps),
      passed,
      failOnError,
      jobStatus,
      flavor,
    });
    return core;
  }

  it('writes a passing configuration result and summary in the test job', async () => {
    const core = await report({
      passed: true,
      steps: {'run-tests': {outcome: 'success', conclusion: 'success'}},
    });
    expect(core.setOutput).toHaveBeenCalledWith('status', 'success');
    expect(core.setOutput).toHaveBeenCalledWith('debug-result', 'passed');
    expect(core.summary.write).toHaveBeenCalled();
    expect(core.setFailed).not.toHaveBeenCalled();
    expect(core.warning).not.toHaveBeenCalled();
  });

  it('reports a completed suite skipped using saved state as passed', async () => {
    const core = await report({
      passed: true,
      steps: {'run-tests': {outcome: 'skipped', conclusion: 'skipped'}},
    });
    expect(core.setOutput).toHaveBeenCalledWith('debug-result', 'passed');
    expect(core.setOutput).toHaveBeenCalledWith('status', 'success');
  });

  it('keeps intermediate failures retryable with the exact log link', async () => {
    const core = await report();
    expect(core.setOutput).toHaveBeenCalledWith('status', 'failure');
    expect(core.setOutput).toHaveBeenCalledWith('debug-result', 'failed');
    expect(core.setFailed).not.toHaveBeenCalled();
    expect(core.warning).toHaveBeenCalledWith(expect.stringContaining(jobUrl));
    expect(core.summary.addRaw.mock.calls[0][0]).toContain(`](${jobUrl})`);
  });

  it('fails the final attempt in the test job while retaining its result output', async () => {
    const core = await report({failOnError: true});
    expect(core.setFailed).toHaveBeenCalledWith(
      expect.stringContaining('caller / test (debug)'),
    );
    expect(core.setOutput).toHaveBeenCalledWith('debug-result', 'failed');
  });

  it('does not hide a tolerated failure behind a passing test-state flag', async () => {
    const core = await report({passed: true});
    expect(core.setOutput).toHaveBeenCalledWith('debug-result', 'failed');
  });

  it('reports missing test results as failed even without recorded step failures', async () => {
    const core = await report({steps: {}});
    expect(core.setOutput).toHaveBeenCalledWith('debug-result', 'failed');
    expect(core.setOutput).toHaveBeenCalledWith('status', 'failure');
  });

  it.each(['failure', 'cancelled', 'skipped'])(
    'preserves a %s job result even when test state says passed',
    async jobStatus => {
      const core = await report({passed: true, jobStatus, steps: {}});
      expect(core.setOutput).toHaveBeenCalledWith('debug-result', 'failed');
      expect(core.setOutput).toHaveBeenCalledWith('status', 'failure');
    },
  );

  it('supports Fantom without matrix configuration outputs', async () => {
    const core = await report({flavor: null, failOnError: true});
    expect(core.setFailed).toHaveBeenCalled();
    expect(core.setOutput).toHaveBeenCalledWith('status', 'failure');
    expect(
      core.setOutput.mock.calls.some(([name]) => name.endsWith('-result')),
    ).toBe(false);
  });

  it('keeps API lookup failures from preventing diagnostics and final failure', async () => {
    const github = createGithub([]);
    github.paginate.mockRejectedValue(new Error('permission denied'));
    const core = await report({github, failOnError: true});
    expect(core.setFailed).toHaveBeenCalled();
    expect(core.setOutput).toHaveBeenCalledWith('debug-result', 'failed');
    expect(core.summary.write).toHaveBeenCalled();
  });

  it('does not emit a passing result if writing the summary fails', async () => {
    const core = createCore();
    core.summary.write.mockRejectedValue(new Error('disk full'));
    await expect(
      reportJobResult({
        ...recordArguments(core, createGithub([]), {}),
        passed: true,
        failOnError: false,
      }),
    ).rejects.toThrow('disk full');
    expect(core.setOutput).not.toHaveBeenCalledWith('debug-result', 'passed');
    expect(core.setOutput).not.toHaveBeenCalledWith('status', 'success');
  });
});

describe('test report jobs', () => {
  it('reports both failing configurations even though their job conclusion is success', async () => {
    const debug = {
      name: 'test / test (debug)',
      url: jobUrl,
      steps: ['run-tests'],
    };
    const release = {
      ...debug,
      name: 'test / test (release)',
      url: `${jobUrl}-release`,
    };
    const core = await render({
      test: {
        result: 'success',
        outputs: {
          status: 'failure',
          'failure-debug': JSON.stringify(debug),
          'failure-release': JSON.stringify(release),
        },
      },
    });
    expect(core.setOutput).toHaveBeenCalledWith('status', 'failure');
    expect(core.setFailed).toHaveBeenCalledWith(
      expect.stringContaining(debug.name),
    );
    expect(core.setFailed).toHaveBeenCalledWith(
      expect.stringContaining(release.name),
    );
    const summary = core.summary.addRaw.mock.calls[0][0];
    expect(summary).toContain(`](${debug.url})`);
    expect(summary).toContain(`](${release.url})`);
  });

  it('does not hide an unrecorded setup failure behind another matrix failure', async () => {
    const core = await render({
      test: {
        result: 'failure',
        outputs: {
          status: 'failure',
          'failure-release': JSON.stringify({
            name: 'test (release)',
            url: jobUrl,
            steps: ['run-tests'],
          }),
        },
      },
    });
    expect(core.setFailed).toHaveBeenCalledWith(
      expect.stringContaining('test (release)'),
    );
    expect(core.setFailed).toHaveBeenCalledWith(
      expect.stringContaining('test: job failure'),
    );
  });

  it('keeps intermediate retries non-fatal while reporting their failures', async () => {
    const core = await render(
      {test: {result: 'success', outputs: {status: 'failure'}}},
      false,
    );
    expect(core.setOutput).toHaveBeenCalledWith('status', 'failure');
    expect(core.setFailed).not.toHaveBeenCalled();
    expect(core.warning).toHaveBeenCalledWith(
      expect.stringContaining('test: run-tests'),
    );
  });

  it.each(['failure', 'cancelled', 'skipped'])(
    'does not report an upstream %s as success',
    async result => {
      const core = await render({test: {result, outputs: {}}});
      expect(core.setFailed).toHaveBeenCalledWith(
        expect.stringContaining(`job ${result}`),
      );
      expect(core.setOutput).toHaveBeenCalledWith('status', 'failure');
    },
  );

  it('reports build failures and skipped dependent tests', async () => {
    const core = await render({
      build: {
        result: 'failure',
        outputs: {
          'failure-debug': JSON.stringify({
            name: 'template / build (Debug)',
            url: jobUrl,
            steps: ['build-app'],
          }),
        },
      },
      test: {result: 'skipped', outputs: {}},
    });
    expect(core.setFailed).toHaveBeenCalledWith(
      expect.stringContaining('template / build (Debug)'),
    );
    expect(core.setFailed).toHaveBeenCalledWith(
      expect.stringContaining('test: job skipped'),
    );
  });

  it('reports success without failing or warning', async () => {
    const core = await render({
      test: {
        result: 'success',
        outputs: {'failure-debug': '', 'failure-release': ''},
      },
    });
    expect(core.setOutput).toHaveBeenCalledWith('status', 'success');
    expect(core.setFailed).not.toHaveBeenCalled();
    expect(core.warning).not.toHaveBeenCalled();
    expect(core.summary.write).toHaveBeenCalled();
  });

  it('escapes job and step names in the Markdown summary', async () => {
    const core = await render({
      test: {
        result: 'success',
        outputs: {
          failure: JSON.stringify({
            name: '<script> [job]',
            url: jobUrl,
            steps: ['a\nb*'],
          }),
        },
      },
    });
    expect(core.summary.addRaw.mock.calls[0][0]).toContain(
      '\\<script\\> \\[job\\]',
    );
    expect(core.summary.addRaw.mock.calls[0][0]).toContain('a b\\*');
  });
});

describe('final subset attempts', () => {
  it.each([
    ['Debug', 'Release'],
    ['Release', 'Debug'],
  ])(
    'rejects a final %s pass without a prior %s pass',
    async (flavor, other) => {
      const core = createCore();
      await reportJobResult({
        github: createGithub([]),
        context,
        core,
        steps: {},
        flavor,
        flavors: [flavor],
        previousResults: {},
        passed: true,
        failOnError: true,
        jobStatus: 'success',
        attempt: 1,
      });
      expect(core.setFailed).toHaveBeenCalledWith(
        expect.stringContaining(`omitted ${other} without a previous pass`),
      );
      expect(core.setOutput).toHaveBeenCalledWith(
        `${flavor.toLowerCase()}-result`,
        'failed',
      );
    },
  );
  it.each([false, true])(
    'preserves legitimate intermediate/final subset passes (%s)',
    async final => {
      const core = createCore();
      await reportJobResult({
        github: createGithub([]),
        context,
        core,
        steps: {},
        flavor: 'Debug',
        flavors: ['Debug'],
        previousResults: {Release: 'passed'},
        passed: true,
        failOnError: final,
        jobStatus: 'success',
        attempt: 1,
      });
      expect(core.setFailed).not.toHaveBeenCalled();
      expect(core.setOutput).toHaveBeenCalledWith('debug-result', 'passed');
      expect(core.summary.addRaw).toHaveBeenCalledWith(
        expect.stringContaining(
          'Final job status and logs are shown in Actions',
        ),
      );
    },
  );
});

describe('terminal gate diagnostics', () => {
  const name = 'test_e2e_ios_rntester';
  it.each([{}, {status: 'success'}])(
    'reports a final failed job with missing or stale outputs (%s)',
    async outputs => {
      const core = createCore();
      await reportFinalAttemptResults({
        context,
        core,
        needs: {
          [name]: {result: 'failure', outputs},
          [`${name}_retry_1`]: {result: 'skipped'},
          [`${name}_retry_2`]: {result: 'skipped'},
        },
        attempt: 1,
      });
      expect(core.warning).toHaveBeenCalledWith(expect.stringContaining(name));
      expect(core.summary.addRaw).toHaveBeenCalledWith(
        expect.stringContaining('/actions/runs/'),
      );
    },
  );
  it('accepts a recovered retry and ignores earlier failures', async () => {
    const core = createCore();
    await reportFinalAttemptResults({
      context,
      core,
      needs: {
        [name]: {result: 'failure'},
        [`${name}_retry_1`]: {result: 'success', outputs: {status: 'success'}},
        [`${name}_retry_2`]: {result: 'skipped'},
      },
      attempt: 1,
    });
    expect(core.setFailed).not.toHaveBeenCalled();
    expect(core.setOutput).toHaveBeenCalledWith('status', 'success');
  });
  it('ignores unattempted families and unrelated native prerequisites', async () => {
    const core = createCore();
    await reportFinalAttemptResults({
      context,
      core,
      needs: {[name]: {result: 'skipped'}, build_android: {result: 'success'}},
      attempt: 1,
    });
    expect(core.setFailed).not.toHaveBeenCalled();
  });
});

it.each([{}, {status: 'success'}])(
  'warns for a final Fantom loss without failing the reporting job (%s)',
  async outputs => {
    const core = createCore();
    await reportFinalAttemptResults({
      context,
      core,
      attempt: 1,
      needs: {
        run_fantom_tests: {result: 'failure'},
        run_fantom_tests_retry_1: {result: 'failure'},
        run_fantom_tests_retry_2: {result: 'failure', outputs},
      },
    });
    expect(core.warning).toHaveBeenCalledWith(
      expect.stringContaining('run_fantom_tests_retry_2'),
    );
    expect(core.setFailed).not.toHaveBeenCalled();
    expect(core.summary.addRaw).toHaveBeenCalledWith(
      expect.stringContaining('/actions/runs/'),
    );
  },
);

it('ignores Fantom failures recovered by a later retry', async () => {
  const core = createCore();
  await reportFinalAttemptResults({
    context,
    core,
    attempt: 1,
    needs: {
      run_fantom_tests: {result: 'failure'},
      run_fantom_tests_retry_1: {
        result: 'success',
        outputs: {status: 'success'},
      },
      run_fantom_tests_retry_2: {result: 'skipped'},
    },
  });
  expect(core.warning).not.toHaveBeenCalled();
  expect(core.setFailed).not.toHaveBeenCalled();
});

it.each([
  'e2e-ios-rntester.yml',
  'e2e-android-rntester.yml',
  'e2e-android-templateapp.yml',
])(
  'enforces final subset completeness through the reporting script in %s',
  async filename => {
    const fs = require('node:fs');
    const path = require('node:path');
    const YAML = require('yaml');
    const {runInNewContext} = require('node:vm');
    const workflow = YAML.parse(
      fs.readFileSync(
        path.join(__dirname, '../../workflows', filename),
        'utf8',
      ),
    );
    const step = workflow.jobs.test.steps.find(
      item => item.id === 'report-status',
    );
    expect(step.env.FLAVORS).toBe('${{ inputs.flavors }}');
    expect(step.env.PREVIOUS_RESULTS).toBe('${{ inputs.previous-results }}');
    const flavors = filename.includes('-ios-')
      ? ['Debug', 'Release']
      : ['debug', 'release'];
    for (const flavor of flavors) {
      const other = flavors.find(value => value !== flavor);
      for (const previous of [{}, {[other]: 'passed'}]) {
        const core = createCore();
        await runInNewContext(`(async () => {${step.with.script}})()`, {
          require: () => ({reportJobResult}),
          core,
          context,
          github: createGithub([]),
          process: {
            env: {
              FLAVORS: JSON.stringify([flavor]),
              PREVIOUS_RESULTS: JSON.stringify(previous),
              FAIL_ON_ERROR: 'true',
              TEST_FLAVOR: flavor,
              TEST_RESULT: 'passed',
              SHOULD_RUN: 'false',
              TEST_OUTCOME: 'success',
              STEP_RESULTS: '{}',
              JOB_STATUS: 'success',
              GITHUB_RUN_ATTEMPT: '1',
            },
          },
        });
        expect(core.setFailed.mock.calls.length > 0).toBe(
          previous[other] !== 'passed',
        );
        expect(core.setOutput).toHaveBeenCalledWith(
          'status',
          previous[other] === 'passed' ? 'success' : 'failure',
        );
      }
    }
  },
);
