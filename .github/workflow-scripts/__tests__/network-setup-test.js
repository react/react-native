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
const {runInNewContext} = require('node:vm');
const YAML = require('yaml');

const actions = path.join(__dirname, '../../actions');

describe('network setup retries', () => {
  let directory;
  let bin;

  beforeEach(() => {
    directory = fs.mkdtempSync(path.join(os.tmpdir(), 'rn-network-setup-'));
    bin = path.join(directory, 'bin');
    fs.mkdirSync(bin);
    executable('sleep', 'echo "$1" >> "$CI_TEST_DELAYS"');
  });

  afterEach(() => {
    fs.rmSync(directory, {recursive: true, force: true});
  });

  function executable(name, script) {
    fs.writeFileSync(path.join(bin, name), `#!/bin/bash\n${script}\n`, {
      mode: 0o755,
    });
  }

  function networkCommand(name) {
    executable(
      name,
      `
      attempt=0
      if [[ -f "$CI_TEST_COUNT" ]]; then attempt=$(cat "$CI_TEST_COUNT"); fi
      attempt=$((attempt + 1))
      echo "$attempt" > "$CI_TEST_COUNT"
      echo "$RN_CORE_TARBALL_PATH $*" >> "$CI_TEST_ARGS"
      if [[ "$attempt" -le "$CI_TEST_FAILURES" ]]; then exit 73; fi
      if [[ -n "$CI_TEST_RESPONSE" ]]; then echo "$CI_TEST_RESPONSE"; fi
    `,
    );
  }

  function runBash(args, failures, extraEnv = {}) {
    return spawnSync('/bin/bash', args, {
      cwd: directory,
      encoding: 'utf8',
      env: {
        ...process.env,
        PATH: `${bin}${path.delimiter}${process.env.PATH}`,
        GITHUB_OUTPUT: path.join(directory, 'output'),
        CI_TEST_COUNT: path.join(directory, 'count'),
        CI_TEST_ARGS: path.join(directory, 'args'),
        CI_TEST_DELAYS: path.join(directory, 'delays'),
        CI_TEST_FAILURES: String(failures),
        CI_TEST_RESPONSE: '',
        ...extraEnv,
      },
    });
  }

  function run(action, failures = 0) {
    const actionPath = path.join(actions, action);
    const definition = YAML.parse(
      fs.readFileSync(path.join(actionPath, 'action.yml'), 'utf8'),
    );
    const script = definition.runs.steps.find(step => step.run).run;
    return runBash(
      [
        '-eo',
        'pipefail',
        '-c',
        script.replaceAll(
          '/tmp/spm-artifacts',
          path.join(directory, 'artifacts'),
        ),
      ],
      failures,
      {GITHUB_ACTION_PATH: actionPath},
    );
  }

  it('retries a transient failure in the Yarn install step', () => {
    networkCommand('yarn');
    expect(run('yarn-install', 1).status).toBe(0);
    expect(fs.readFileSync(path.join(directory, 'count'), 'utf8')).toBe('2\n');
    expect(fs.readFileSync(path.join(directory, 'args'), 'utf8')).toContain(
      'install --non-interactive --frozen-lockfile',
    );
  });

  it('stages both SwiftPM configurations without retrying the downloader', () => {
    networkCommand('npx');
    expect(run('setup-spm-artifacts').status).toBe(0);
    expect(Number(fs.readFileSync(path.join(directory, 'count'), 'utf8'))).toBe(
      2,
    );
    const args = fs
      .readFileSync(path.join(directory, 'args'), 'utf8')
      .trim()
      .split('\n');
    expect(args[0]).toContain('ReactCoreRelease.xcframework.tar.gz');
    expect(args[1]).toContain('ReactCoreDebug.xcframework.tar.gz');
  });

  it.each([0, 1, 2, 3])('retries a command that fails %s times', failures => {
    networkCommand('download-fixture');
    const result = runBash(
      [path.join(__dirname, '../retry-command.sh'), 'download-fixture'],
      failures,
    );
    expect(result.status).toBe(failures < 3 ? 0 : 73);
    expect(fs.readFileSync(path.join(directory, 'count'), 'utf8').trim()).toBe(
      String(Math.min(failures + 1, 3)),
    );
    const delays = path.join(directory, 'delays');
    if (failures === 0) {
      expect(fs.existsSync(delays)).toBe(false);
    } else {
      expect(fs.readFileSync(delays, 'utf8')).toBe(
        failures === 1 ? '10\n' : '10\n20\n',
      );
    }
  });

  it('propagates a downloader failure without repeating its retry budget', () => {
    networkCommand('npx');
    expect(run('setup-spm-artifacts', 3).status).toBe(73);
    expect(Number(fs.readFileSync(path.join(directory, 'count'), 'utf8'))).toBe(
      1,
    );
  });
});

