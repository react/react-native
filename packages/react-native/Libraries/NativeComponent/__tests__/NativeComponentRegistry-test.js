/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @format
 */

import type {PartialViewConfig} from '../../Renderer/shims/ReactNativeTypes';

// The Jest preset replaces this module with a mock.
jest.unmock('../NativeComponentRegistry');

const NAME = 'RCTTestComponent';
const SECOND_NAME = 'RCTSecondTestComponent';

const PARTIAL_VIEW_CONFIG: PartialViewConfig = {
  uiViewClassName: NAME,
  validAttributes: {},
};

const SECOND_PARTIAL_VIEW_CONFIG: PartialViewConfig = {
  uiViewClassName: SECOND_NAME,
  validAttributes: {},
};

const originalBridgeless = global.RN$Bridgeless;
const originalGetConstants = global.RN$LegacyInterop_UIManager_getConstants;
const originalDev = global.__DEV__;

beforeEach(() => {
  jest.resetModules();
});

afterEach(() => {
  jest.restoreAllMocks();
  // $FlowExpectedError[cannot-write]
  global.RN$Bridgeless = originalBridgeless;
  // $FlowExpectedError[cannot-write]
  global.RN$LegacyInterop_UIManager_getConstants = originalGetConstants;
  // $FlowExpectedError[cannot-write]
  global.__DEV__ = originalDev;
});

describe('get with verify', () => {
  function getNativeViewConfigRequests({
    bridgeless,
    dev = true,
    interop,
    names = [NAME],
  }: {
    bridgeless: boolean,
    dev?: boolean,
    interop: boolean,
    names?: ReadonlyArray<string>,
  }): ReadonlyArray<string> {
    // $FlowExpectedError[cannot-write]
    global.__DEV__ = dev;
    // $FlowExpectedError[cannot-write]
    global.RN$Bridgeless = bridgeless;
    // $FlowExpectedError[cannot-write]
    global.RN$LegacyInterop_UIManager_getConstants = interop
      ? () => ({})
      : undefined;
    const getNativeComponentAttributes = jest.fn((name: string) => null);
    jest.doMock(
      '../../ReactNative/getNativeComponentAttributes',
      () => getNativeComponentAttributes,
    );

    const NativeComponentRegistry = require('../NativeComponentRegistry');
    NativeComponentRegistry.setRuntimeConfigProvider(() => ({
      native: false,
      verify: true,
    }));
    const ViewConfigRegistry = require('../../Renderer/shims/ReactNativeViewConfigRegistry');
    for (const componentName of names) {
      const config =
        componentName === SECOND_NAME
          ? SECOND_PARTIAL_VIEW_CONFIG
          : PARTIAL_VIEW_CONFIG;
      NativeComponentRegistry.get<{...}>(componentName, () => config);
      // Reading the registered lazy view config runs verification
      ViewConfigRegistry.get(componentName);
    }

    return getNativeComponentAttributes.mock.calls.map(([name]) => name);
  }

  test('skips verification and warns once in development without the interop binding in bridgeless mode', () => {
    const warnSpy = jest.spyOn(console, 'warn').mockImplementation(() => {});

    expect(
      getNativeViewConfigRequests({
        bridgeless: true,
        interop: false,
        names: [NAME, SECOND_NAME],
      }),
    ).toEqual([]);
    expect(warnSpy).toHaveBeenCalledTimes(1);
    expect(warnSpy).toHaveBeenCalledWith(
      expect.stringContaining('Skipping static view config verification'),
    );
  });

  test('does not warn outside development without the interop binding in bridgeless mode', () => {
    const warnSpy = jest.spyOn(console, 'warn').mockImplementation(() => {});

    expect(
      getNativeViewConfigRequests({
        bridgeless: true,
        dev: false,
        interop: false,
      }),
    ).toEqual([]);
    expect(warnSpy).not.toHaveBeenCalled();
  });

  test('requests the native view config in bridgeless mode with the interop binding', () => {
    const warnSpy = jest.spyOn(console, 'warn').mockImplementation(() => {});

    expect(
      getNativeViewConfigRequests({
        bridgeless: true,
        interop: true,
      }),
    ).toEqual([NAME]);
    expect(warnSpy).not.toHaveBeenCalled();
  });

  test('requests the native view config outside bridgeless mode', () => {
    const warnSpy = jest.spyOn(console, 'warn').mockImplementation(() => {});

    expect(
      getNativeViewConfigRequests({
        bridgeless: false,
        interop: false,
      }),
    ).toEqual([NAME]);
    expect(warnSpy).not.toHaveBeenCalled();
  });
});

describe('getWithFallback_DEPRECATED without a runtime config provider', () => {
  test('finds a component without requesting its view config', () => {
    const getViewManagerConfig = jest.fn((name: string) => null);
    jest.doMock('../../ReactNative/UIManager', () => ({
      getViewManagerConfig,
      hasViewManagerConfig: (name: string) => name === NAME,
    }));

    const NativeComponentRegistry = require('../NativeComponentRegistry');

    expect(
      NativeComponentRegistry.getWithFallback_DEPRECATED<{...}>(
        NAME,
        () => PARTIAL_VIEW_CONFIG,
      ),
    ).toBe(NAME);
    expect(getViewManagerConfig).not.toHaveBeenCalled();
  });
});
