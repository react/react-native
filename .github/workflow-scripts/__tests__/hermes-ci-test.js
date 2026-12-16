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

  beforeEach(() => {
    directory = fs.mkdtempSync(path.join(os.tmpdir(), 'rn-hermes-ci-'));
    output = path.join(directory, 'output');
    requests = path.join(directory, 'requests');
    fs.writeFileSync(
      path.join(directory, 'curl'),
      '#!/bin/bash\necho "$*" >> "$CI_TEST_REQUESTS"\nif [[ "$CI_TEST_FAIL" == true ]]; then exit 73; fi\necho \'{"version":"1.2.3"}\'\n',
      {mode: 0o755},
    );
  });

  afterEach(() => fs.rmSync(directory, {recursive: true, force: true}));

  function resolve(prebuilt, fail = false) {
    return spawnSync(
      '/bin/bash',
      ['-eo', 'pipefail', '-c', action.runs.steps[0].run],
      {
        cwd: root,
        encoding: 'utf8',
        env: {
          ...process.env,
          PATH: `${directory}${path.delimiter}${process.env.PATH}`,
          GITHUB_OUTPUT: output,
          USE_HERMES_PREBUILT: String(prebuilt),
          CI_TEST_REQUESTS: requests,
          CI_TEST_FAIL: String(fail),
        },
      },
    );
  }

  it('resolves the dist-tag with network retries enabled', () => {
    expect(resolve(true).status).toBe(0);
    expect(fs.readFileSync(output, 'utf8')).toBe('version=1.2.3\n');
    expect(fs.readFileSync(requests, 'utf8')).toContain('--retry 3');
  });

  it('fails without publishing a version when the request fails', () => {
    expect(resolve(true, true).status).not.toBe(0);
    expect(fs.existsSync(output)).toBe(false);
  });

  it('uses the pinned version without a network request', () => {
    expect(resolve(false).status).toBe(0);
    const pinned = fs
      .readFileSync(
        path.join(
          root,
          'packages/react-native/sdks/hermes-engine/version.properties',
        ),
        'utf8',
      )
      .match(/^HERMES_VERSION_NAME=(.+)$/m)[1];
    expect(fs.readFileSync(output, 'utf8')).toBe(`version=${pinned}\n`);
    expect(fs.existsSync(requests)).toBe(false);
  });

  it.each(['test-all.yml', 'publish-npm.yml'])(
    '%s resolves Hermes alongside Apple dependencies',
    filename => {
      const definition = YAML.parse(
        fs.readFileSync(path.join(root, '.github/workflows', filename), 'utf8'),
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
});
