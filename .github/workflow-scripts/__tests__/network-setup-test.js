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
        script.replaceAll(
          '/tmp/spm-artifacts',
          path.join(directory, 'artifacts'),
        ),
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

  it('retries the SwiftPM download and then stages the second configuration', () => {
    networkCommand('npx');
    expect(run('setup-spm-artifacts', 1).status).toBe(0);
    expect(Number(fs.readFileSync(path.join(directory, 'count'), 'utf8'))).toBe(
      3,
    );
    const args = fs
      .readFileSync(path.join(directory, 'args'), 'utf8')
      .trim()
      .split('\n');
    expect(args[0]).toContain('ReactCoreRelease.xcframework.tar.gz');
    expect(args[2]).toContain('ReactCoreDebug.xcframework.tar.gz');
  });

  it('fails after exhausting the SwiftPM download attempts', () => {
    networkCommand('npx');
    expect(run('setup-spm-artifacts', 3).status).toBe(73);
    expect(Number(fs.readFileSync(path.join(directory, 'count'), 'utf8'))).toBe(
      3,
    );
  });

  it('resolves the Hermes dist-tag with curl retries enabled', () => {
    networkCommand('curl');
    expect(
      run('resolve-hermes-version', 0, {
        USE_HERMES_PREBUILT: 'true',
        CI_TEST_RESPONSE: '{"version":"1.2.3"}',
      }).status,
    ).toBe(0);
    expect(fs.readFileSync(path.join(directory, 'output'), 'utf8')).toBe(
      'version=1.2.3\n',
    );
    expect(fs.readFileSync(path.join(directory, 'args'), 'utf8')).toContain(
      '--retry 3',
    );
  });

  it('fails Hermes resolution when the registry request fails', () => {
    networkCommand('curl');
    expect(
      run('resolve-hermes-version', 3, {USE_HERMES_PREBUILT: 'true'}).status,
    ).not.toBe(0);
    expect(fs.existsSync(path.join(directory, 'output'))).toBe(false);
  });

  it('resolves pinned Hermes without a registry request', () => {
    const versionPath = path.join(
      directory,
      'packages/react-native/sdks/hermes-engine/version.properties',
    );
    fs.mkdirSync(path.dirname(versionPath), {recursive: true});
    fs.writeFileSync(versionPath, 'HERMES_VERSION_NAME=1.0.0\n');
    networkCommand('curl');
    expect(
      run('resolve-hermes-version', 0, {USE_HERMES_PREBUILT: 'false'}).status,
    ).toBe(0);
    expect(fs.readFileSync(path.join(directory, 'output'), 'utf8')).toBe(
      'version=1.0.0\n',
    );
    expect(fs.existsSync(path.join(directory, 'count'))).toBe(false);
  });
});
