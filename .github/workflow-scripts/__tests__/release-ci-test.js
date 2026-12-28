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

const workflow = YAML.parse(
  fs.readFileSync(path.join(__dirname, '../../workflows/test-all.yml'), 'utf8'),
);

function reportJobs(filename, prefix = '') {
  const definition = YAML.parse(
    fs.readFileSync(path.join(__dirname, '../../workflows', filename), 'utf8'),
  );
  return Object.entries(definition.jobs).flatMap(([name, job]) => {
    const fullName = `${prefix}${name}`;
    if (name === 'report') {
      return [fullName];
    }
    if (job.uses?.startsWith('./.github/workflows/')) {
      return reportJobs(path.basename(job.uses), `${fullName}/`);
    }
    return [];
  });
}

describe('complete native release inputs', () => {
  it('has no per-suite reporting jobs in the expanded Test All graph', () => {
    expect(reportJobs('test-all.yml')).toEqual([]);
  });

  it.each(['android', 'ios'])(
    'builds both native platforms for an isolated %s change',
    platform => {
      const needs = {
        check_code_changes: {
          result: 'success',
          outputs: {
            any_code_change: 'true',
            should_test_android: String(platform === 'android'),
            should_test_ios: String(platform === 'ios'),
          },
        },
      };
      for (const job of [
        'build_android',
        'prebuild_apple_dependencies',
        'resolve_hermes_version',
      ]) {
        expect(runInNewContext(workflow.jobs[job].if, {needs})).toBe(true);
      }
    },
  );

  it('requires Android artifacts and both Apple prebuilds before packaging once', () => {
    expect(workflow.jobs.build_npm_package.needs.slice().sort()).toEqual(
      [
        'build_android',
        'prebuild_apple_dependencies',
        'prebuild_react_native_core',
        'resolve_hermes_version',
      ].sort(),
    );
    const packageJobs = Object.entries(workflow.jobs).filter(([, job]) =>
      job.steps?.some(
        step => step.uses === './.github/actions/build-npm-package',
      ),
    );
    expect(packageJobs.map(([name]) => name)).toEqual(['build_npm_package']);
    expect(workflow.jobs.prebuild_react_native_core.needs).toEqual([
      'prebuild_apple_dependencies',
      'resolve_hermes_version',
    ]);
  });
});

const fantomAttempts = {
  FANTOM: 'run_fantom_tests',
  FANTOM_RETRY_1: 'run_fantom_tests_retry_1',
  FANTOM_RETRY_2: 'run_fantom_tests_retry_2',
};

