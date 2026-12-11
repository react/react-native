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

const StatusBar = require('../StatusBar').default;
const {create, unmount} = require('@react-native/jest-preset/jest/renderer');
const React = require('react');

describe('StatusBar', () => {
  it('renders the statusbar', async () => {
    const component = await create(<StatusBar />);
    expect(component).not.toBeNull();
  });
  it('renders the statusbar animated enabled', async () => {
    const component = await create(<StatusBar animated={true} />);
    expect(component.toTree()?.props.animated).toBe(true);
  });
  it('renders the statusbar with fade transition on hide', async () => {
    const component = await create(<StatusBar hidden={true} />);
    expect(component.toTree()?.props.hidden).toBe(true);
  });
  it('renders the statusbar with default barStyle', async () => {
    const component = await create(<StatusBar />);
    StatusBar.setBarStyle('default');
    // $FlowFixMe[prop-missing]
    expect(component.toTree()?.type._defaultProps.barStyle.value).toBe(
      'default',
    );
    // $FlowFixMe[prop-missing]
    expect(component.toTree()?.type._defaultProps.barStyle.animated).toBe(
      false,
    );
  });
  it('resolves auto barStyle against the current color scheme', () => {
    const Appearance = require('../../../Utilities/Appearance');
    const Platform = require('../../../Utilities/Platform').default;

    const nativeStatusBarManager =
      Platform.OS === 'ios'
        ? require('../NativeStatusBarManagerIOS').default
        : require('../NativeStatusBarManagerAndroid').default;

    const appearanceSpy = jest.spyOn(Appearance, 'getColorScheme');
    const setStyleSpy = jest.spyOn(nativeStatusBarManager, 'setStyle');

    appearanceSpy.mockReturnValue('light');
    setStyleSpy.mockClear();

    StatusBar.setBarStyle('auto');
    expect(setStyleSpy.mock.calls[0][0]).toBe('dark-content');

    appearanceSpy.mockReturnValue('dark');
    setStyleSpy.mockClear();

    StatusBar.setBarStyle('auto');
    expect(setStyleSpy.mock.calls[0][0]).toBe('light-content');

    appearanceSpy.mockRestore();
    setStyleSpy.mockRestore();
  });
  it('restores the vertical bar behavior of a still-mounted StatusBar', async () => {
    jest.useFakeTimers();
    const NativeStatusBarManagerIOS =
      require('../NativeStatusBarManagerIOS').default;
    const setVerticalBarBehaviorSpy = jest.spyOn(
      NativeStatusBarManagerIOS,
      'setVerticalBarBehavior',
    );

    const screenA = await create(
      <StatusBar verticalBarBehaviorIOS="disabled" />,
    );
    const screenB = await create(
      <StatusBar verticalBarBehaviorIOS="automatic" />,
    );
    jest.runAllTimers();
    expect(setVerticalBarBehaviorSpy).toHaveBeenLastCalledWith('automatic');

    await unmount(screenB);
    jest.runAllTimers();
    expect(setVerticalBarBehaviorSpy).toHaveBeenLastCalledWith('disabled');

    await unmount(screenA);
    jest.runAllTimers();
    expect(setVerticalBarBehaviorSpy).toHaveBeenLastCalledWith('automatic');

    setVerticalBarBehaviorSpy.mockRestore();
    jest.useRealTimers();
  });
  it('renders the statusbar but should not be visible', async () => {
    const component = await create(<StatusBar hidden={true} />);
    expect(component.toTree()?.props.hidden).toBe(true);
    // $FlowFixMe[prop-missing]
    expect(component.toTree()?.type._defaultProps.hidden.animated).toBe(false);
    // $FlowFixMe[prop-missing]
    expect(component.toTree()?.type._defaultProps.hidden.transition).toBe(
      'fade',
    );
  });
});
