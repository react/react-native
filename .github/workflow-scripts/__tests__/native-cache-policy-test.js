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

function read(filename) {
  return YAML.parse(
    fs.readFileSync(path.join(__dirname, '../..', filename), 'utf8'),
  );
}

function evaluate(value, context) {
  return runInNewContext(
    value
      .match(/\$\{\{([\s\S]*)\}\}/)[1]
      .replace(/\.([a-z]+(?:-[a-z]+)+)/g, '["$1"]'),
    context,
  );
}

const definitions = [
  [
    'actions/build-android/action.yml',
    read('actions/build-android/action.yml'),
  ],
  [
    'actions/build-fantom-runner/action.yml',
    read('actions/build-fantom-runner/action.yml'),
  ],
  ['workflows/prebuild-ios-core.yml', read('workflows/prebuild-ios-core.yml')],
  [
    'workflows/prebuild-ios-dependencies.yml',
    read('workflows/prebuild-ios-dependencies.yml'),
  ],
];
const writers = definitions.flatMap(([filename, definition]) => {
  const jobs = definition.jobs || {action: definition.runs};
  return Object.entries(jobs).flatMap(([job, jobDefinition]) =>
    jobDefinition.steps
      .filter(step => step.uses?.startsWith('actions/cache/save@'))
      .map(step => [
        `${filename}/${job}/${step.name}`,
        step,
        jobDefinition.steps,
      ]),
  );
});

const scenarios = [
  ['main push', 'push', 'refs/heads/main', 'success', false, true],
  [
    'main dispatch',
    'workflow_dispatch',
    'refs/heads/main',
    'success',
    false,
    false,
  ],
  ['main schedule', 'schedule', 'refs/heads/main', 'success', false, true],
  ['main exact hit', 'push', 'refs/heads/main', 'success', true, false],
  ['failed main build', 'push', 'refs/heads/main', 'failure', false, false],
  [
    'cancelled main build',
    'push',
    'refs/heads/main',
    'cancelled',
    false,
    false,
  ],
  [
    'pull request',
    'pull_request',
    'refs/pull/123/merge',
    'success',
    false,
    false,
  ],
  [
    'stable exact hit',
    'push',
    'refs/heads/0.89-stable',
    'success',
    true,
    false,
  ],
  [
    'pull request target',
    'pull_request_target',
    'refs/heads/main',
    'success',
    false,
    false,
  ],
  ['stable branch', 'push', 'refs/heads/0.89-stable', 'success', false, true],
  [
    'stable pull request target',
    'pull_request_target',
    'refs/heads/0.89-stable',
    'success',
    false,
    false,
  ],
  [
    'stable feature branch',
    'push',
    'refs/heads/0.89-stable-feature',
    'success',
    false,
    false,
  ],
  [
    'stable tag dispatch',
    'workflow_dispatch',
    'refs/tags/example-stable',
    'success',
    false,
    false,
  ],
  [
    'main tag dispatch',
    'workflow_dispatch',
    'refs/tags/main',
    'success',
    false,
    false,
  ],
  ['workflow run', 'workflow_run', 'refs/heads/main', 'success', false, false],
  [
    'issue comment',
    'issue_comment',
    'refs/heads/main',
    'success',
    false,
    false,
  ],
  [
    'nested stable',
    'push',
    'refs/heads/user/fix-stable',
    'success',
    false,
    false,
  ],
  [
    'nested numbered stable',
    'push',
    'refs/heads/0.89/fix-stable',
    'success',
    false,
    false,
  ],
  ['stable tag push', 'push', 'refs/tags/0.89-stable', 'success', false, false],
  ['feature branch', 'push', 'refs/heads/feature', 'success', false, false],
];

