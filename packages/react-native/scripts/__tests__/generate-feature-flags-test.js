/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @format
 */

import type {
  CommonFeatureFlagConfig,
  GeneratorConfig,
} from '../featureflags/types';

import generateFiles from '../featureflags/generateFiles';
import fs from 'node:fs';
import os from 'node:os';
import path from 'node:path';

const flag: CommonFeatureFlagConfig<> = {
  defaultValue: false,
  metadata: {
    purpose: 'operational',
    description: 'Test flag',
    expectedReleaseValue: true,
  },
  ossReleaseStage: 'none',
};

describe('feature flag generation', () => {
  let root: string;
  let config: GeneratorConfig;

  beforeEach(() => {
    root = fs.mkdtempSync(path.join(os.tmpdir(), 'rn-featureflags-'));
    config = {
      jsPath: path.join(root, 'js'),
      commonCxxPath: path.join(root, 'common'),
      commonNativeModuleCxxPath: path.join(root, 'module'),
      androidPath: path.join(root, 'android'),
      androidJniPath: path.join(root, 'jni'),
      featureFlagDefinitions: {
        common: {
          sharedFlag: flag,
          nativeOnlyFlag: {...flag, skipJSAPI: true},
        },
        jsOnly: {},
      },
    };
  });

  afterEach(() => {
    fs.rmSync(root, {recursive: true, force: true});
  });

  it('omits only the JavaScript API for a native-only flag', () => {
    generateFiles(config, {verifyUnchanged: false});
    for (const file of [
      'js/ReactNativeFeatureFlags.js',
      'js/specs/NativeReactNativeFeatureFlags.js',
      'module/NativeReactNativeFeatureFlags.h',
      'module/NativeReactNativeFeatureFlags.cpp',
    ]) {
      const output = fs.readFileSync(path.join(root, file), 'utf8');
      expect(output).toContain('sharedFlag');
      expect(output).not.toContain('nativeOnlyFlag');
    }
    for (const file of [
      'common/ReactNativeFeatureFlags.h',
      'android/ReactNativeFeatureFlags.kt',
      'jni/JReactNativeFeatureFlagsCxxInterop.cpp',
    ]) {
      const output = fs.readFileSync(path.join(root, file), 'utf8');
      expect(output).toContain('sharedFlag');
      expect(output).toContain('nativeOnlyFlag');
    }
  });

  it('rejects a flag with neither a native nor a JavaScript API', () => {
    expect(() =>
      generateFiles(
        {
          ...config,
          featureFlagDefinitions: {
            common: {
              invalidFlag: {...flag, skipJSAPI: true, skipNativeAPI: true},
            },
            jsOnly: {},
          },
        },
        {verifyUnchanged: false},
      ),
    ).toThrow('invalidFlag cannot skip both the native and JavaScript APIs');
  });
});
