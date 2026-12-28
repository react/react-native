/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @noflow
 * @format
 */

jest.mock('../../../shared/monorepoUtils', () => ({
  getPackages: jest.fn(),
  getReactNativePackage: jest.fn(),
  getWorkspaceRoot: jest.fn(),
  updatePackageJson: jest.fn(),
}));
jest.mock('../npm-utils', () => ({getPackageVersionStrByTag: jest.fn()}));
jest.mock('node:fs', () => ({promises: {writeFile: jest.fn()}}));

const {
  getPackages,
  getReactNativePackage,
  getWorkspaceRoot,
  updatePackageJson,
} = require('../../../shared/monorepoUtils');
const {updateHermesVersionsToPrebuilt} = require('../hermes-utils');
const {getPackageVersionStrByTag} = require('../npm-utils');
const {promises: fs} = require('node:fs');

beforeEach(() => {
  jest.clearAllMocks();
  getPackages.mockResolvedValue({rn: {name: 'react-native'}});
  getWorkspaceRoot.mockResolvedValue({name: 'root'});
  getPackageVersionStrByTag.mockResolvedValue('2.0.0');
});

it.each([
  ['1.2.3', '0.0.0', '1.2.3', false],
  ['1.2.3', '1.0.0', '1.2.3', false],
  [undefined, '1.0.0', '1.0.0', false],
  [undefined, '0.0.0', '2.0.0', true],
])(
  'stamps compiler and runtime consistently (resolved=%s, pin=%s)',
  async (resolved, pin, expected, queriesNpm) => {
    getReactNativePackage.mockResolvedValue({
      packageJson: {dependencies: {'hermes-compiler': pin}},
    });
    await updateHermesVersionsToPrebuilt(resolved);
    expect(getPackageVersionStrByTag).toHaveBeenCalledTimes(queriesNpm ? 1 : 0);
    if (queriesNpm)
      expect(getPackageVersionStrByTag).toHaveBeenCalledWith(
        'hermes-compiler',
        'latest-v1',
      );
    expect(updatePackageJson.mock.calls).toEqual([
      [{name: 'root'}, {'hermes-compiler': expected}],
      [{name: 'react-native'}, {'hermes-compiler': expected}],
    ]);
    expect(fs.writeFile).toHaveBeenCalledWith(
      expect.stringContaining('hermes-engine/version.properties'),
      `HERMES_VERSION_NAME=${expected}\n`,
    );
  },
);
