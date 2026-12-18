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

const {
  generatePackageSwift,
} = require('../generate-artifacts-executor/generatePackageSwift');
const fs = require('node:fs');
const os = require('node:os');
const path = require('node:path');

const reactNativePath = path.join(__dirname, '../../..');
const spmTemplate = fs.readFileSync(
  path.join(__dirname, '../templates/Package.swift.spm-template'),
  'utf8',
);

describe('generatePackageSwift', () => {
  let projectRoot;
  let outputDir;
  let packageSwift;

  beforeEach(() => {
    projectRoot = fs.mkdtempSync(path.join(os.tmpdir(), 'codegen-pkg-'));
    outputDir = path.join(projectRoot, 'build', 'generated', 'ios');
    packageSwift = path.join(outputDir, 'Package.swift');
  });

  afterEach(() => {
    fs.rmSync(projectRoot, {recursive: true, force: true});
  });

  it('writes the CocoaPods Package.swift when none exists', () => {
    generatePackageSwift(projectRoot, outputDir, reactNativePath);

    const written = fs.readFileSync(packageSwift, 'utf8');
    expect(written).toContain('import PackageDescription');
    expect(written).not.toBe(spmTemplate);
  });

  it('replaces an outdated CocoaPods Package.swift', () => {
    fs.mkdirSync(outputDir, {recursive: true});
    fs.writeFileSync(packageSwift, '// outdated\n');

    generatePackageSwift(projectRoot, outputDir, reactNativePath);

    expect(fs.readFileSync(packageSwift, 'utf8')).toContain(
      'import PackageDescription',
    );
  });

  // An open Xcode can resolve packages at any moment. Swapping the SwiftPM
  // manifest for the CocoaPods one, even briefly, lets Xcode cache a broken
  // package graph that survives later builds.
  it('keeps the SwiftPM Package.swift installed by the SwiftPM scripts', () => {
    fs.mkdirSync(outputDir, {recursive: true});
    fs.writeFileSync(packageSwift, spmTemplate);

    generatePackageSwift(projectRoot, outputDir, reactNativePath);

    expect(fs.readFileSync(packageSwift, 'utf8')).toBe(spmTemplate);
  });
});
