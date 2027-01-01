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

/** @typedef {import('./utils/dotslash-utils').DotSlashHttpProvider} DotSlashHttpProvider */
/** @typedef {import('./utils/dotslash-utils').DotSlashProvider} DotSlashProvider */
/** @typedef {import('./utils/dotslash-utils').DotSlashArtifactInfo} DotSlashArtifactInfo */

const {REPO_ROOT} = require('../shared/consts');
const {getWithCurl} = require('./utils/curl-utils');
const {
  dangerouslyResignGeneratedFile,
  isHttpProvider,
  processDotSlashFileInPlace,
  validateAndParseDotSlashFile,
  validateDotSlashArtifactData,
} = require('./utils/dotslash-utils');
const {diff: jestDiff} = require('jest-diff');
const path = require('node:path');
const {parseArgs} = require('node:util');

const FIRST_PARTY_DOTSLASH_FILES = [
  'packages/debugger-shell/bin/react-native-devtools',
];

async function main() {
  const {
    positionals: [version],
    values: {help},
  } = parseArgs({
    allowPositionals: true,
    /** @type {{[key: string]: util$ParseArgsOption}} */
    options: {
      help: {type: 'boolean'},
    },
  });

  if (help) {
    console.log(`
  Usage: node ./scripts/releases/write-dotslash-release-asset-urls.js <version>

  Inserts references to release assets URLs into first-party DotSlash files in
  the repo, in preparation for publishing a new release and uploading the
  assets (which happens in a separate step).
`);
    return;
  }

  if (version == null) {
    throw new Error('Missing version argument');
  }

  await writeReleaseAssetUrlsToDotSlashFiles(version);
}

/** @type {(version: string) => Promise<void>} */
async function writeReleaseAssetUrlsToDotSlashFiles(version) {
  const releaseTag = version.startsWith('v') ? version : `v${version}`;
  for (const filename of FIRST_PARTY_DOTSLASH_FILES) {
    await writeReleaseAssetUrlsToDotSlashFile({
      filename,
      releaseTag,
    });
  }
}

/** @type {({filename: string, releaseTag: string}) => Promise<void>} */
async function writeReleaseAssetUrlsToDotSlashFile({filename, releaseTag}) {
  const fullPath = path.resolve(REPO_ROOT, filename);
  console.log(`Updating ${filename}...`);
  await processDotSlashFileInPlace(
    fullPath,
    async (originalProviders, suggestedFilename, artifactInfo) => {
      const updatedProviders = await updateAndVerifyProviders({
        providers: originalProviders,
        suggestedFilename,
        artifactInfo,
        releaseTag,
      });
      console.log(
        'Providers:\n',
        diffProviderArrays(originalProviders, updatedProviders),
      );
      return updatedProviders;
    },
  );
  await dangerouslyResignGeneratedFile(fullPath);
  await validateAndParseDotSlashFile(fullPath);
}

/**
 * @type {(args: {
 *   providers: ReadonlyArray<DotSlashProvider>,
 *   suggestedFilename: string,
 *   artifactInfo: DotSlashArtifactInfo,
 *   releaseTag: string,
 * }) => Promise<Array<DotSlashProvider>>}
 */
async function updateAndVerifyProviders({
  providers: providersArg,
  suggestedFilename,
  artifactInfo,
  releaseTag,
}) {
  const providers = providersArg.filter(
    provider => !isPreviousReleaseAssetProvider(provider),
  );
  const upstreamHttpProviders = providers.filter(isHttpProvider);
  if (upstreamHttpProviders.length === 0) {
    throw new Error(
      'No upstream HTTP providers found for asset: ' + suggestedFilename,
    );
  }
  for (const provider of upstreamHttpProviders) {
    console.log(`Downloading from ${provider.url} for integrity validation...`);
    const {data} = await getWithCurl(provider.url);
    await validateDotSlashArtifactData(data, artifactInfo);
  }
  providers.unshift(
    createReleaseAssetProvider({
      releaseTag,
      suggestedFilename,
    }),
  );
  return providers;
}

/** @type {(provider: DotSlashProvider) => boolean} */
function isPreviousReleaseAssetProvider(provider) {
  return (
    isHttpProvider(provider) &&
    provider.url.startsWith(
      'https://github.com/facebook/react-native/releases/download/',
    )
  );
}

/** @type {(args: {releaseTag: string, suggestedFilename: string}) => DotSlashProvider} */
function createReleaseAssetProvider({releaseTag, suggestedFilename}) {
  return {
    url: `https://github.com/facebook/react-native/releases/download/${encodeURIComponent(releaseTag)}/${encodeURIComponent(suggestedFilename)}`,
  };
}

/** @type {(original: ReadonlyArray<DotSlashProvider>, updated: ReadonlyArray<DotSlashProvider>) => string | null} */
function diffProviderArrays(original, updated) {
  return jestDiff(original, updated, {
    aAnnotation: 'Original',
    bAnnotation: 'Updated',
  });
}

module.exports = {
  FIRST_PARTY_DOTSLASH_FILES,
  writeReleaseAssetUrlsToDotSlashFiles,
  writeReleaseAssetUrlsToDotSlashFile,
};

if (require.main === module) {
  void main();
}
