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

// plutil is macOS-only; this `node:child_process` stand-in keeps suites that
// read or write plists through it hermetic on Linux CI. Use it from a
// module-level `jest.mock('node:child_process', () => require(...))`, since the
// scripts destructure execFileSync at require time.
const fs = require('node:fs');

const actual: $FlowFixMe = jest.requireActual('node:child_process');
const plist = jest.requireActual<$FlowFixMe>('plist');

function execFileSync(
  cmd: string,
  args: Array<string>,
  opts?: {input?: string, ...},
): $FlowFixMe {
  if (cmd !== 'plutil') {
    return actual.execFileSync(cmd, args, opts);
  }
  const format = args[args.indexOf('-convert') + 1];
  const file = args[args.length - 1];
  let source;
  if (file !== '-') {
    source = fs.readFileSync(file, 'utf8');
  } else if (typeof opts?.input === 'string') {
    source = opts.input;
  } else {
    throw new Error('plutil stand-in: stdin (-) needs a string input');
  }
  const value = source.trimStart().startsWith('<')
    ? plist.parse(source)
    : JSON.parse(source);
  switch (format) {
    case 'json':
      return Buffer.from(JSON.stringify(value));
    case 'xml1':
      return Buffer.from(plist.build(value));
    default:
      throw new Error(`plutil stand-in: unsupported format ${format}`);
  }
}

module.exports = {...actual, execFileSync};
