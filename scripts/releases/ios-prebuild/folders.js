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

const fs = require('node:fs');
const path = require('node:path');
const util = require('node:util');

const exec = util.promisify(require('node:child_process').exec);

/**
 * Removes and recreates the given folder
 *
 * @type {(folder: string) => Promise<void>}
 */
async function cleanFolder(folder) {
  console.log('✅ Preparing build folder...');
  // Remove the build folder if it already exists
  await exec(`rm -rf ${folder}`);
  // Create the build folder
  await exec(`mkdir -p ${folder}`);
}

/**
 * Reads all files recursively in the fiven dir
 *
 * @type {(dirPath: string, arrayOfFiles?: string[]) => string[]}
 */
function getAllFilesRecursively(dirPath, arrayOfFiles = []) {
  const files = fs.readdirSync(dirPath);

  files.forEach(file => {
    const fullPath = path.join(dirPath, file);
    if (fs.statSync(fullPath).isDirectory()) {
      getAllFilesRecursively(fullPath, arrayOfFiles);
    } else {
      arrayOfFiles.push(fullPath);
    }
  });

  return arrayOfFiles;
}

module.exports = {
  cleanFolder,
  getAllFilesRecursively,
};
