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

const {execFileSync} = require('node:child_process');
const fs = require('node:fs');
const os = require('node:os');
const path = require('node:path');

const PBXPROJ_FILE = 'project.pbxproj';
const XCPROJ_FILE = 'project.xcproj';

function usesXcprojFormat(xcodeprojPath /*: string */) /*: boolean */ {
  return fs.existsSync(path.join(xcodeprojPath, XCPROJ_FILE));
}

/**
 * The project in `project.pbxproj` syntax, whichever file `xcodeprojPath`
 * stores it in. A `project.xcproj` project (Xcode 27.2) is converted by
 * `xcodebuild` in a temporary copy: target UUIDs are the ones Xcode shows, and
 * every other object UUID is new on each call. Throws when there is no project
 * file or Xcode cannot convert it.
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
    execFileSync(
      'xcodebuild',
      ['-project', copyPath, '-convert-project', 'pbxproj'],
      {stdio: 'ignore'},
    );
    return fs.readFileSync(path.join(copyPath, PBXPROJ_FILE), 'utf8');
  } finally {
    fs.rmSync(tmpDir, {recursive: true, force: true});
  }
}

module.exports = {
  readPbxprojText,
  usesXcprojFormat,
};
