/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow
 * @format
 * @oncall react_native
 */

'use strict';

const {run} = require('../cli');
const fs = require('node:fs');
const os = require('node:os');
const path = require('node:path');

const FILE = 'packages/react-native/ReactCommon/react/renderer/core/Props.cpp';

function diff(added: ReadonlyArray<string>): string {
  return [
    `diff --git a/${FILE} b/${FILE}`,
    `--- a/${FILE}`,
    `+++ b/${FILE}`,
    `@@ -1,1 +1,${1 + added.length} @@`,
    ' // context',
    ...added.map(line => `+${line}`),
    '',
  ].join('\n');
}

describe('host-platform-check CLI', () => {
  let dir: string;
  let exceptions: string;

  beforeEach(() => {
    dir = fs.mkdtempSync(path.join(os.tmpdir(), 'host-platform-check-'));
    exceptions = path.join(dir, 'exceptions.json');
    fs.writeFileSync(exceptions, JSON.stringify({exceptions: []}));
  });

  afterEach(() => {
    fs.rmSync(dir, {recursive: true, force: true});
  });

  function runWith(stdin: string, extra: ReadonlyArray<string> = []) {
    return run(
      ['--as-of', '2026-12-16', '--exceptions', exceptions, ...extra],
      () => stdin,
    );
  }

  test('exits 0 for a change with no new host dependencies', () => {
    const {output, exitCode} = runWith(diff(['int x = 1;']));
    expect(exitCode).toBe(0);
    expect(output).toContain('CLEAN');
  });

  test('exits 1 and names the site for a new host dependency', () => {
    const {output, exitCode} = runWith(diff(['#ifdef __ANDROID__', '#endif']));
    expect(exitCode).toBe(1);
    expect(output).toContain('NEW_HOST_DEPENDENCIES');
    expect(output).toContain(FILE);
    expect(output).toContain('#ifdef __ANDROID__');
  });

  test('exits 2 when the input is empty, never reporting it as clean', () => {
    const {output, exitCode} = runWith('');
    expect(exitCode).toBe(2);
    expect(output).toContain('UNKNOWN');
  });

  test('exits 0 for changes outside shared renderer code', () => {
    const {output, exitCode} = runWith(
      diff(['#ifdef ANDROID'])
        .split(FILE)
        .join('packages/react-native/ReactAndroid/Foo.cpp'),
    );
    expect(exitCode).toBe(0);
    expect(output).toContain('NOT_APPLICABLE');
  });

  test('reads --patch and prints JSON with --json', () => {
    const patchFile = path.join(dir, 'change.patch');
    fs.writeFileSync(patchFile, diff(['#import <UIKit/UIKit.h>']));
    const {output, exitCode} = run(
      [
        '--as-of',
        '2026-12-16',
        '--exceptions',
        exceptions,
        '--patch',
        patchFile,
        '--json',
      ],
      () => '',
    );
    expect(exitCode).toBe(1);
    expect(JSON.parse(output).findings[0].rule).toBe('host-include');
  });

  test('--help exits 0 even with no diff on stdin', () => {
    const {output, exitCode} = run(['--help'], () => null);
    expect(exitCode).toBe(0);
    expect(output).toContain('Usage:');
  });

  test('no diff on stdin prints usage and exits 2', () => {
    const {output, exitCode} = run(
      ['--as-of', '2026-12-16', '--exceptions', exceptions],
      () => null,
    );
    expect(exitCode).toBe(2);
    expect(output).toContain('Usage:');
  });

  test('rejects a malformed exceptions file', () => {
    fs.writeFileSync(exceptions, '[]');
    expect(() => runWith(diff(['int x = 1;']))).toThrow(/must hold/);
  });

  test('rejects a malformed --as-of date', () => {
    const {exitCode} = run(['--as-of', 'tomorrow'], () => diff([]));
    expect(exitCode).toBe(2);
  });

  test.each(['2026-19-01', '2026-02-30'])(
    'rejects %s, which is shaped like a date but is not one',
    asOf => {
      const {output, exitCode} = run(['--as-of', asOf], () => diff([]));
      expect(exitCode).toBe(2);
      expect(output).toContain('--as-of must be YYYY-MM-DD');
    },
  );

  test('the checked-in exceptions file is valid', () => {
    const {exitCode, output} = run(['--as-of', '2026-12-16'], () =>
      diff(['int x = 1;']),
    );
    expect(exitCode).toBe(0);
    expect(output).not.toContain('Ignored exception');
  });
});
