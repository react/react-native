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

// `xcodebuild` is faked so the tests need no Xcode: it converts the project it
// is given to mockConvertedPbxproj, or fails when that is null.
const mockConversions = [];
let mockConvertedPbxproj = null;
jest.mock('node:child_process', () => {
  const actual = jest.requireActual('node:child_process');
  const mockFs = require('node:fs');
  const mockPath = require('node:path');
  return {
    ...actual,
    execFileSync: (command, args, options) => {
      if (command !== 'xcodebuild') {
        return actual.execFileSync(command, args, options);
      }
      mockConversions.push(args);
      if (mockConvertedPbxproj == null) {
        throw new Error('xcodebuild: error: invalid option -convert-project');
      }
      const projectPath = args[args.indexOf('-project') + 1];
      mockFs.rmSync(mockPath.join(projectPath, 'project.xcproj'));
      mockFs.writeFileSync(
        mockPath.join(projectPath, 'project.pbxproj'),
        mockConvertedPbxproj,
      );
      return '';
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
    mockConvertedPbxproj = null;
  });

  afterEach(() => {
    fs.rmSync(appRoot, {recursive: true, force: true});
  });

  function writeXcproj() {
    fs.writeFileSync(path.join(xcodeprojPath, 'project.xcproj'), XCPROJ);
  }

  function conversionCopyPath() {
    expect(mockConversions).toHaveLength(1);
    const [flag, copyPath, ...rest] = mockConversions[0];
    expect([flag, ...rest]).toEqual([
      '-project',
      '-convert-project',
      'pbxproj',
    ]);
    return copyPath;
  }

  test('reads project.pbxproj as stored, without Xcode', () => {
    fs.writeFileSync(path.join(xcodeprojPath, 'project.pbxproj'), PLAIN_APP);

    expect(readPbxprojText(xcodeprojPath)).toBe(PLAIN_APP);
    expect(mockConversions).toEqual([]);
  });

  test('converts project.xcproj in a temporary copy that it removes', () => {
    writeXcproj();
    mockConvertedPbxproj = PLAIN_APP;

    expect(readPbxprojText(xcodeprojPath)).toBe(PLAIN_APP);

    const copyPath = conversionCopyPath();
    expect(path.basename(copyPath)).toBe('MyApp.xcodeproj');
    expect(copyPath.startsWith(appRoot)).toBe(false);
    expect(fs.existsSync(path.dirname(copyPath))).toBe(false);
    expect(fs.readdirSync(xcodeprojPath)).toEqual(['project.xcproj']);
    expect(
      fs.readFileSync(path.join(xcodeprojPath, 'project.xcproj'), 'utf8'),
    ).toBe(XCPROJ);
  });

  test('throws when Xcode cannot convert the project, and removes the copy', () => {
    writeXcproj();

    expect(() => readPbxprojText(xcodeprojPath)).toThrow('-convert-project');
    expect(fs.existsSync(path.dirname(conversionCopyPath()))).toBe(false);
  });

  test('throws when the directory holds no project file', () => {
    expect(() => readPbxprojText(xcodeprojPath)).toThrow('ENOENT');
  });

  describe('resolveIosDeploymentTarget', () => {
    test('reads the app value of a project.xcproj project', () => {
      writeXcproj();
      mockConvertedPbxproj = raisedTarget('16.4');

      expect(resolveIosDeploymentTarget({xcodeprojPath})).toBe('16.4');
    });

    test('returns null when Xcode cannot convert the project', () => {
      writeXcproj();

      expect(resolveIosDeploymentTarget({xcodeprojPath})).toBeNull();
    });
  });
});
