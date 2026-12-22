/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @format
 */

'use strict';

jest.mock(
  '../../codegen/generate-artifacts-executor/generateFBReactNativeSpecIOS',
  () => ({generateFBReactNativeSpecIOS: jest.fn()}),
);

const {
  generateFBReactNativeSpecIOS,
} = require('../../codegen/generate-artifacts-executor/generateFBReactNativeSpecIOS');
const {prepareCoreCodegen} = require('../source-build');
const {parse} = require('flow-parser');
const fs = require('node:fs');
const {builtinModules} = require('node:module');
const os = require('node:os');
const path = require('node:path');

// react-native package root (…/scripts/ios-prebuild/__tests__ -> …)
const RN_PATH = path.resolve(__dirname, '..', '..', '..');

// Modules an app that installed react-native from npm loads to prepare a
// source build.
const SOURCE_BUILD_ENTRY_POINTS = [
  'scripts/ios-prebuild/source-build.js',
  'scripts/spm/source-package.js',
];

const packageJson: {
  files: Array<string>,
  dependencies: {[name: string]: string},
  ...
} = JSON.parse(fs.readFileSync(path.join(RN_PATH, 'package.json'), 'utf8'));

// gitignore-style, as npm reads `files`: a leading or inner slash anchors the
// pattern to the package root; without one it matches at any depth.
function globToRegExp(glob: string): RegExp {
  const anchored = glob.startsWith('/') || glob.slice(0, -1).includes('/');
  const escaped = glob
    .replace(/^\//, '')
    .split('**')
    .map(part =>
      part
        .split('*')
        .map(text => text.replace(/[.+?^${}()|[\]\\]/g, '\\$&'))
        .join('[^/]*'),
    )
    .join('.*');
  return new RegExp(`^${anchored ? '' : '(.*/)?'}${escaped}(/.*)?$`);
}

// Mirrors how npm applies the `files` list: a path is shipped when the last
// pattern that matches it is not a negation.
function isShipped(
  relPath: string,
  files: ReadonlyArray<string> = packageJson.files,
): boolean {
  let shipped = false;
  for (const pattern of files) {
    const negated = pattern.startsWith('!');
    const glob = negated ? pattern.slice(1) : pattern;
    if (globToRegExp(glob).test(relPath)) {
      shipped = !negated;
    }
  }
  return shipped;
}

type Required = {specifier: string, optional: boolean};

// Reads a property of an untyped AST node.
function prop(node: unknown, key: string): unknown {
  return node != null && typeof node === 'object' && !Array.isArray(node)
    ? node[key]
    : undefined;
}

// Literal specifiers passed to `require()` or `require.resolve()`. Comments,
// including Flow comment types, never count. A require inside a `try` block is
// optional: the module falls back when it does not resolve.
function requiredSpecifiers(file: string): Array<Required> {
  const specifiers: Array<Required> = [];
  const visit = (node: unknown, optional: boolean) => {
    if (Array.isArray(node)) {
      node.forEach(child => visit(child, optional));
      return;
    }
    if (node == null || typeof node !== 'object') {
      return;
    }
    if (node.type === 'CallExpression') {
      const callee = prop(node, 'callee');
      const args = prop(node, 'arguments');
      const first = Array.isArray(args) ? args[0] : undefined;
      const value = prop(first, 'value');
      const isRequire =
        (prop(callee, 'type') === 'Identifier' &&
          prop(callee, 'name') === 'require') ||
        (prop(callee, 'type') === 'MemberExpression' &&
          prop(prop(callee, 'object'), 'name') === 'require' &&
          prop(prop(callee, 'property'), 'name') === 'resolve');
      if (
        isRequire &&
        prop(first, 'type') === 'Literal' &&
        typeof value === 'string'
      ) {
        specifiers.push({specifier: value, optional});
      }
    }
    for (const key of Object.keys(node)) {
      if (key !== 'loc' && key !== 'range') {
        visit(
          node[key],
          optional || (node.type === 'TryStatement' && key === 'block'),
        );
      }
    }
  };
  visit(parse(fs.readFileSync(file, 'utf8'), {}), false);
  return specifiers;
}

function resolveLocal(fromFile: string, specifier: string): ?string {
  const base = path.resolve(path.dirname(fromFile), specifier);
  const candidates = [
    base,
    `${base}.js`,
    `${base}.json`,
    path.join(base, 'index.js'),
  ];
  const found = candidates.find(
    candidate => fs.existsSync(candidate) && fs.statSync(candidate).isFile(),
  );
  return found;
}

function packageName(specifier: string): string {
  const segments = specifier.split('/');
  return specifier.startsWith('@')
    ? segments.slice(0, 2).join('/')
    : segments[0];
}

function requireClosure(entryPoints: Array<string>): {
  files: Set<string>,
  packages: Set<string>,
} {
  const files = new Set<string>();
  const packages = new Set<string>();
  const queue = entryPoints.map(entry => path.join(RN_PATH, entry));
  for (let file = queue.pop(); file != null; file = queue.pop()) {
    const relPath = path.relative(RN_PATH, file);
    if (files.has(relPath)) {
      continue;
    }
    files.add(relPath);
    if (!file.endsWith('.js')) {
      continue;
    }
    for (const {specifier, optional} of requiredSpecifiers(file)) {
      if (specifier.startsWith('.')) {
        const resolved = resolveLocal(file, specifier);
        const insidePackage =
          resolved != null &&
          !path.relative(RN_PATH, resolved).startsWith('..');
        if (optional && !insidePackage) {
          continue;
        }
        if (resolved == null) {
          throw new Error(`Cannot resolve ${specifier} from ${file}`);
        }
        queue.push(resolved);
      } else if (
        !specifier.startsWith('node:') &&
        !builtinModules.includes(packageName(specifier))
      ) {
        packages.add(packageName(specifier));
      }
    }
  }
  return {files, packages};
}

describe('source build packaging', () => {
  const closure = requireClosure(SOURCE_BUILD_ENTRY_POINTS);

  it('walks a non-trivial module graph', () => {
    expect(closure.files.size).toBeGreaterThan(5);
  });

  it('keeps every required module inside the react-native package', () => {
    for (const relPath of closure.files) {
      expect(relPath.startsWith('..')).toBe(false);
    }
  });

  it('ships every module the entry points load', () => {
    const missing = [...closure.files].filter(relPath => !isShipped(relPath));
    expect(missing).toEqual([]);
  });

  it('declares every package the entry points load as a dependency', () => {
    const undeclared = [...closure.packages].filter(
      name => packageJson.dependencies[name] == null,
    );
    expect(undeclared).toEqual([]);
  });

  it('ships the Package.swift whose targets the source build reads', () => {
    expect(isShipped('Package.swift')).toBe(true);
  });
});

describe('isShipped', () => {
  it('matches a pattern without a slash at any depth, as npm does', () => {
    expect(isShipped('scripts/ios-prebuild/cli.js', ['cli.js'])).toBe(true);
    expect(isShipped('cli.js', ['cli.js'])).toBe(true);
  });

  it('anchors a pattern with a leading slash to the package root', () => {
    expect(isShipped('cli.js', ['/cli.js'])).toBe(true);
    expect(isShipped('scripts/ios-prebuild/cli.js', ['/cli.js'])).toBe(false);
  });

  it('anchors a pattern with an inner slash to the package root', () => {
    expect(isShipped('scripts/spm/x.js', ['scripts/spm'])).toBe(true);
    expect(isShipped('vendor/scripts/spm/x.js', ['scripts/spm'])).toBe(false);
  });

  it('ships the root cli.js but not the prebuild one', () => {
    expect(isShipped('cli.js')).toBe(true);
    expect(isShipped('scripts/ios-prebuild/cli.js')).toBe(false);
  });
});

describe('prepareCoreCodegen', () => {
  const originalCwd = process.cwd();
  let tmp = '';

  beforeEach(() => {
    tmp = fs.mkdtempSync(path.join(os.tmpdir(), 'core-codegen-test-'));
    jest.clearAllMocks();
  });

  afterEach(() => {
    process.chdir(originalCwd);
    fs.rmSync(tmp, {recursive: true, force: true});
  });

  it('generates FBReactNativeSpec into the package that hosts it, from any working directory', () => {
    process.chdir(tmp);

    const result = prepareCoreCodegen();

    expect(generateFBReactNativeSpecIOS).toHaveBeenCalledTimes(1);
    expect(generateFBReactNativeSpecIOS).toHaveBeenCalledWith(RN_PATH);
    expect(result).toEqual({
      root: RN_PATH,
      outputDir: path.join(RN_PATH, 'React', 'FBReactNativeSpec'),
    });
  });
});
