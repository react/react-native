/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @format
 */

describe('react-private-interface', () => {
  it('replaces a lazy property with its value on first read', () => {
    const reactPrivateInterface = require('../react-private-interface');
    const {
      create,
    } = require('../../Libraries/ReactNative/ReactFabricPublicInstance/ReactNativeAttributePayload');

    expect(reactPrivateInterface.createAttributePayload).toBe(create);
    expect(
      Object.getOwnPropertyDescriptor(
        reactPrivateInterface,
        'createAttributePayload',
      )?.value,
    ).toBe(create);
  });

  it('reads fabricUIManager on every access', () => {
    jest.isolateModules(() => {
      let mockFabricUIManager: {} | null = null;
      jest.doMock('../../Libraries/ReactNative/FabricUIManager', () => ({
        getFabricUIManager: () => mockFabricUIManager,
      }));
      const reactPrivateInterface = require('../react-private-interface');

      expect(reactPrivateInterface.fabricUIManager).toBe(null);
      const fabricUIManager = {};
      mockFabricUIManager = fabricUIManager;
      expect(reactPrivateInterface.fabricUIManager).toBe(fabricUIManager);
    });
  });
});
