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

jest.mock('../../Utilities/Platform', () => ({
  OS: 'android',
  select: spec => spec.android ?? spec.native ?? spec.default,
}));
jest.unmock('../UIManager');

describe('UIManager', () => {
  it('preserves lazy ViewManager getters when composing the Bridgeless implementation', () => {
    const originalBridgelessValue = global.RN$Bridgeless;
    const originalGetConstants = global.RN$LegacyInterop_UIManager_getConstants;
    const originalGetConstantsForViewManager =
      global.RN$LegacyInterop_UIManager_getConstantsForViewManager;
    const originalGetDefaultEventTypes =
      global.RN$LegacyInterop_UIManager_getDefaultEventTypes;
    const viewManagerConfig = {Commands: {focus: 1}};
    const getConstants = jest.fn(() => ({
      LazyViewManagersEnabled: true,
      ViewManagerNames: ['RCTTestView'],
    }));
    const getConstantsForViewManager = jest.fn(() => viewManagerConfig);

    jest.resetModules();
    try {
      // $FlowExpectedError[cannot-write]
      global.RN$Bridgeless = true;
      global.RN$LegacyInterop_UIManager_getConstants = getConstants;
      global.RN$LegacyInterop_UIManager_getConstantsForViewManager =
        getConstantsForViewManager;
      global.RN$LegacyInterop_UIManager_getDefaultEventTypes = jest.fn(
        () => ({}),
      );

      const UIManager = require('../UIManager').default;

      expect(getConstants).toHaveBeenCalledTimes(1);
      expect(getConstantsForViewManager).not.toHaveBeenCalled();
      expect(
        Object.getOwnPropertyDescriptor(UIManager, 'RCTTestView'),
      ).toBeDefined();
      expect(Object.keys(UIManager)).toContain('RCTTestView');

      expect(Reflect.get(UIManager, 'RCTTestView')).toBe(viewManagerConfig);
      expect(Reflect.get(UIManager, 'RCTTestView')).toBe(viewManagerConfig);
      expect(getConstantsForViewManager).toHaveBeenCalledTimes(1);
    } finally {
      // $FlowExpectedError[cannot-write]
      global.RN$Bridgeless = originalBridgelessValue;
      global.RN$LegacyInterop_UIManager_getConstants = originalGetConstants;
      global.RN$LegacyInterop_UIManager_getConstantsForViewManager =
        originalGetConstantsForViewManager;
      global.RN$LegacyInterop_UIManager_getDefaultEventTypes =
        originalGetDefaultEventTypes;
      jest.resetModules();
    }
  });

  it('builds the view configs of eager ViewManagers on first use', () => {
    const originalBridgelessValue = global.RN$Bridgeless;
    const originalGetConstants = global.RN$LegacyInterop_UIManager_getConstants;
    const originalGetConstantsForViewManager =
      global.RN$LegacyInterop_UIManager_getConstantsForViewManager;
    const originalGetDefaultEventTypes =
      global.RN$LegacyInterop_UIManager_getDefaultEventTypes;
    const viewManagerConfigs: {[viewManagerName: string]: {...}} = {
      RCTEagerView: {NativeProps: {eagerProp: 'boolean'}},
      RCTOtherEagerView: {NativeProps: {otherProp: 'number'}},
      RCTLazyView: {NativeProps: {lazyProp: 'string'}},
    };
    const getConstants = jest.fn(() => ({
      genericBubblingEventTypes: {},
      EagerViewManagerNames: ['RCTEagerView', 'RCTOtherEagerView'],
      ViewManagerNames: ['RCTLazyView'],
      LazyViewManagersEnabled: true,
    }));
    const getConstantsForViewManager = jest.fn(
      (name: string) => viewManagerConfigs[name],
    );

    jest.resetModules();
    try {
      // $FlowExpectedError[cannot-write]
      global.RN$Bridgeless = true;
      global.RN$LegacyInterop_UIManager_getConstants = getConstants;
      global.RN$LegacyInterop_UIManager_getConstantsForViewManager =
        getConstantsForViewManager;
      global.RN$LegacyInterop_UIManager_getDefaultEventTypes = jest.fn(
        () => ({}),
      );

      const UIManager = require('../UIManager').default;
      const constants = UIManager.getConstants();

      expect(getConstants).toHaveBeenCalledTimes(1);
      expect(getConstantsForViewManager).not.toHaveBeenCalled();
      expect(Object.keys(constants)).toEqual([
        'genericBubblingEventTypes',
        'ViewManagerNames',
        'LazyViewManagersEnabled',
        'RCTEagerView',
        'RCTOtherEagerView',
      ]);
      expect(Object.keys(UIManager)).toEqual(
        expect.arrayContaining([
          'RCTEagerView',
          'RCTOtherEagerView',
          'RCTLazyView',
        ]),
      );
      expect(Object.keys(UIManager)).not.toContain('EagerViewManagerNames');

      // Read through getViewManagerConfig first.
      expect(UIManager.getViewManagerConfig('RCTEagerView')).toBe(
        viewManagerConfigs.RCTEagerView,
      );
      expect(constants.RCTEagerView).toBe(viewManagerConfigs.RCTEagerView);
      expect(Reflect.get(UIManager, 'RCTEagerView')).toBe(
        viewManagerConfigs.RCTEagerView,
      );

      // Read through the UIManager property first.
      expect(Reflect.get(UIManager, 'RCTOtherEagerView')).toBe(
        viewManagerConfigs.RCTOtherEagerView,
      );
      expect(UIManager.getViewManagerConfig('RCTOtherEagerView')).toBe(
        viewManagerConfigs.RCTOtherEagerView,
      );
      expect(constants.RCTOtherEagerView).toBe(
        viewManagerConfigs.RCTOtherEagerView,
      );

      expect(getConstantsForViewManager).toHaveBeenCalledTimes(2);
      expect(getConstantsForViewManager).toHaveBeenCalledWith('RCTEagerView');
      expect(getConstantsForViewManager).toHaveBeenCalledWith(
        'RCTOtherEagerView',
      );
    } finally {
      // $FlowExpectedError[cannot-write]
      global.RN$Bridgeless = originalBridgelessValue;
      global.RN$LegacyInterop_UIManager_getConstants = originalGetConstants;
      global.RN$LegacyInterop_UIManager_getConstantsForViewManager =
        originalGetConstantsForViewManager;
      global.RN$LegacyInterop_UIManager_getDefaultEventTypes =
        originalGetDefaultEventTypes;
      jest.resetModules();
    }
  });
});
