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
const {createHash} = require('node:crypto');
const fs = require('node:fs');
const os = require('node:os');
const path = require('node:path');
const {runInNewContext} = require('node:vm');
const YAML = require('yaml');

const workflow = YAML.parse(
  fs.readFileSync(
    path.join(__dirname, '../../workflows/visual-capture-rntester.yml'),
    'utf8',
  ),
);
const job = workflow.jobs.capture;
const archive = Buffer.from(
  'UEsDBBQAAAAAAAAAIQDihkXDEQAAABEAAAATAAAAbWFlc3Ryby9iaW4vbWFlc3RybyMhL2Jpbi9zaApleGl0IDAKUEsBAhQDFAAAAAAAAAAhAOKGRcMRAAAAEQAAABMAAAAAAAAAAAAAAO2BAAAAAG1hZXN0cm8vYmluL21hZXN0cm9QSwUGAAAAAAEAAQBBAAAAQgAAAAAA',
  'base64',
);
let directory;

beforeEach(() => {
  directory = fs.mkdtempSync(path.join(os.tmpdir(), 'visual-install-'));
  fs.writeFileSync(path.join(directory, 'fixture.zip'), archive);
  fs.writeFileSync(
    path.join(directory, 'curl'),
    `#!/bin/bash
while [[ $# -gt 0 ]]; do
  if [[ "$1" == --output ]]; then cp "$CI_TEST_ARCHIVE" "$2"; fi
  shift
done
`,
    {mode: 0o755},
  );
  for (const command of ['brew', 'git'])
    fs.writeFileSync(
      path.join(directory, command),
      `#!/bin/bash
echo '${command} '"$*" >> "$CI_TEST_COMMANDS"
`,
      {mode: 0o755},
    );
});

afterEach(() => fs.rmSync(directory, {recursive: true, force: true}));

it.each(['android', 'ios', 'Android', 'iOS'])(
  'selects one supported platform: %s',
  platform => {
    // GitHub's string comparison is case-insensitive.
    expect(
      runInNewContext(job.if, {inputs: {platform: platform.toLowerCase()}}),
    ).toBe(true);
  },
);

it.each(['windows', '', 'android; echo bad', '../ios'])(
  'skips unsupported platform %s before checkout',
  platform => {
    expect(runInNewContext(job.if, {inputs: {platform}})).toBe(false);
  },
);

function install(platform, validChecksum) {
  const script = job.steps
    .find(step => step.name === 'Install Maestro')
    .run.replaceAll('$HOME/.maestro', `${directory}/installed`);
  return spawnSync('/bin/bash', ['-eo', 'pipefail', '-c', script], {
    encoding: 'utf8',
    env: {
      ...process.env,
      PATH: `${directory}${path.delimiter}${process.env.PATH}`,
      RUNNER_TEMP: directory,
      GITHUB_PATH: path.join(directory, 'path'),
      MAESTRO_VERSION: workflow.env.MAESTRO_VERSION,
      MAESTRO_SHA256: validChecksum
        ? createHash('sha256').update(archive).digest('hex')
        : '0'.repeat(64),
      CAPTURE_PLATFORM: platform,
      CI_TEST_ARCHIVE: path.join(directory, 'fixture.zip'),
      CI_TEST_COMMANDS: path.join(directory, 'commands'),
    },
  });
}

it.each(['android', 'ios'])('installs a verified archive for %s', platform => {
  const result = install(platform, true);
  expect(result.status).toBe(0);
  expect(
    fs.readFileSync(path.join(directory, 'installed/bin/maestro'), 'utf8'),
  ).toContain('exit 0');
  if (platform === 'ios')
    expect(fs.readFileSync(path.join(directory, 'commands'), 'utf8')).toContain(
      'checkout ab35cebf62ec5983606c674bf2bc7158e9aea7d9',
    );
  else expect(fs.existsSync(path.join(directory, 'commands'))).toBe(false);
});

it('rejects a corrupt archive before unpacking or installing iOS dependencies', () => {
  expect(install('ios', false).status).not.toBe(0);
  expect(fs.existsSync(path.join(directory, 'maestro'))).toBe(false);
  expect(fs.existsSync(path.join(directory, 'installed'))).toBe(false);
  expect(fs.existsSync(path.join(directory, 'commands'))).toBe(false);
});

it('passes the simulator identifier as data to both capture commands', () => {
  const step = job.steps.find(
    item => item.name === 'Capture' && item.if === "inputs.platform == 'ios'",
  );
  expect(step.env.SIMULATOR_UDID).toBe('${{ steps.simulator.outputs.udid }}');
  const commands = path.join(directory, 'capture-commands');
  fs.writeFileSync(
    path.join(directory, 'node'),
    '#!/bin/bash\nprintf \'%s\\n\' "$@" >> "$CI_TEST_COMMANDS"\n',
    {mode: 0o755},
  );
  const udid = 'literal-$(touch injected)-identifier';
  const result = spawnSync('/bin/bash', ['-eo', 'pipefail', '-c', step.run], {
    cwd: directory,
    encoding: 'utf8',
    env: {
      ...process.env,
      PATH: `${directory}${path.delimiter}${process.env.PATH}`,
      SIMULATOR_UDID: udid,
      VISUAL_FLOWS: directory,
      VISUAL_OUTPUT_DIR: path.join(directory, 'captures'),
      CI_TEST_COMMANDS: commands,
    },
  });
  expect(result.status).toBe(0);
  expect(
    fs
      .readFileSync(commands, 'utf8')
      .split('\n')
      .filter(line => line === udid),
  ).toHaveLength(2);
  expect(fs.existsSync(path.join(directory, 'injected'))).toBe(false);
});
