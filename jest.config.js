/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @check-jsdoc
 * @flow strict
 * @format
 */

'use strict';

// $FlowFixMe[cannot-resolve-module]
// $FlowFixMe[untyped-import]
const {defaults} = require('jest-config');

const PODS_LOCATIONS = [
  'packages/rn-tester/Pods',
  'private/helloworld/ios/Pods',
];

module.exports = {
  transform: {
    '^.+\\.(bmp|gif|jpg|jpeg|mp4|png|psd|svg|webp)$':
      '<rootDir>/packages/jest-preset/jest/assetFileTransformer.js',
    '.*': './jest/preprocessor.js',
  },
  resolver: './packages/jest-preset/jest/resolver.js',
  moduleNameMapper: {
    // `resolver.js` strips `exports`, so alias these subpaths to their `src/` impl.
    '^react-native/react-private-interface$':
      '<rootDir>/packages/react-native/src/react-private-interface.js',
    '^react-native/setup-env$':
      '<rootDir>/packages/react-native/src/setup-env.js',
    '^react-native/unstable-internals-do-not-use$':
      '<rootDir>/packages/react-native/src/unstable-internals-do-not-use.js',
  },
  setupFiles: ['./packages/jest-preset/jest/local-setup.js'],
  fakeTimers: {
    enableGlobally: true,
    legacyFakeTimers: false,
  },
  snapshotFormat: {
    escapeString: true,
    printBasicPrototype: true,
  },
  // This allows running Meta-internal tests with the `-test.fb.js` suffix.
  testRegex: '/__tests__/.*-test(\\.fb)?\\.js$',
  /** @type {ReadonlyArray<string>} */
  testPathIgnorePatterns: [
    '/node_modules/',
    '<rootDir>/packages/react-native/sdks',
    '<rootDir>/packages/react-native/Libraries/Renderer',
    '<rootDir>/packages/react-native/sdks/hermes/',
    ...PODS_LOCATIONS,
  ],
  transformIgnorePatterns: ['node_modules/(?!@react-native/)'],
  haste: {
    defaultPlatform: 'ios',
    platforms: ['ios', 'android'],
  },
  /** @type {ReadonlyArray<string>} */
  moduleFileExtensions: ['fb.js', ...defaults.moduleFileExtensions],
  /** @type {ReadonlyArray<string>} */
  modulePathIgnorePatterns: [
    'scripts/.*/__fixtures__/',
    '<rootDir>/packages/react-native/sdks/hermes/',
    ...PODS_LOCATIONS,
  ],
  unmockedModulePathPatterns: [
    'node_modules/react/',
    'packages/react-native/Libraries/Renderer',
    'promise',
    'source-map',
    'fastpath',
    'denodeify',
  ],
  testEnvironment: 'node',
  collectCoverageFrom: [
    'packages/react-native/Libraries/**/*.js',
    'packages/react-native/src/**/*.js',
  ],
  coveragePathIgnorePatterns: [
    '/__tests__/',
    '/vendor/',
    '<rootDir>/packages/react-native/Libraries/react-native/',
  ],
};
