/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow
 * @format
 */

'use strict';

const {getCacheKey} = require('../index.js');
const fs = require('node:fs');
const os = require('node:os');
const path = require('node:path');

const createdProjects: Array<string> = [];

function createProject(files: Readonly<{[name: string]: string}>): string {
  const projectRoot = fs.mkdtempSync(
    path.join(fs.realpathSync(os.tmpdir()), 'rn-babel-transformer-'),
  );
  createdProjects.push(projectRoot);
  // Babel only loads .babelrc files from directories with a package.json.
  writeFiles(projectRoot, {'package.json': '{}'});
  writeFiles(projectRoot, files);
  return projectRoot;
}

function writeFiles(
  projectRoot: string,
  files: Readonly<{[name: string]: string}>,
): void {
  for (const [name, contents] of Object.entries(files)) {
    fs.writeFileSync(path.join(projectRoot, name), contents);
  }
}

// Metro computes the key once per process, so use a fresh module registry (and
// with it a fresh Babel config cache) to stand in for a restarted Metro.
function getCacheKeyAfterRestart(
  projectRoot: string,
  enableBabelRCLookup: boolean = true,
): string {
  let key;
  jest.isolateModules(() => {
    key = require('../index.js').getCacheKey?.({
      projectRoot,
      enableBabelRCLookup,
    });
  });
  if (key == null) {
    throw new Error('Expected the transformer to return a cache key');
  }
  return key;
}

const configWithPlugin = (name: string) =>
  `module.exports = {plugins: [function ${name}() { return {visitor: {}}; }]};`;

afterEach(() => {
  for (const projectRoot of createdProjects.splice(0)) {
    fs.rmSync(projectRoot, {recursive: true, force: true});
  }
});

test.each(['babel.config.js', 'babel.config.cjs', '.babelrc.js'])(
  'changes when %s changes',
  configName => {
    const projectRoot = createProject({[configName]: configWithPlugin('a')});
    const before = getCacheKeyAfterRestart(projectRoot);
    expect(getCacheKeyAfterRestart(projectRoot)).toBe(before);

    writeFiles(projectRoot, {[configName]: configWithPlugin('b')});
    expect(getCacheKeyAfterRestart(projectRoot)).not.toBe(before);
  },
);

test('changes when a Babel config is added', () => {
  const projectRoot = createProject({});
  const before = getCacheKeyAfterRestart(projectRoot);

  writeFiles(projectRoot, {'babel.config.js': configWithPlugin('a')});
  expect(getCacheKeyAfterRestart(projectRoot)).not.toBe(before);
});

test('changes when a file the Babel config extends changes', () => {
  const projectRoot = createProject({
    'babel.config.js': "module.exports = {extends: './base.js'};",
    'base.js': configWithPlugin('a'),
  });
  const before = getCacheKeyAfterRestart(projectRoot);

  writeFiles(projectRoot, {'base.js': configWithPlugin('b')});
  expect(getCacheKeyAfterRestart(projectRoot)).not.toBe(before);
});

// `transform` extends the project's .babelrc even if `enableBabelRCLookup` is
// false, which only turns off Babel's own lookup.
test('changes when .babelrc changes and enableBabelRCLookup is false', () => {
  const projectRoot = createProject({'.babelrc': '{"comments": true}'});
  const before = getCacheKeyAfterRestart(projectRoot, false);

  writeFiles(projectRoot, {'.babelrc': '{"comments": false}'});
  expect(getCacheKeyAfterRestart(projectRoot, false)).not.toBe(before);
});

test('is the same for identical projects in different directories', () => {
  const files = {'babel.config.js': configWithPlugin('a')};
  expect(getCacheKeyAfterRestart(createProject(files))).toBe(
    getCacheKeyAfterRestart(createProject(files)),
  );
});

test('supports Babel configs that read the caller', () => {
  const projectRoot = createProject({
    'babel.config.js': `module.exports = api => {
      const isMetro = api.caller(caller => caller.name === 'metro');
      return {comments: isMetro};
    };`,
  });
  expect(() => getCacheKeyAfterRestart(projectRoot)).not.toThrow();
});

test('does not require options', () => {
  expect(getCacheKey?.()).toEqual(expect.any(String));
});
