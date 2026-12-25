/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @check-jsdoc
 * @flow
 * @format
 */

const {
  generateFBReactNativeSpecIOS,
} = require('../codegen/generate-artifacts-executor/generateFBReactNativeSpecIOS');
const {prepareHermesArtifactsAsync} = require('./hermes');
const {
  INTERNAL_HEADER_SOURCES,
  PREBUILD_CODEGEN_HEADER_SOURCE,
  walkHeaderFolders,
} = require('./internal-headers');
const {
  isPerfettoEnabled,
  preparePerfettoArtifactsAsync,
} = require('./perfetto');
const {
  prepareReactNativeDependenciesArtifactsAsync,
} = require('./reactNativeDependencies');
const {createFolderIfNotExists, createLogger} = require('./utils');
const {execSync} = require('node:child_process');
const fs = require('node:fs');
const path = require('node:path');

/** @type {(root: string, buildFolder: string, currentVersion: string, buildType: import('./types').BuildFlavor) => Promise<void>} */
async function setup(root, buildFolder, currentVersion, buildType) {
  // First of all, let's run codegen to make sure that we have the FBreactNativeSpec files in the prebuilds
  generateFBReactNativeSpecIOS('.');

  const prebuildLog = createLogger('prebuild');
  createFolderIfNotExists(buildFolder);

  // Create the hard links folder
  const linksFolder = path.resolve(buildFolder, 'headers');
  createFolderIfNotExists(linksFolder);

  // HERMES ARTIFACTS
  await prepareHermesArtifactsAsync(currentVersion, buildType);

  await prepareReactNativeDependenciesArtifactsAsync(currentVersion, buildType);

  if (isPerfettoEnabled()) {
    await preparePerfettoArtifactsAsync(buildFolder);
  }

  // CODEGEN
  const codegenPath = path.join(root, '.build/codegen');
  createFolderIfNotExists(codegenPath);

  const command = `node scripts/generate-codegen-artifacts -p "${root}" -o "${codegenPath}"  -t ios`;
  execSync(command, {stdio: 'inherit'});

  // LINKING
  prebuildLog('Linking header files...');
  linkInternalHeaders(root, linksFolder, prebuildLog);
}

/**
 * Hard links the internal header tree, plus the app-wide codegen the prebuild
 * generates, into `linksFolder`.
 *
 * @type {(root: string, linksFolder: string, log: (message: string) => void) => void}
 */
function linkInternalHeaders(root, linksFolder, log) {
  const link = createHeaderLinker(root, linksFolder, log);
  for (const {source, namespace} of [
    ...INTERNAL_HEADER_SOURCES,
    PREBUILD_CODEGEN_HEADER_SOURCE,
  ]) {
    link(source, namespace);
  }
}

/** @type {(filePath: string) => fs.Stats | null | undefined} */
function lstatSyncIfExists(filePath) {
  try {
    return fs.lstatSync(filePath);
  } catch (e) {
    if (e.code === 'ENOENT') {
      return null;
    }
    throw e;
  }
}

/**
 * Builds the staging function for one prebuild pass: it hard links the header
 * files of a source folder into the prebuild's flat include tree, recursing
 * into subfolders. A folder without any header file directly in it contributes
 * nothing but is still traversed.
 *
 * @type {(root: string, linksFolder: string, log: (message: string) => void) => (fromPath: string, includePath?: string | null | undefined) => void}
 */
function createHeaderLinker(root, linksFolder, log) {
  // Several call sites flatten distinct source folders onto one target folder,
  // and a few of those collide on a basename. The first source staged in a pass
  // owns the target; the compiler has been seeing that header all along.
  /** @type {Set<string>} */
  const claimed = new Set();

  return (fromPath, includePath) =>
    walkHeaderFolders(root, fromPath, includePath, folder => {
      const target = path.resolve(linksFolder, folder.target);
      createFolderIfNotExists(target);

      let linkedFiles = 0;
      for (const header of folder.headers) {
        const sourceFile = path.join(folder.source, header);
        const targetFile = path.join(target, header);
        if (claimed.has(targetFile)) {
          continue;
        }
        try {
          // `git checkout` replaces a header by renaming a new file over it,
          // so the source gets a new inode and a link staged earlier keeps
          // serving the old contents. Anything that is not the source inode
          // is stale.
          const staged = lstatSyncIfExists(targetFile);
          if (staged != null) {
            const sourceStat = fs.statSync(sourceFile);
            if (
              staged.dev === sourceStat.dev &&
              staged.ino === sourceStat.ino
            ) {
              claimed.add(targetFile);
              continue;
            }
            fs.unlinkSync(targetFile);
          }
          fs.linkSync(sourceFile, targetFile);
          claimed.add(targetFile);
          linkedFiles++;
        } catch (e) {
          console.error(
            `Failed to create link for ${sourceFile} to ${targetFile}: ${e}`,
          );
        }
      }

      if (linkedFiles > 0) {
        log(
          `Linked ${path.relative(root, folder.source)} → ${path.relative(root, target)}`,
        );
      }
    });
}

module.exports = {
  createHeaderLinker,
  linkInternalHeaders,
  setup,
};
