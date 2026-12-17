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

const root = path.join(__dirname, '../../..');
const action = YAML.parse(
  fs.readFileSync(
    path.join(root, '.github/actions/resolve-hermes-version/action.yml'),
    'utf8',
  ),
);

describe('Hermes resolution', () => {
  let directory;
  let output;
  let requests;
  let delays;
  let manifest;

  beforeEach(() => {
    directory = fs.mkdtempSync(path.join(os.tmpdir(), 'rn-hermes-ci-'));
    output = path.join(directory, 'output');
    requests = path.join(directory, 'requests');
    delays = path.join(directory, 'delays');
    manifest = path.join(directory, 'packages/react-native/package.json');
    fs.mkdirSync(path.dirname(manifest), {recursive: true});
    setCompilerVersion('0.0.0');
    const properties = path.join(
      directory,
      'packages/react-native/sdks/hermes-engine/version.properties',
    );
    fs.mkdirSync(path.dirname(properties), {recursive: true});
    fs.writeFileSync(properties, 'HERMES_VERSION_NAME=9.8.7\n');
    fs.writeFileSync(
      path.join(directory, 'curl'),
      `#!/bin/bash
echo "$*" >> "$CI_TEST_REQUESTS"
attempt=$(wc -l < "$CI_TEST_REQUESTS")
if [[ "$attempt" -le "$CI_TEST_FAILURES" ]]; then exit 73; fi
echo "$CI_TEST_RESPONSE"
`,
      {mode: 0o755},
    );
    fs.writeFileSync(
      path.join(directory, 'sleep'),
      '#!/bin/bash\necho "$1" >> "$CI_TEST_DELAYS"\n',
      {mode: 0o755},
    );
  });

  afterEach(() => fs.rmSync(directory, {recursive: true, force: true}));

  function setCompilerVersion(version) {
    fs.writeFileSync(
      manifest,
      JSON.stringify({dependencies: {'hermes-compiler': version}}),
    );
  }

  function resolve(prebuilt, failures = 0, response = '{"version":"1.2.3"}') {
    return spawnSync(
      '/bin/bash',
      ['-eo', 'pipefail', '-c', action.runs.steps[0].run],
      {
        cwd: directory,
        encoding: 'utf8',
        env: {
          ...process.env,
          PATH: `${directory}${path.delimiter}${process.env.PATH}`,
          GITHUB_OUTPUT: output,
          GITHUB_ACTION_PATH: path.join(
            root,
            '.github/actions/resolve-hermes-version',
          ),
          USE_HERMES_PREBUILT: String(prebuilt),
          CI_TEST_REQUESTS: requests,
          CI_TEST_FAILURES: String(failures),
          CI_TEST_RESPONSE: response,
          CI_TEST_DELAYS: delays,
        },
      },
    );
  }

  it.each([0, 1, 2])(
    'resolves latest-v1 after %s failed requests when the compiler is 0.0.0',
    failures => {
      expect(resolve(true, failures).status).toBe(0);
      expect(fs.readFileSync(output, 'utf8')).toBe('version=1.2.3\n');
      const calls = fs.readFileSync(requests, 'utf8').trim().split('\n');
      expect(calls).toHaveLength(failures + 1);
      expect(
        calls.every(
          call =>
            call.includes('hermes-compiler/latest-v1') &&
            call.includes('--max-time 30') &&
            call.includes('--connect-timeout 15'),
        ),
      ).toBe(true);
      if (failures > 0) {
        expect(fs.readFileSync(delays, 'utf8')).toBe(
          failures === 1 ? '10\n' : '10\n20\n',
        );
      } else {
        expect(fs.existsSync(delays)).toBe(false);
      }
    },
  );

  it('fails without publishing a version when the request fails', () => {
    expect(resolve(true, 3).status).not.toBe(0);
    expect(fs.readFileSync(requests, 'utf8').trim().split('\n')).toHaveLength(
      3,
    );
    expect(fs.readFileSync(delays, 'utf8')).toBe('10\n20\n');
    expect(fs.existsSync(output)).toBe(false);
  });

  it.each(['1.0.0', '1.0.0-rc.1'])(
    '%s honors the package pin without npm',
    pin => {
      setCompilerVersion(pin);
      expect(resolve(true, 3).status).toBe(0);
      expect(fs.readFileSync(output, 'utf8')).toBe(`version=${pin}\n`);
      expect(fs.existsSync(requests)).toBe(false);
    },
  );

  it.each(['{}', 'invalid json', '{"version":""}'])(
    'retries an invalid npm response: %s',
    response => {
      expect(resolve(true, 0, response).status).not.toBe(0);
      expect(fs.readFileSync(requests, 'utf8').trim().split('\n')).toHaveLength(
        3,
      );
      expect(fs.existsSync(output)).toBe(false);
    },
  );

  it('fails without contacting npm if the package does not specify Hermes', () => {
    setCompilerVersion(undefined);
    expect(resolve(true).status).not.toBe(0);
    expect(fs.existsSync(requests)).toBe(false);
    expect(fs.existsSync(output)).toBe(false);
  });

  it('uses version.properties when prebuilt Hermes is disabled', () => {
    setCompilerVersion('1.0.0');
    expect(resolve(false).status).toBe(0);
    expect(fs.readFileSync(output, 'utf8')).toBe('version=9.8.7\n');
    expect(fs.existsSync(requests)).toBe(false);
  });

  it.each([
    ['0.89-stable', '123/merge', false],
    ['main', '123/merge', true],
    ['', '0.89-stable', false],
    ['', 'main', true],
  ])(
    'selects prebuilt mode from the PR base (base=%s ref=%s)',
    (base, ref, prebuilt) => {
      const definition = YAML.parse(
        fs.readFileSync(
          path.join(root, '.github/workflows/test-all.yml'),
          'utf8',
        ),
      );
      const expression = definition.jobs.resolve_hermes_version.steps
        .find(step => step.id === 'hermes-version')
        .with['use-hermes-prebuilt'].match(/\$\{\{([\s\S]*)\}\}/)[1];
      expect(
        runInNewContext(expression, {
          github: {base_ref: base, ref_name: ref},
          endsWith: (value, suffix) => value.endsWith(suffix),
        }),
      ).toBe(prebuilt);
    },
  );

  it.each([
    '1.2.3\nstatus=success',
    '1.2.3\r',
    '^1.2.3',
    '~1.2.3',
    'v1.2.3',
    '1.2.3/../../escape',
    '1.2.3;echo bad',
    '01.2.3',
    '1.2.3-01',
    '1.2.3$(echo bad)',
  ])('rejects unsafe manifest version %s before writing outputs', version => {
    setCompilerVersion(version);
    expect(resolve(true).status).not.toBe(0);
    expect(fs.existsSync(output)).toBe(false);
    expect(fs.existsSync(requests)).toBe(false);
  });
  it.each([
    '1.2.3\nstatus=success',
    '1.2.3;echo bad',
    '^1.2.3',
    '0.0.0',
    123,
    ['1.2.3'],
    {version: '1.2.3'},
  ])('rejects unsafe npm version %s through bounded retries', version => {
    expect(resolve(true, 0, JSON.stringify({version})).status).not.toBe(0);
    expect(fs.existsSync(output)).toBe(false);
    expect(fs.readFileSync(requests, 'utf8').trim().split('\n')).toHaveLength(
      3,
    );
  });
  it.each([
    'HERMES_VERSION_NAME=1.2.3;echo bad\n',
    'HERMES_VERSION_NAME=1.2.3\nHERMES_VERSION_NAME=9.9.9\n',
    'HERMES_VERSION_NAME=^1.2.3\n',
    'HERMES_VERSION_NAME=1.2.3\nHERMES_VERSION_NAME = 4.5.6\n',
    'HERMES_VERSION_NAME=1.2.3\nHERMES_VERSION_NAME:4.5.6\n',
    'HERMES_VERSION_NAME 1.2.3\n',
    ' HERMES_VERSION_NAME=1.2.3\n',
    'HERMES_VERSION_NAME=1.2.3\nHERMES_VERSION_NAM\\u0045=4.5.6\n',
    'HERMES_VERSION_NAME=1.2.3\nHERMES_VERSION_\\\nNAME=4.5.6\n',
    'HERMES_VERSION_NAME=1.2.3\r#comment\rHERMES_VERSION_NAME=4.5.6\r',
  ])('rejects malformed properties %s', properties => {
    fs.writeFileSync(
      path.join(
        directory,
        'packages/react-native/sdks/hermes-engine/version.properties',
      ),
      properties,
    );
    expect(resolve(false).status).not.toBe(0);
    expect(fs.existsSync(output)).toBe(false);
  });
  it.each(['1.2.3', '260318099.0.2', '1.2.3-rc.1', '1.2.3+build.4'])(
    'honors exact pinned version %s without a registry query',
    version => {
      setCompilerVersion(version);
      expect(resolve(true).status).toBe(0);
      expect(fs.readFileSync(output, 'utf8')).toBe(`version=${version}\n`);
      expect(fs.existsSync(requests)).toBe(false);
    },
  );

  it.each(['test-all.yml', 'publish-npm.yml'])(
    '%s resolves Hermes alongside Apple dependencies',
    filename => {
      const definition = YAML.parse(
        fs.readFileSync(path.join(root, '.github/workflows', filename), 'utf8'),
      );
      const packageJob =
        definition.jobs[
          filename === 'test-all.yml'
            ? 'build_npm_package'
            : 'publish_react_native'
        ];
      expect(packageJob.needs).toContain('resolve_hermes_version');
      const packageStep = packageJob.steps.find(
        step => step.uses === './.github/actions/build-npm-package',
      );
      expect(packageStep.with['hermes-version']).toBe(
        '${{ needs.resolve_hermes_version.outputs.version }}',
      );
      const packageAction = YAML.parse(
        fs.readFileSync(
          path.join(root, '.github/actions/build-npm-package/action.yml'),
          'utf8',
        ),
      );
      expect(
        packageAction.runs.steps.find(step => step.name === 'Publish NPM').env
          .REACT_NATIVE_CI_HERMES_VERSION,
      ).toBe('${{ inputs.hermes-version }}');
      expect(
        packageAction.runs.steps.find(
          step => step.name === 'Install dependencies',
        ).env.REACT_NATIVE_CI_HERMES_VERSION,
      ).toBe('${{ inputs.hermes-version }}');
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
      const prebuild = YAML.parse(
        fs.readFileSync(
          path.join(root, '.github/workflows/prebuild-ios-core.yml'),
          'utf8',
        ),
      );
      for (const job of Object.values(prebuild.jobs)) {
        expect(job.env.HERMES_VERSION).toBe('${{ inputs.hermes-version }}');
        expect(job.env.REACT_NATIVE_CI_HERMES_VERSION).toBe(
          '${{ inputs.hermes-version }}',
        );
      }
    },
  );
});