describe('native builds gate', () => {
  const gateJob = workflow.jobs.native_builds_gate;
  const [releaseStep, fantomStep] = gateJob.steps;
  const resultVariables = [
    'HERMES_RESULT',
    'ANDROID_RESULT',
    'APPLE_DEPENDENCIES_RESULT',
    'APPLE_CORE_RESULT',
    'PACKAGE_RESULT',
    'IOS_RESULT',
  ];

  it('waits for release prerequisites and Fantom but not E2E', () => {
    const jobs = {
      CODE_CHANGES_RESULT: 'check_code_changes',
      HERMES_RESULT: 'resolve_hermes_version',
      ANDROID_RESULT: 'build_android',
      APPLE_DEPENDENCIES_RESULT: 'prebuild_apple_dependencies',
      APPLE_CORE_RESULT: 'prebuild_react_native_core',
      PACKAGE_RESULT: 'build_npm_package',
      IOS_RESULT: 'test_ios_rntester',
    };
    expect([...gateJob.needs].sort()).toEqual(
      [...Object.values(jobs), ...Object.values(fantomAttempts)].sort(),
    );
    for (const [variable, job] of Object.entries(jobs)) {
      expect(releaseStep.env[variable]).toBe(`\${{ needs.${job}.result }}`);
    }
    expect(releaseStep.env.ANY_CODE_CHANGE).toBe(
      '${{ needs.check_code_changes.outputs.any_code_change }}',
    );
    expect(fantomStep.env.SHOULD_TEST_FANTOM).toBe(
      '${{ needs.check_code_changes.outputs.should_test_fantom }}',
    );
    for (const [variable, job] of Object.entries(fantomAttempts)) {
      expect(fantomStep.env[`${variable}_RESULT`]).toBe(
        `\${{ needs.${job}.result }}`,
      );
      expect(fantomStep.env[`${variable}_STATUS`]).toBe(
        `\${{ needs.${job}.outputs.status }}`,
      );
    }
  });

  function gate(overrides = {}) {
    return spawnSync('/bin/bash', ['-e', '-c', releaseStep.run], {
      encoding: 'utf8',
      env: {
        ...process.env,
        CODE_CHANGES_RESULT: 'success',
        ANY_CODE_CHANGE: 'true',
        ...Object.fromEntries(resultVariables.map(name => [name, 'success'])),
        ...overrides,
      },
    });
  }

  it('passes only after all release inputs succeed', () => {
    expect(gate().status).toBe(0);
  });

  it.each(
    resultVariables.flatMap(name =>
      ['failure', 'cancelled', 'skipped'].map(result => [name, result]),
    ),
  )('rejects %s=%s for a code PR', (name, result) => {
    const actual = gate({[name]: result});
    expect(actual.status).toBe(1);
    expect(actual.stdout).toContain(`required but finished with ${result}`);
  });

  it('allows a documentation-only PR with no native builds', () => {
    expect(
      gate({
        ANY_CODE_CHANGE: 'false',
        ...Object.fromEntries(resultVariables.map(name => [name, 'skipped'])),
      }).status,
    ).toBe(0);
  });

  it.each(['failure', 'cancelled', 'skipped'])(
    'rejects a %s change-detection job',
    result => {
      expect(gate({CODE_CHANGES_RESULT: result}).status).toBe(1);
    },
  );

  function fantomGate(attempts, required = 'true') {
    const env = {SHOULD_TEST_FANTOM: required};
    Object.keys(fantomAttempts).forEach((key, index) => {
      const [result, status] = attempts[index] ?? ['skipped', ''];
      env[`${key}_RESULT`] = result;
      env[`${key}_STATUS`] = status;
    });
    return spawnSync('/bin/bash', ['-e', '-c', fantomStep.run], {
      encoding: 'utf8',
      env: {...process.env, ...env},
    });
  }

  it('allows Fantom to be intentionally skipped by the path filter', () => {
    expect(fantomGate([], 'false').status).toBe(0);
  });

  it('rejects a missing Fantom path-filter result', () => {
    expect(fantomGate([], '').status).toBe(1);
  });

  it('rejects missing attempts when Fantom is required', () => {
    expect(fantomGate([]).stdout).toContain('Fantom was required');
    expect(fantomGate([]).status).toBe(1);
  });

  it.each([0, 1, 2])('accepts a pass on Fantom attempt %i', retry => {
    const attempts = Array.from({length: retry}, () => ['success', 'failure']);
    expect(fantomGate([...attempts, ['success', 'success']]).status).toBe(0);
  });

  it.each([
    ['failure', 'failure'],
    ['success', 'failure'],
    ['success', ''],
    ['failure', 'success'],
    ['cancelled', 'success'],
  ])('rejects final Fantom job %s with test status %s', (result, status) => {
    const final = fantomGate([
      ['success', 'failure'],
      ['failure', 'failure'],
      [result, status],
    ]);
    expect(final.status).toBe(1);
    expect(final.stdout).toContain('Fantom did not pass');
  });
});

describe('CI credential isolation', () => {
  it('passes no repository secrets to Test All jobs or reusable workflows', () => {
    expect(
      fs.readFileSync(
        path.join(__dirname, '../../workflows/test-all.yml'),
        'utf8',
      ),
    ).not.toMatch(/secrets[.:]/);
    for (const job of Object.values(workflow.jobs))
      expect(job.secrets).toBeUndefined();
  });
  it('pins every Test All Android container to immutable content', () => {
    for (const job of Object.values(workflow.jobs)) {
      if (job.container)
        expect(job.container.image).toMatch(
          /^reactnativecommunity\/react-native-android@sha256:[a-f0-9]{64}$/,
        );
    }
  });
  it('exposes only Apple signing secrets in the production prebuild calls', () => {
    const publish = YAML.parse(
      fs.readFileSync(
        path.join(__dirname, '../../workflows/publish-npm.yml'),
        'utf8',
      ),
    );
    for (const name of [
      'prebuild_apple_dependencies',
      'prebuild_react_native_core',
    ]) {
      expect(Object.keys(publish.jobs[name].secrets).sort()).toEqual([
        'REACT_ORG_CODE_SIGNING_P12_CERT',
        'REACT_ORG_CODE_SIGNING_P12_CERT_PWD',
      ]);
    }
    for (const job of Object.values(publish.jobs)) {
      if (job.container)
        expect(job.container.image).toMatch(/@sha256:[a-f0-9]{64}$/);
    }
  });
});

