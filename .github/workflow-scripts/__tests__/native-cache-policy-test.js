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
    true,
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
            github: {ref, event_name: event},
            inputs: {'version-type': ''},
            steps: restore,
            endsWith: (value, suffix) => value.endsWith(suffix),
            startsWith: (value, prefix) => value.startsWith(prefix),
          }),
      ).toBe(expected);
    });
  },
);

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
          github: {ref: 'refs/heads/main', event_name: 'push'},
          inputs: {'version-type': 'nightly'},
          steps: restore,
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
        github: {ref, event_name: event},
        inputs: {'cache-read-only': input},
        endsWith: (value, suffix) => value.endsWith(suffix),
        startsWith: (value, prefix) => value.startsWith(prefix),
      }),
    ).toBe(
      !ref.startsWith('refs/heads/') ||
        (ref !== 'refs/heads/main' && !ref.endsWith('-stable')) ||
        event === 'pull_request_target' ||
        input === 'true',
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
        endsWith: (value, suffix) => value.endsWith(suffix),
      }),
    ).toBe(prebuilt);
  });
});
