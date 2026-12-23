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

const {createLogger} = require('./utils');
const crypto = require('node:crypto');
const fs = require('node:fs');
const path = require('node:path');

const perfettoLog = createLogger('Perfetto');

// The Perfetto SDK version React Native's Perfetto integration builds against.
const PERFETTO_VERSION = 'v46.0';
/** @type {ReadonlyArray<{name: string, sha256: string}>} */
const SDK_FILES = [
  {
    name: 'perfetto.h',
    sha256: 'f27d9f53e6ae6a9562d7002f3ee82e03060f10a3383b63adc07cba936854895c',
  },
  {
    name: 'perfetto.cc',
    sha256: '394915dd1e60258b13e559614017121ace6efb61186817d7832d441908456401',
  },
];

/** @type {() => boolean} */
function isPerfettoEnabled() {
  return process.env.RCT_ENABLE_PERFETTO === '1';
}

/** @type {(contents: Buffer) => string} */
function sha256(contents) {
  return crypto.createHash('sha256').update(contents).digest('hex');
}

/** @type {(sdkPath: string) => boolean} */
function isSdkDownloaded(sdkPath) {
  return SDK_FILES.every(({name, sha256: expected}) => {
    const file = path.join(sdkPath, name);
    return fs.existsSync(file) && sha256(fs.readFileSync(file)) === expected;
  });
}

/**
 * Downloads the Perfetto SDK amalgamation into `.build/artifacts/perfetto/sdk`,
 * where Package.swift compiles it into React when RCT_ENABLE_PERFETTO=1.
 *
 * @type {(buildFolder: string) => Promise<string>}
 */
async function preparePerfettoArtifactsAsync(buildFolder) {
  const sdkPath = path.join(buildFolder, 'artifacts', 'perfetto', 'sdk');
  if (isSdkDownloaded(sdkPath)) {
    perfettoLog(`Perfetto SDK ${PERFETTO_VERSION} already downloaded`);
    return sdkPath;
  }

  fs.rmSync(sdkPath, {recursive: true, force: true});
  fs.mkdirSync(sdkPath, {recursive: true});
  for (const {name, sha256: expected} of SDK_FILES) {
    const url = `https://raw.githubusercontent.com/google/perfetto/${PERFETTO_VERSION}/sdk/${name}`;
    perfettoLog(`Downloading ${url}`);
    const response = await fetch(url);
    if (!response.ok) {
      throw new Error(
        `Failed to download ${url}: ${response.status} ${response.statusText}`,
      );
    }
    const contents = Buffer.from(await response.arrayBuffer());
    if (sha256(contents) !== expected) {
      throw new Error(`${url} does not match its expected SHA-256 checksum`);
    }
    fs.writeFileSync(path.join(sdkPath, name), contents);
  }
  return sdkPath;
}

module.exports = {
  isPerfettoEnabled,
  preparePerfettoArtifactsAsync,
};
