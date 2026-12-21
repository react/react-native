/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @noflow
 * @format
 */

const {prepareTestState} = require('../template-app-ci-state');
const fs = require('node:fs');
const os = require('node:os');
const path = require('node:path');

describe('template app per-flow state', () => {
  let directory;
  let flowsDirectory;
  let statePath;
  let first;
  let second;

  beforeEach(() => {
    directory = fs.mkdtempSync(path.join(os.tmpdir(), 'template-app-ci-test-'));
    flowsDirectory = path.join(directory, 'flows');
    fs.mkdirSync(flowsDirectory);
    first = path.join(flowsDirectory, 'first.yml');
    second = path.join(flowsDirectory, 'second.yaml');
    fs.writeFileSync(first, 'appId: x\n---\n- launchApp\n');
    fs.writeFileSync(second, 'appId: x\n---\n- launchApp\n');
    statePath = path.join(directory, 'results.json');
  });

  afterEach(() => {
    fs.rmSync(directory, {recursive: true, force: true});
  });

  function writeState(states) {
    const flows = Object.fromEntries(
      states.map(([flow, status]) => [
        path.relative(process.cwd(), flow).split(path.sep).join('/'),
        {status, attempts: 1},
      ]),
    );
    fs.writeFileSync(statePath, JSON.stringify({version: 1, flows}));
  }

  it('runs the flows when the state artifact is missing', () => {
    expect(prepareTestState(statePath, flowsDirectory)).toBe(true);
  });

  it('skips execution only when every expected flow has passed', () => {
    writeState([
      [first, 'passed'],
      [second, 'passed'],
    ]);
    expect(prepareTestState(statePath, flowsDirectory)).toBe(false);
  });

  it.each(['failed', 'pending'])(
    'runs unfinished flows with status %s',
    status => {
      writeState([
        [first, 'passed'],
        [second, status],
      ]);
      expect(prepareTestState(statePath, flowsDirectory)).toBe(true);
    },
  );

  it('does not skip a flow missing from an otherwise successful state', () => {
    writeState([[first, 'passed']]);
    expect(prepareTestState(statePath, flowsDirectory)).toBe(true);
  });

  it('ignores helper flows, which are not independently executed', () => {
    const helpers = path.join(flowsDirectory, 'helpers');
    fs.mkdirSync(helpers);
    fs.writeFileSync(path.join(helpers, 'fragment.yml'), '- tapOn: x');
    writeState([
      [first, 'passed'],
      [second, 'passed'],
    ]);
    expect(prepareTestState(statePath, flowsDirectory)).toBe(false);
  });

  it.each(['{invalid', 'null', '{"version":2,"flows":{}}'])(
    'discards invalid downloaded state %s before executing Maestro',
    state => {
      fs.writeFileSync(statePath, state);
      expect(prepareTestState(statePath, flowsDirectory)).toBe(true);
      expect(fs.existsSync(statePath)).toBe(false);
    },
  );

  it('does not interpret an empty flow directory as successful coverage', () => {
    fs.unlinkSync(first);
    fs.unlinkSync(second);
    writeState([]);
    expect(prepareTestState(statePath, flowsDirectory)).toBe(true);
  });
});
