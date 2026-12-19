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

const {spawnSync} = require('node:child_process');
const fs = require('node:fs');
const os = require('node:os');
const path = require('node:path');

const PBXPROJ_FILE = 'project.pbxproj';
const XCPROJ_FILE = 'project.xcproj';

const CONVERSION_TIMEOUT_MS = 30000;

const NSLOG_LINE = /^\d{4}-\d{2}-\d{2} [\d:.]+ xcodebuild\[/;

/**
 * Whether `xcodeprojPath` stores the project as `project.xcproj` (Xcode 27.2).
 * Throws when it holds both project files, which Xcode refuses to open.
 */
function usesXcprojFormat(xcodeprojPath /*: string */) /*: boolean */ {
  const hasXcproj = fs.existsSync(path.join(xcodeprojPath, XCPROJ_FILE));
  if (hasXcproj && fs.existsSync(path.join(xcodeprojPath, PBXPROJ_FILE))) {
    throw new Error(
      `${path.basename(xcodeprojPath)} holds both ${XCPROJ_FILE} and ${PBXPROJ_FILE}, so Xcode cannot open it. Remove the one the project no longer uses.`,
    );
  }
  return hasXcproj;
}

// Xcode fails the build when a script phase prints `error:`, even mid-line, so
// xcodebuild's own output is passed on without its markers.
function conversionFailureDetail(
  result /*: Readonly<{error?: ?Error, signal: ?string, status: ?number, stderr: string, ...}> */,
) /*: string */ {
  if (result.error != null) {
    return result.signal != null
      ? `xcodebuild did not finish within ${CONVERSION_TIMEOUT_MS / 1000} seconds`
      : result.error.message;
  }
  const stderr = result.stderr
    .split('\n')
    .filter(line => !NSLOG_LINE.test(line))
    .map(line => line.replace(/\b(error|warning):\s*/g, '').trim())
    .filter(line => line !== '')
    .join(' ');
  return stderr !== ''
    ? stderr
    : `xcodebuild exited with ${String(result.status)}`;
}

/**
 * The project in `project.pbxproj` syntax, whichever file `xcodeprojPath`
 * stores it in. A `project.xcproj` project (Xcode 27.2) is converted by
 * `xcodebuild` in a temporary copy: target UUIDs are the ones Xcode shows, and
 * every other object UUID is new on each call. Throws when there is no project
 * file or Xcode cannot convert it, with Xcode's reason.
 */
function readPbxprojText(xcodeprojPath /*: string */) /*: string */ {
  if (!usesXcprojFormat(xcodeprojPath)) {
    return fs.readFileSync(path.join(xcodeprojPath, PBXPROJ_FILE), 'utf8');
  }
  const tmpDir = fs.mkdtempSync(path.join(os.tmpdir(), 'rn-spm-xcproj-'));
  try {
    const copyPath = path.join(tmpDir, path.basename(xcodeprojPath));
    fs.mkdirSync(copyPath);
    fs.copyFileSync(
      path.join(xcodeprojPath, XCPROJ_FILE),
      path.join(copyPath, XCPROJ_FILE),
    );
    const result = spawnSync(
      'xcodebuild',
      ['-project', copyPath, '-convert-project', 'pbxproj'],
      {
        encoding: 'utf8',
        stdio: ['ignore', 'ignore', 'pipe'],
        timeout: CONVERSION_TIMEOUT_MS,
      },
    );
    if (result.error != null || result.status !== 0) {
      throw new Error(
        `could not convert ${path.basename(xcodeprojPath)}/${XCPROJ_FILE}: ${conversionFailureDetail(result)}`,
      );
    }
    return fs.readFileSync(path.join(copyPath, PBXPROJ_FILE), 'utf8');
  } finally {
    fs.rmSync(tmpDir, {recursive: true, force: true});
  }
}

module.exports = {
  readPbxprojText,
  usesXcprojFormat,
};