describe.each(writers)(
  '%s main/stable cache writes',
  (_name, writer, steps) => {
    it.each(scenarios)('%s', (_scenario, event, ref, status, hit, expected) => {
      const restore = Object.fromEntries(
        steps
          .filter(step => step.id)
          .map(step => [step.id, {outputs: {'cache-hit': String(hit)}}]),
      );
      expect(
        // GitHub implicitly applies success() to step conditions without a status function.
        status === 'success' &&
          evaluate(writer.if, {
            github: {
              ref,
              ref_name: ref.replace(/^refs\/heads\//, ''),
              event_name: event,
            },
            inputs: {
              'version-type': '',
              'allow-cache': true,
              'release-type': 'dry-run',
            },
            env: {REACT_ORG_CODE_SIGNING_P12_CERT: ''},
            steps: restore,
            contains: (value, part) => value.includes(part),
            endsWith: (value, suffix) => value.endsWith(suffix),
            startsWith: (value, prefix) => value.startsWith(prefix),
          }),
      ).toBe(expected);
    });
  },
);

describe('release and signing cache isolation', () => {
  const appleJobs = definitions
    .filter(([filename]) => filename.includes('prebuild-ios'))
    .flatMap(([filename, definition]) =>
      Object.entries(definition.jobs).map(([name, job]) => [
        `${filename}/${name}`,
        job,
      ]),
    );
  it.each(appleJobs)(
    '%s bypasses every cache when release publishing disables it',
    (_name, job) => {
      for (const step of job.steps.filter(item =>
        item.uses?.startsWith('actions/cache/'),
      )) {
        expect(
          evaluate(step.if, {
            inputs: {'allow-cache': false, 'version-type': ''},
          }),
        ).toBe(false);
      }
    },
  );
  it.each(appleJobs.filter(([name]) => name.includes('xcframework')))(
    '%s never restores or saves binaries when signing',
    (_name, job) => {
      for (const step of job.steps.filter(item =>
        item.uses?.startsWith('actions/cache/'),
      )) {
        const steps = Object.fromEntries(
          job.steps
            .filter(item => item.id)
            .map(item => [item.id, {outputs: {'cache-hit': 'false'}}]),
        );
        expect(
          evaluate(step.if, {
            inputs: {'allow-cache': true, 'version-type': ''},
            env: {
              REACT_ORG_CODE_SIGNING_P12_CERT: 'current-signing-certificate',
            },
            github: {
              ref: 'refs/heads/main',
              ref_name: 'main',
              event_name: 'push',
            },
            steps,
            contains: (value, part) => value.includes(part),
            endsWith: (value, suffix) => value.endsWith(suffix),
            startsWith: (value, prefix) => value.startsWith(prefix),
          }),
        ).toBe(false);
      }
    },
  );
  it('disables both Apple caches for production publication', () => {
    const jobs = read('workflows/publish-npm.yml').jobs;
    for (const name of [
      'prebuild_apple_dependencies',
      'prebuild_react_native_core',
    ]) {
      expect(
        evaluate(jobs[name].with['allow-cache'], {
          needs: {determine_mode: {outputs: {mode: 'release'}}},
        }),
      ).toBe(false);
    }
  });
  it('disables Android ccache and Gradle cache for production builds', () => {
    const steps = read('actions/build-android/action.yml').runs.steps;
    expect(steps.find(step => step.id === 'restore-android-ccache').if).toBe(
      "inputs.release-type != 'release'",
    );
    expect(
      evaluate(
        steps.find(step => step.name === 'Setup gradle').with['cache-disabled'],
        {inputs: {'release-type': 'release'}},
      ),
    ).toBe(true);
    expect(
      evaluate(
        steps.find(step => step.env?.CCACHE_DISABLE).env.CCACHE_DISABLE,
        {inputs: {'release-type': 'release'}},
      ),
    ).toBe('1');
  });
});

describe('native cache policy', () => {
  const android = read('actions/build-android/action.yml');

  it('keys Android snapshots by pristine native inputs rather than commits', () => {
    const restore = android.runs.steps.findIndex(
      step => step.id === 'restore-android-ccache',
    );
    const stamp = android.runs.steps.findIndex(
      step => step.name === 'Set React Native Version',
    );
    expect(restore).toBeLessThan(stamp);
    expect(android.runs.steps[restore].with.key).not.toMatch(
      /github\.(sha|ref|job)/,
    );
  });

  it.each(['build-rn-slice', 'compose-xcframework'])(
    'does not save version-specific %s artifacts',
    job => {
      const steps = read('workflows/prebuild-ios-core.yml').jobs[job].steps;
      const writer = steps.find(step =>
        step.uses?.startsWith('actions/cache/save@'),
      );
      const restore = Object.fromEntries(
        steps
          .filter(step => step.id)
          .map(step => [step.id, {outputs: {'cache-hit': 'false'}}]),
      );
      expect(
        evaluate(writer.if, {
          github: {
            ref: 'refs/heads/main',
            ref_name: 'main',
            event_name: 'push',
          },
          inputs: {'version-type': 'nightly', 'allow-cache': true},
          env: {REACT_ORG_CODE_SIGNING_P12_CERT: ''},
          steps: restore,
          contains: (value, part) => value.includes(part),
          endsWith: (value, suffix) => value.endsWith(suffix),
          startsWith: (value, prefix) => value.startsWith(prefix),
        }),
      ).toBe(false);
    },
  );

  it.each(
    scenarios.flatMap(([name, event, ref]) =>
      ['true', 'false'].map(input => [name, event, ref, input]),
    ),
  )('Gradle %s (%s %s), read-only input=%s', (_name, event, ref, input) => {
    const expression = read('actions/setup-gradle/action.yml').runs.steps[0]
      .with['cache-read-only'];
    expect(
      evaluate(expression, {
        github: {
          ref,
          ref_name: ref.replace(/^refs\/heads\//, ''),
          event_name: event,
        },
        inputs: {'cache-read-only': input},
        contains: (value, part) => value.includes(part),
        endsWith: (value, suffix) => value.endsWith(suffix),
        startsWith: (value, prefix) => value.startsWith(prefix),
      }),
    ).toBe(
      !(
        ['push', 'schedule'].includes(event) &&
        (ref === 'refs/heads/main' ||
          (ref.startsWith('refs/heads/0.') &&
            ref.endsWith('-stable') &&
            !ref.slice('refs/heads/'.length).includes('/')))
      ) || input === 'true',
    );
  });
});

// The release-inputs PR removes this legacy caller; its replacement resolves
// the package pin directly. Keep these cases for this independent cache PR.
const describeLegacyCaller = fs.existsSync(
  path.join(__dirname, '../../workflows/test-ios.yml'),
)
  ? describe
  : describe.skip;
describeLegacyCaller('stable-targeted Apple cache reuse', () => {
  it.each([
    ['0.89-stable', '123/merge', false],
    ['main', '123/merge', true],
    ['', '0.89-stable', false],
    ['', 'main', true],
  ])('selects Hermes for base=%s ref=%s', (base, ref, prebuilt) => {
    const expression = read('workflows/test-ios.yml').jobs.prebuild_core.with[
      'use-hermes-prebuilt'
    ];
    expect(
      evaluate(expression, {
        github: {base_ref: base, ref_name: ref},
        contains: (value, part) => value.includes(part),
        endsWith: (value, suffix) => value.endsWith(suffix),
      }),
    ).toBe(prebuilt);
  });
});

it.each(['dry-run', 'nightly', 'release'])(
  'uses the correct cache mode during %s compilation and publication',
  releaseType => {
    const build = read('actions/build-android/action.yml').runs.steps.find(
      step => step.env?.CCACHE_DISABLE,
    );
    const disable = evaluate(build.env.CCACHE_DISABLE, {
      inputs: {'release-type': releaseType},
    });
    const result = spawnSync(
      '/bin/bash',
      [
        '-e',
        '-c',
        build.run.split('GRADLE_ARGS=()')[0] +
          '\nprintf "%s" "${CCACHE_DISABLE-unset}"',
      ],
      {
        encoding: 'utf8',
        env: {...process.env, CCACHE_DISABLE: disable},
      },
    );
    expect(result.status).toBe(0);
    expect(result.stdout).toBe(releaseType === 'release' ? '1' : 'unset');
    const setup = read('actions/build-npm-package/action.yml').runs.steps.find(
      step => step.uses === './.github/actions/setup-gradle',
    );
    expect(
      evaluate(setup.with['cache-disabled'], {
        inputs: {'release-type': releaseType},
      }),
    ).toBe(releaseType === 'release');
  },
);

describeLegacyCaller('unsigned CI prebuilds', () => {
  it.each(['prebuild_dependencies', 'prebuild_core'])(
    'withholds signing secrets from %s',
    name => {
      expect(read('workflows/test-ios.yml').jobs[name].secrets).toBeUndefined();
    },
  );
});
