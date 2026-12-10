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

// `xcodebuild` is faked so the tests need no Xcode: it records the project it
// was given, then converts it to mockConvertedPbxproj, or returns
// mockFailure when that is set.
const mockConversions = [];
let mockConvertedPbxproj = null;
let mockFailure = null;
jest.mock('node:child_process', () => {
  const actual = jest.requireActual('node:child_process');
  const mockFs = require('node:fs');
  const mockPath = require('node:path');
  return {
    ...actual,
    spawnSync: (command, args, options) => {
      if (command !== 'xcodebuild') {
        return actual.spawnSync(command, args, options);
      }
      const projectPath = args[args.indexOf('-project') + 1];
      mockConversions.push({
        args,
        options,
        xcproj: mockFs.readFileSync(
          mockPath.join(projectPath, 'project.xcproj'),
          'utf8',
        ),
      });
      if (mockFailure != null) {
        return {status: null, signal: null, stderr: '', ...mockFailure};
      }
      mockFs.rmSync(mockPath.join(projectPath, 'project.xcproj'));
      mockFs.writeFileSync(
        mockPath.join(projectPath, 'project.pbxproj'),
        mockConvertedPbxproj,
      );
      return {status: 0, signal: null, stderr: ''};
    },
  };
});

const {resolveIosDeploymentTarget} = require('../ios-deployment-target');
const {readPbxprojText} = require('../xcode-project-file');
const {PLAIN_APP, raisedTarget} = require('./pbxproj-variants');
const fs = require('node:fs');
const os = require('node:os');
const path = require('node:path');

const XCPROJ = '{ "targets": [{ "name": "MyApp" }] }\n';

describe('readPbxprojText', () => {
  let appRoot;
  let xcodeprojPath;

  beforeEach(() => {
    appRoot = fs.mkdtempSync(path.join(os.tmpdir(), 'spm-xcproj-'));
    xcodeprojPath = path.join(appRoot, 'MyApp.xcodeproj');
    fs.mkdirSync(xcodeprojPath);
    mockConversions.length = 0;
    mockConvertedPbxproj = PLAIN_APP;
    mockFailure = null;
  });

  afterEach(() => {
    fs.rmSync(appRoot, {recursive: true, force: true});
  });

  function writeXcproj() {
    fs.writeFileSync(path.join(xcodeprojPath, 'project.xcproj'), XCPROJ);
  }

  function conversion() {
    expect(mockConversions).toHaveLength(1);
    const [flag, copyPath, ...rest] = mockConversions[0].args;
    expect([flag, ...rest]).toEqual([
      '-project',
      '-convert-project',
      'pbxproj',
    ]);
    return {...mockConversions[0], copyPath};
  }

  test('reads project.pbxproj as stored, without Xcode', () => {
    fs.writeFileSync(path.join(xcodeprojPath, 'project.pbxproj'), PLAIN_APP);

    expect(readPbxprojText(xcodeprojPath)).toBe(PLAIN_APP);
    expect(mockConversions).toEqual([]);
  });

  test('converts project.xcproj in a temporary copy that it removes', () => {
    writeXcproj();

    expect(readPbxprojText(xcodeprojPath)).toBe(PLAIN_APP);

    const {copyPath, xcproj, options} = conversion();
    expect(xcproj).toBe(XCPROJ);
    expect(options.timeout).toBe(30000);
    expect(path.basename(copyPath)).toBe('MyApp.xcodeproj');
    expect(copyPath.startsWith(appRoot)).toBe(false);
    expect(fs.existsSync(path.dirname(copyPath))).toBe(false);
    expect(fs.readdirSync(xcodeprojPath)).toEqual(['project.xcproj']);
    expect(
      fs.readFileSync(path.join(xcodeprojPath, 'project.xcproj'), 'utf8'),
    ).toBe(XCPROJ);
  });

  test('throws with Xcode reason when it cannot convert the project, and removes the copy', () => {
    writeXcproj();
    mockFailure = {
      status: 64,
      stderr:
        "2026-12-14 12:00:00.000 xcodebuild[1:2] Writing error result bundle\nxcodebuild: error: invalid option '-convert-project'\n",
    };

    expect(() => readPbxprojText(xcodeprojPath)).toThrow(
      "could not convert MyApp.xcodeproj/project.xcproj: xcodebuild: invalid option '-convert-project'",
    );
    expect(fs.existsSync(path.dirname(conversion().copyPath))).toBe(false);
  });

  test('throws when Xcode does not finish the conversion in time', () => {
    writeXcproj();
    mockFailure = {
      signal: 'SIGTERM',
      error: new Error('spawnSync xcodebuild ETIMEDOUT'),
    };

    expect(() => readPbxprojText(xcodeprojPath)).toThrow(
      'could not convert MyApp.xcodeproj/project.xcproj: xcodebuild did not finish within 30 seconds',
    );
  });

  test('throws when the directory holds both project files, which Xcode refuses to open', () => {
    writeXcproj();
    fs.writeFileSync(path.join(xcodeprojPath, 'project.pbxproj'), PLAIN_APP);

    expect(() => readPbxprojText(xcodeprojPath)).toThrow(
      'MyApp.xcodeproj holds both project.xcproj and project.pbxproj, so Xcode cannot open it.',
    );
    expect(mockConversions).toEqual([]);
  });

  test('throws when the directory holds no project file', () => {
    expect(() => readPbxprojText(xcodeprojPath)).toThrow('ENOENT');
  });

  describe('resolveIosDeploymentTarget', () => {
    test('reads the app value of a project.xcproj project', () => {
      writeXcproj();
      mockConvertedPbxproj = raisedTarget('16.4');

      expect(resolveIosDeploymentTarget({xcodeprojPath})).toEqual({
        version: '16.4',
        error: null,
      });
    });

    test('returns the reason when Xcode cannot convert the project', () => {
      writeXcproj();
      mockFailure = {status: 1, stderr: 'xcodebuild: error: no license\n'};

      expect(resolveIosDeploymentTarget({xcodeprojPath})).toEqual({
        version: null,
        error:
          'could not convert MyApp.xcodeproj/project.xcproj: xcodebuild: no license',
      });
    });
  });
});