it('uses the same compiler for the Fantom runner and ReactCommon C++ tests', () => {
  const readYaml = file =>
    YAML.parse(fs.readFileSync(path.join(__dirname, file), 'utf8'));
  const fantom = readYaml('../../actions/build-fantom-runner/action.yml');
  const workflow = readYaml('../../workflows/test-all.yml');
  const compilerEnv = steps =>
    steps.find(step => step.env?.CC && step.env?.CXX)?.env;
  const cxxEnv = compilerEnv(workflow.jobs.test_react_common_cxx.steps);

  expect(cxxEnv).toBeDefined();
  expect(compilerEnv(fantom.runs.steps)).toMatchObject({
    CC: cxxEnv.CC,
    CXX: cxxEnv.CXX,
  });
});

it('rejects an empty network command instead of silently succeeding', () => {
  const result = spawnSync(
    '/bin/bash',
    [path.join(__dirname, '../retry-command.sh')],
    {encoding: 'utf8'},
  );
  expect(result.status).toBe(64);
  expect(result.stderr).toContain('Usage:');
});

it.each(['HEAD', 'main', '0.89-stable'])(
  'keeps safe template checkout for %s',
  currentBranch => {
    const source = fs.readFileSync(
      path.join(__dirname, '../../../scripts/e2e/init-project-e2e.js'),
      'utf8',
    );
    const start = source.indexOf("  if (currentBranch !== 'HEAD')");
    const end = source.indexOf('  const templateCommit', start);
    const execFileSync = jest.fn();
    runInNewContext(source.slice(start, end), {currentBranch, execFileSync});
    expect(execFileSync).toHaveBeenCalledWith('git', [
      'checkout',
      currentBranch,
      '--',
    ]);
    expect(
      execFileSync.mock.calls.some(
        ([, args]) => args[0] === 'check-ref-format',
      ),
    ).toBe(currentBranch !== 'HEAD');
  },
);

it('initializes the community template with CLI next and keeps network retries', () => {
  const source = fs.readFileSync(
    path.join(__dirname, '../../../scripts/e2e/init-project-e2e.js'),
    'utf8',
  );
  const start = source.indexOf('      const cliVersion =');
  const end = source.indexOf("    console.log('\\nDone", start);
  const execFileSync = jest.fn();
  runInNewContext(source.slice(start, end).replace(/\n\s*}\s*$/, ''), {
    console: {log: jest.fn()},
    process: {env: {}},
    execFileSync,
    projectName: 'RNTestProject',
    directory: '/tmp/project',
    pathToTemplate: '/tmp/template.tgz',
    REPO_ROOT: '/tmp/repo',
  });
  expect(execFileSync).toHaveBeenCalledWith(
    'npx',
    expect.arrayContaining([
      '@react-native-community/cli@next',
      'init',
      '--skip-install',
    ]),
    expect.objectContaining({env: {npm_config_fetch_retries: '3'}}),
  );
});
