/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @format
 * @noflow
 */

'use strict';

const {createSwiftPackageFile} = require('../swift-package');
const fs = require('node:fs');
const os = require('node:os');
const path = require('node:path');

describe('createSwiftPackageFile', () => {
  let rootFolder;

  beforeEach(() => {
    rootFolder = fs.mkdtempSync(path.join(os.tmpdir(), 'swift-package-test-'));
    jest.spyOn(console, 'log').mockImplementation(() => {});
  });

  afterEach(() => {
    fs.rmSync(rootFolder, {recursive: true, force: true});
    jest.restoreAllMocks();
  });

  it('blocks NSAssert in Release for C and C++ sources of every dependency', async () => {
    await createSwiftPackageFile(
      'ReactNativeDependencies',
      [
        {
          name: 'SocketRocket',
          files: {sources: []},
          settings: {
            publicHeaderFiles: './include',
            defines: [{name: 'DEFINES_MODULE', value: 'YES'}],
          },
        },
        {
          name: 'fmt',
          files: {sources: []},
          settings: {publicHeaderFiles: './include'},
        },
      ],
      rootFolder,
    );

    const contents = fs.readFileSync(
      path.join(rootFolder, 'Package.swift'),
      'utf8',
    );
    const define =
      '.define("NS_BLOCK_ASSERTIONS", to: "1", .when(configuration: .release))';
    expect(contents.split(define)).toHaveLength(5);
    for (const settings of contents.match(
      /(cSettings|cxxSettings): \[[^\]]*\]/g,
    ) ?? []) {
      expect(settings).toContain(define);
    }
  });
});