it('uses the producer image in every reusable Android container', () => {
  const expected = workflow.jobs.build_android.container.image;
  function visit(definition) {
    for (const job of Object.values(definition.jobs)) {
      if (job.container) expect(job.container.image).toBe(expected);
      if (job.uses?.startsWith('./.github/workflows/')) {
        visit(
          YAML.parse(
            fs.readFileSync(
              path.join(__dirname, '../../workflows', path.basename(job.uses)),
              'utf8',
            ),
          ),
        );
      }
    }
  }
  visit(workflow);
});

it.each(['prebuild-ios-dependencies.yml', 'prebuild-ios-core.yml'])(
  'isolates unsigned CI archives from signing runs in %s',
  filename => {
    const definition = YAML.parse(
      fs.readFileSync(
        path.join(__dirname, '../../workflows', filename),
        'utf8',
      ),
    );
    const steps = Object.values(definition.jobs).find(job =>
      job.steps?.some(step =>
        step.with?.key?.includes('-unsigned-xcframework-'),
      ),
    ).steps;
    const restore = steps.find(step =>
      step.uses?.startsWith('actions/cache/restore@'),
    );
    expect(restore.with.key).toContain('-unsigned-xcframework-');
    expect(restore.if).toContain("env.REACT_ORG_CODE_SIGNING_P12_CERT == ''");
    const save = steps.find(step =>
      step.uses?.startsWith('actions/cache/save@'),
    );
    expect(save.if).toContain("env.REACT_ORG_CODE_SIGNING_P12_CERT == ''");
    expect(steps.find(step => step.name === 'Setup Keychain').if).toContain(
      'cache-hit',
    );
  },
);

describe('advisory native test reporting', () => {
  const reportJob = workflow.jobs.report_native_test_results;

  it('reports all attempts without making E2E a gate dependency', () => {
    const e2eFamilies = [
      'test_e2e_ios_rntester',
      'test_e2e_ios_templateapp',
      'test_e2e_android_rntester',
      'test_e2e_android_templateapp',
    ];
    const advisoryJobs = [
      'build_ios_templateapp',
      ...e2eFamilies.flatMap(name => [
        name,
        `${name}_retry_1`,
        `${name}_retry_2`,
      ]),
    ];
    expect([...reportJob.needs].sort()).toEqual(
      [...Object.values(fantomAttempts), ...advisoryJobs].sort(),
    );

    const gateDependencies = new Set();
    function collectNeeds(name) {
      for (const dependency of [workflow.jobs[name].needs ?? []].flat()) {
        if (!gateDependencies.has(dependency)) {
          gateDependencies.add(dependency);
          collectNeeds(dependency);
        }
      }
    }
    collectNeeds('native_builds_gate');
    for (const name of ['report_native_test_results', ...advisoryJobs]) {
      expect(gateDependencies.has(name)).toBe(false);
    }
  });

  it('can report after failed dependencies unless the workflow was cancelled', () => {
    const source = reportJob.if.slice(3, -2);
    const github = {repository: 'react/react-native'};
    expect(runInNewContext(source, {github, cancelled: () => false})).toBe(
      true,
    );
    expect(runInNewContext(source, {github, cancelled: () => true})).toBe(
      false,
    );
  });

  it.each(['success', 'failure', 'skipped', 'cancelled'])(
    'keeps terminal diagnostics best effort after checkout %s',
    outcome => {
      const checkout = reportJob.steps.find(
        step => step.id === 'diagnostics-checkout',
      );
      const report = reportJob.steps.find(
        step => step.name === 'Report final test attempts',
      );
      expect(checkout['continue-on-error']).toBe(true);
      expect(report['continue-on-error']).toBe(true);
      expect(report.env.FINAL_ATTEMPTS).toBe('${{ toJSON(needs) }}');
      const source = report.if
        .slice(3, -2)
        .replace('steps.diagnostics-checkout', 'steps.checkout');
      expect(
        runInNewContext(source, {
          cancelled: () => false,
          steps: {checkout: {outcome}},
        }),
      ).toBe(outcome === 'success');
      expect(
        runInNewContext(source, {
          cancelled: () => true,
          steps: {checkout: {outcome}},
        }),
      ).toBe(false);
    },
  );
});
