/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @check-jsdoc
 * @flow strict-local
 * @format
 */

'use strict';

const spawnAsync = require('@expo/spawn-async');
const {promises: fs} = require('node:fs');
const os = require('node:os');
const path = require('node:path');

/** @type {(url: string) => Promise<{data: Buffer, contentType?: string}>} */
async function getWithCurl(url) {
  const tempDir = await fs.mkdtemp(path.join(os.tmpdir(), 'get-with-curl-'));
  const tempFile = path.join(tempDir, 'data');
  try {
    const {
      output: [curlStdout],
    } = await spawnAsync(
      'curl',
      [
        '--silent',
        '--location',
        '--proto',
        '=http,https',
        '--proto-redir',
        '=http,https',
        '--output',
        tempFile,
        '--write-out',
        '%{content_type}',
        '--fail',
        '--',
        url,
      ],
      {encoding: 'utf8', stdio: ['ignore', 'pipe', 'pipe']},
    );
    const data = await fs.readFile(tempFile);
    const contentType = curlStdout.trim();
    if (contentType === '') {
      return {data};
    }
    return {data, contentType};
  } finally {
    await fs.rm(tempDir, {recursive: true, force: true});
  }
}

/** @type {() => RegExp} */
function getTempDirPatternForTests() {
  return new RegExp(
    escapeRegex(path.join(os.tmpdir(), 'get-with-curl-')) +
      '.[^\\s' +
      escapeRegex(path.sep) +
      ']+',
    'g',
  );
}

/** @type {(str: string) => string} */
function escapeRegex(str) {
  return str.replace(/[-[\]\\/{}()*+?.^$|]/g, '\\$&');
}

module.exports = {
  getWithCurl,
  getTempDirPatternForTests,
};
