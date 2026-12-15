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
  it('has no reporting jobs in the complete expanded Test All graph', () => {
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

  it('builds the iOS template once and gates E2E on its success', () => {
    expect(
      Object.keys(workflow.jobs).filter(name => /^build_.*_retry_/.test(name)),
    ).toEqual([]);
    expect(workflow.jobs.test_e2e_ios_templateapp.needs).toBe(
      'build_ios_templateapp',
    );
    expect(workflow.jobs.test_e2e_ios_templateapp.if).toBe(
      "needs.build_ios_templateapp.outputs.status == 'success'",
    );
    expect(workflow.jobs.test_e2e_ios_templateapp_retry_1).toBeDefined();
    expect(workflow.jobs.test_e2e_ios_templateapp_retry_2).toBeDefined();
  });

  it.each(['test-all.yml', 'publish-npm.yml'])(
    '%s resolves Hermes independently of Apple prebuilds',
    filename => {
      const definition = YAML.parse(
        fs.readFileSync(
          path.join(__dirname, '../../workflows', filename),
          'utf8',
        ),
      );
      expect(definition.jobs.resolve_hermes_version.needs).not.toContain(
        'prebuild_apple_dependencies',
      );
      expect(definition.jobs.prebuild_react_native_core.needs).toContain(
        'resolve_hermes_version',
      );
      expect(definition.jobs.prebuild_react_native_core.needs).toContain(
        'prebuild_apple_dependencies',
      );
      expect(
        definition.jobs.prebuild_react_native_core.with['hermes-version'],
      ).toBe('${{ needs.resolve_hermes_version.outputs.version }}');
    },
  );

  it('requires Android artifacts and both Apple prebuilds before packaging once', () => {
    expect(workflow.jobs.build_npm_package.needs.slice().sort()).toEqual(
      [
        'build_android',
        'prebuild_apple_dependencies',
        'prebuild_react_native_core',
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

describe('release build gate', () => {
  const script = workflow.jobs.native_builds_gate.steps[0].run;
  const resultVariables = [
    'HERMES_RESULT',
    'ANDROID_RESULT',
    'APPLE_DEPENDENCIES_RESULT',
    'APPLE_CORE_RESULT',
    'PACKAGE_RESULT',
    'IOS_RESULT',
  ];

  function gate(overrides = {}) {
    return spawnSync('/bin/bash', ['-e', '-c', script], {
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
});
