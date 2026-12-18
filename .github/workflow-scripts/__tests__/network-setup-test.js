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

  function run(action, failures = 0, extraEnv = {}) {
    const definition = YAML.parse(
      fs.readFileSync(path.join(actions, action, 'action.yml'), 'utf8'),
    );
    const script = definition.runs.steps.find(step => step.run).run;
    return spawnSync(
      '/bin/bash',
      [
        '-eo',
        'pipefail',
        '-c',
        script
          .replaceAll('/tmp/spm-artifacts', path.join(directory, 'artifacts'))
          .replaceAll('/etc/os-release', path.join(directory, 'os-release')),
      ],
      {
        cwd: directory,
        encoding: 'utf8',
        env: {
          ...process.env,
          PATH: `${bin}${path.delimiter}${process.env.PATH}`,
          GITHUB_ACTION_PATH: path.join(actions, action),
          GITHUB_OUTPUT: path.join(directory, 'output'),
          CI_TEST_COUNT: path.join(directory, 'count'),
          CI_TEST_ARGS: path.join(directory, 'args'),
          CI_TEST_DELAYS: path.join(directory, 'delays'),
          CI_TEST_FAILURES: String(failures),
          CI_TEST_RESPONSE: '',
          ...extraEnv,
        },
      },
    );
  }

  it.each([0, 1, 2, 3])(
    'handles %s failed Yarn attempts inside the install step',
    failures => {
      networkCommand('yarn');
      const result = run('yarn-install', failures);
      expect(result.status).toBe(failures < 3 ? 0 : 73);
      expect(
        Number(fs.readFileSync(path.join(directory, 'count'), 'utf8')),
      ).toBe(Math.min(failures + 1, 3));
      const args = fs.readFileSync(path.join(directory, 'args'), 'utf8');
      expect(args).toContain('install --non-interactive --frozen-lockfile');
      if (failures > 0) {
        expect(fs.readFileSync(path.join(directory, 'delays'), 'utf8')).toBe(
          failures > 1 ? '10\n20\n' : '10\n',
        );
      } else {
        expect(fs.existsSync(path.join(directory, 'delays'))).toBe(false);
      }
    },
  );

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

  const aptPhases = [
    ['update', 'update'],
    ['install', 'install -y git cmake openssl libssl-dev curl gnupg'],
    ['llvm-update', 'update'],
    ['llvm-install', 'install -y clang-18'],
  ];

  it.each([
    ['none', 0],
    ...aptPhases.flatMap(([phase]) =>
      [2, 3].map(failures => [phase, failures]),
    ),
  ])('bounds apt %s retries after %s failures', (phase, failures) => {
    fs.writeFileSync(
      path.join(directory, 'os-release'),
      'VERSION_CODENAME=jammy\n',
    );
    executable('sudo', 'exec "$@"');
    executable(
      'curl',
      'echo "curl $*" >> "$CI_TEST_ARGS"; echo "mock LLVM key"',
    );
    executable(
      'tee',
      `
      case "$1" in
        /etc/apt/trusted.gpg.d/apt.llvm.org.asc|/etc/apt/sources.list.d/llvm-18.list)
          cat > "$(dirname "$CI_TEST_ARGS")/$(basename "$1")"
          ;;
        *) exit 1 ;;
      esac
      `,
    );
    executable(
      'apt',
      `
      phase="$1"
      if [[ -f "$(dirname "$CI_TEST_ARGS")/llvm-18.list" ]]; then phase="llvm-$phase"; fi
      count="$CI_TEST_COUNT-$phase"
      attempt=0
      if [[ -f "$count" ]]; then attempt=$(cat "$count"); fi
      attempt=$((attempt + 1))
      echo "$attempt" > "$count"
      echo "apt $*" >> "$CI_TEST_ARGS"
      if [[ "$phase" == "$CI_TEST_PHASE" && "$attempt" -le "$CI_TEST_FAILURES" ]]; then exit 73; fi
      `,
    );
    const exhausted = failures === 3;
    expect(
      run('build-fantom-runner', failures, {CI_TEST_PHASE: phase}).status,
    ).toBe(exhausted ? 73 : 0);

    const failedIndex = aptPhases.findIndex(([name]) => name === phase);
    const expectedAptCalls = aptPhases.flatMap(([name, args], index) => {
      if (exhausted && index > failedIndex) {
        return [];
      }
      return Array(name === phase ? 3 : 1).fill(`apt ${args}`);
    });
    const args = fs
      .readFileSync(path.join(directory, 'args'), 'utf8')
      .trim()
      .split('\n');
    expect(args.filter(line => line.startsWith('apt '))).toEqual(
      expectedAptCalls,
    );
    if (!exhausted || failedIndex >= 2) {
      expect(args).toContain(
        'curl --retry 3 -fsSL https://apt.llvm.org/llvm-snapshot.gpg.key',
      );
      expect(
        fs.readFileSync(path.join(directory, 'apt.llvm.org.asc'), 'utf8'),
      ).toBe('mock LLVM key\n');
      expect(
        fs.readFileSync(path.join(directory, 'llvm-18.list'), 'utf8'),
      ).toBe('deb http://apt.llvm.org/jammy/ llvm-toolchain-jammy-18 main\n');
    } else {
      expect(fs.existsSync(path.join(directory, 'llvm-18.list'))).toBe(false);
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
