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
const {runInNewContext} = require('node:vm');

// Evaluate the expressions declared by the workflows, including their JSON
// outputs consumed by the next retry. The expressions use these two builtins.
function workflowOutputs(filename, outputs, flavors, previousResults) {
  const job = filename.startsWith('build-') ? 'build' : 'test';
  const header = fs
    .readFileSync(path.join(__dirname, '../../workflows', filename), 'utf8')
    .split('\njobs:\n')[0];
  return Object.fromEntries(
    ['status', 'results', 'failed-flavors'].map(name => {
      const expression = header
        .split(`      ${name}:\n`)[1]
        .split(/\n {6}[a-z-]+:\n/)[0]
        .match(/\$\{\{([\s\S]*)\}\}/)[1]
        .replace(
          /jobs\.(build|test)\.outputs\.([a-z-]+)/g,
          'jobs.$1.outputs["$2"]',
        )
        .replace(/inputs\.previous-results/g, 'inputs["previous-results"]');
      const value = runInNewContext(expression, {
        jobs: {[job]: {outputs}},
        inputs: {
          flavors: JSON.stringify(flavors),
          'previous-results': JSON.stringify(previousResults),
        },
        contains: (array, item) => array.includes(item),
        fromJSON: JSON.parse,
        format: (pattern, ...args) =>
          pattern.replace(/\{\{|\}\}|\{(\d+)\}/g, (match, index) =>
            index == null ? match[0] : args[Number(index)],
          ),
      });
      return [name, name === 'status' ? value : JSON.parse(value)];
    }),
  );
}

const bothFlavors = ['Debug', 'Release'];

describe.each(['build-ios-templateapp.yml', 'e2e-ios-templateapp.yml'])(
  '%s configuration retries without a report job',
  filename => {
    function results(outputs, flavors = bothFlavors, previousResults = {}) {
      return workflowOutputs(filename, outputs, flavors, previousResults);
    }

    it('does not retry when both configurations pass', () => {
      expect(
        results({'debug-result': 'passed', 'release-result': 'passed'}),
      ).toEqual({
        results: {Debug: 'passed', Release: 'passed'},
        'failed-flavors': [],
        status: 'success',
      });
    });

    it.each(bothFlavors)('retries only the failed %s configuration', flavor => {
      const outputs = {'debug-result': 'passed', 'release-result': 'passed'};
      outputs[`${flavor.toLowerCase()}-result`] = 'failed';
      expect(results(outputs)['failed-flavors']).toEqual([flavor]);
    });

    it('retains a successful configuration across multiple retries', () => {
      const first = results({
        'debug-result': 'passed',
        'release-result': 'failed',
      });
      const second = results(
        {'release-result': 'failed'},
        first['failed-flavors'],
        first.results,
      );
      const third = results(
        {'release-result': 'passed'},
        second['failed-flavors'],
        second.results,
      );
      expect(second['failed-flavors']).toEqual(['Release']);
      expect(third.status).toBe('success');
      expect(third.results).toEqual({Debug: 'passed', Release: 'passed'});
    });

    it.each(bothFlavors)(
      'keeps %s retryable if setup or reporting loses its result',
      flavor => {
        const other = flavor === 'Debug' ? 'Release' : 'Debug';
        const result = results({}, [flavor], {
          Debug: 'passed',
          Release: 'passed',
        });
        expect(result.status).toBe('failure');
        expect(result.results).toEqual({[flavor]: 'failed', [other]: 'passed'});
        expect(result['failed-flavors']).toEqual([flavor]);
      },
    );

    it('retries both configurations when neither result is available', () => {
      expect(results({})['failed-flavors']).toEqual(bothFlavors);
    });

    it('does not treat an omitted configuration without a prior pass as passed', () => {
      expect(
        results({'release-result': 'passed'}, ['Release'])['failed-flavors'],
      ).toEqual(['Debug']);
    });

    it.each(['incomplete', 'unknown', ''])(
      'normalizes a %s current result to failure',
      result => {
        expect(
          results(
            {'debug-result': result, 'release-result': 'passed'},
            ['Debug'],
            {Release: 'passed'},
          )['failed-flavors'],
        ).toEqual(['Debug']);
      },
    );
  },
);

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
