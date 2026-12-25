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
const os = require('node:os');
const path = require('node:path');
const YAML = require('yaml');

const scriptName = 'build-android-with-lint-retry.sh';
const action = YAML.parse(
  fs.readFileSync(
    path.join(__dirname, '../../actions/build-android/action.yml'),
    'utf8',
  ),
);
const buildStep = action.runs.steps.find(step =>
  step.name.startsWith('Build and publish'),
);

// The signature reported by nightly run 50785793294. This is an analyzer crash,
// not a reported lint violation.
const lintCrash = `Execution failed for task ':packages:react-native:ReactAndroid:lintVitalAnalyzeRelease'.
Unexpected failure during lint analysis of BatchedAnimatedPropsMountItem.kt
Error while resolving org.jetbrains.kotlin.analysis.low.level.api.fir.api.targets.LLFirPartialBodyResolveTarget to BODY_RESOLVE
`;

function runAction(outcomes, releaseType = 'nightly') {
  const dir = fs.mkdtempSync(path.join(os.tmpdir(), 'rn-android-lint-retry-'));
  const scripts = path.join(dir, '.github/workflow-scripts');
  fs.mkdirSync(scripts, {recursive: true});
  fs.copyFileSync(
    path.join(__dirname, '..', scriptName),
    path.join(scripts, scriptName),
  );
  fs.writeFileSync(path.join(dir, 'outcomes.json'), JSON.stringify(outcomes));
  fs.writeFileSync(path.join(dir, 'calls.json'), '[]');
  fs.writeFileSync(
    path.join(dir, 'gradlew'),
    `#!/usr/bin/env node
const fs = require('node:fs');
const calls = JSON.parse(fs.readFileSync('calls.json', 'utf8'));
const outcomes = JSON.parse(fs.readFileSync('outcomes.json', 'utf8'));
const outcome = outcomes[calls.length] || {status: 0};
calls.push({args: process.argv.slice(2), hermes: process.env['ORG_GRADLE_PROJECT_react.internal.useHermesNightly'], stacktrace: process.env.LINT_PRINT_STACKTRACE});
fs.writeFileSync('calls.json', JSON.stringify(calls));
process.stdout.write(outcome.log || 'BUILD SUCCESSFUL\\n');
process.exit(outcome.status);
`,
    {mode: 0o755},
  );

  try {
    const result = spawnSync(
      'bash',
      [
        '-e',
        '-o',
        'pipefail',
        '-c',
        buildStep.run.replaceAll('${{ inputs.release-type }}', releaseType),
      ],
      {
        cwd: dir,
        encoding: 'utf8',
        env: {
          ...process.env,
          CCACHE_DISABLE: releaseType === 'release' ? '1' : '',
        },
      },
    );
    return {
      ...result,
      calls: JSON.parse(fs.readFileSync(path.join(dir, 'calls.json'), 'utf8')),
    };
  } finally {
    fs.rmSync(dir, {recursive: true, force: true});
  }
}

describe('Android build lint recovery', () => {
  it.each([
    ['dry-run', ['publishAllToMavenTempLocal']],
    ['nightly', ['publishAllToMavenTempLocal', 'publishAndroidToSonatype']],
    [
      'release',
      [
        'publishAllToMavenTempLocal',
        'publishAndroidToSonatype',
        'closeSonatypeStagingRepository',
      ],
    ],
  ])(
    'builds successfully before publishing %s artifacts',
    (releaseType, publishTasks) => {
      const result = runAction([], releaseType);
      expect(result.status).toBe(0);
      expect(result.calls).toHaveLength(2);
      const initArgs =
        releaseType === 'dry-run'
          ? ['--init-script', result.calls[0].args[1]]
          : [];
      expect(result.calls[0].args).toEqual([
        ...initArgs,
        'build',
        '-PenableWarningsAsErrors=true',
      ]);
      expect(result.calls[1].args).toEqual([
        ...initArgs,
        ...publishTasks,
        '-PenableWarningsAsErrors=true',
      ]);
      expect(result.calls[0].stacktrace).toBe('true');
      if (releaseType === 'dry-run') {
        expect(initArgs[1]).toMatch(
          /\/\.github\/workflow-scripts\/legacy-jni-packaging\.gradle$/,
        );
      }
      if (releaseType !== 'release') {
        expect(result.calls.map(call => call.hermes)).toEqual(['true', 'true']);
      }
    },
  );

  it('recovers from the recorded FIR crash without repeating publication', () => {
    const result = runAction([{status: 1, log: lintCrash}, {status: 0}]);
    expect(result.status).toBe(0);
    expect(result.calls.map(call => call.args)).toEqual([
      ['build', '-PenableWarningsAsErrors=true'],
      [
        '--no-daemon',
        '--no-parallel',
        '--max-workers=1',
        '--no-build-cache',
        'build',
        '-PenableWarningsAsErrors=true',
      ],
      [
        'publishAllToMavenTempLocal',
        'publishAndroidToSonatype',
        '-PenableWarningsAsErrors=true',
      ],
    ]);
    expect(result.calls.slice(0, 2).map(call => call.stacktrace)).toEqual([
      'true',
      'true',
    ]);
    expect(result.stdout).toContain('::warning::Kotlin FIR crashed');
  });

  it.each([
    [
      'compiler error',
      'Execution failed for task compileReleaseKotlin.\nUnresolved reference: missing',
    ],
    [
      'lint violation',
      "Execution failed for task ':packages:react-native:ReactAndroid:lintVitalAnalyzeRelease'.\nLint found fatal errors while assembling a release target.",
    ],
    [
      'another lint crash',
      "Execution failed for task ':packages:react-native:ReactAndroid:lintVitalAnalyzeRelease'.\nUnexpected failure during lint analysis\nNullPointerException",
    ],
    [
      'another task',
      lintCrash.replace('lintVitalAnalyzeRelease', 'compileReleaseKotlin'),
    ],
  ])('fails without retrying or publishing after a %s', (_name, log) => {
    const result = runAction([{status: 17, log}]);
    expect(result.status).toBe(17);
    expect(result.calls).toHaveLength(1);
    expect(result.stdout).not.toContain('::warning::');
  });

  it('stops after one retry and propagates its failure', () => {
    const result = runAction([
      {status: 1, log: lintCrash},
      {status: 23, log: lintCrash},
    ]);
    expect(result.status).toBe(23);
    expect(result.calls).toHaveLength(2);
  });

  it('preserves the dry-run init script and Hermes setting during recovery', () => {
    const result = runAction([{status: 1, log: lintCrash}], 'dry-run');
    expect(result.status).toBe(0);
    expect(result.calls).toHaveLength(3);
    expect(result.calls[1].args.slice(4)).toEqual(result.calls[0].args);
    expect(result.calls.map(call => call.hermes)).toEqual([
      'true',
      'true',
      'true',
    ]);
  });

  it('propagates publication failures without retrying uploads', () => {
    const result = runAction([{status: 0}, {status: 19, log: lintCrash}]);
    expect(result.status).toBe(19);
    expect(result.calls).toHaveLength(2);
  });
});
