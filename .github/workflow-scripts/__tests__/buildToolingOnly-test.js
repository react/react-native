/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @format
 */

'use strict';

const buildToolingOnly = require('../buildToolingOnly');

const files = (...paths) => paths.map(filename => ({filename}));

describe('buildToolingOnly', () => {
  test('exempts Gradle-only PRs, including the prefab change in #60357', () => {
    expect(
      buildToolingOnly(
        files('packages/react-native/ReactAndroid/build.gradle.kts'),
      ),
    ).toBe('gradle');
    expect(
      buildToolingOnly(
        files(
          'settings.gradle.kts',
          'packages/react-native/gradle.properties',
          'gradle/libs.versions.toml',
          'gradle/wrapper/gradle-wrapper.properties',
        ),
      ),
    ).toBe('gradle');
  });

  test('exempts CocoaPods-only PRs', () => {
    expect(
      buildToolingOnly(
        files(
          'packages/rn-tester/Podfile',
          'packages/rn-tester/Podfile.lock',
          'packages/react-native/ReactCommon/yoga/Yoga.podspec',
          'packages/react-native/scripts/cocoapods/fabric.rb',
          'packages/react-native/scripts/react_native_pods.rb',
          'packages/react-native/scripts/react_native_pods_utils/script_phases.sh',
        ),
      ),
    ).toBe('cocoapods');
  });

  test('does not exempt mixed or non-build changes', () => {
    expect(
      buildToolingOnly(
        files(
          'packages/react-native/ReactAndroid/build.gradle.kts',
          'packages/react-native/ReactAndroid/src/main/java/Module.java',
        ),
      ),
    ).toBeNull();
    expect(
      buildToolingOnly(
        files('packages/react-native/React-Core.podspec', 'build.gradle'),
      ),
    ).toBeNull();
    expect(
      buildToolingOnly(files('.github/workflows/test-all.yml')),
    ).toBeNull();
    expect(
      buildToolingOnly(
        files('packages/gradle-plugin/src/main/kotlin/Plugin.kt'),
      ),
    ).toBeNull();
  });

  test('does not exempt a rename from a non-build file', () => {
    expect(
      buildToolingOnly([
        {filename: 'build.gradle.kts', previous_filename: 'source.kt'},
      ]),
    ).toBeNull();
  });

  test('does not trust empty or capped file lists', () => {
    expect(buildToolingOnly([])).toBeNull();
    expect(
      buildToolingOnly(Array(3000).fill({filename: 'build.gradle'})),
    ).toBeNull();
  });

  test('an explicit high-risk label overrides the exemption', () => {
    expect(
      buildToolingOnly(files('build.gradle.kts'), [{name: 'high-risk'}]),
    ).toBeNull();
  });
});
