/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @format
 */

import '@react-native/fantom/src/setUpDefaultReactNativeEnvironment';

import AnimatedProps from '../../../../Libraries/Animated/nodes/AnimatedProps';
import NativeAnimatedHelper from '../NativeAnimatedHelper';
import * as Fantom from '@react-native/fantom';
import * as React from 'react';
import {Animated} from 'react-native';

describe('native view connections', () => {
  let connectSpy: JestMockFn<Array<unknown>, void>;
  let disconnectSpy: JestMockFn<Array<unknown>, void>;

  beforeEach(() => {
    connectSpy = jest
      .spyOn(NativeAnimatedHelper.API, 'connectAnimatedNodeToView')
      .mockImplementation(() => {});
    disconnectSpy = jest
      .spyOn(NativeAnimatedHelper.API, 'disconnectAnimatedNodeFromView')
      .mockImplementation(() => {});
  });

  afterEach(() => jest.restoreAllMocks());

  test('connects and disconnects views', () => {
    const opacity = new Animated.Value(0);

    const root = Fantom.createRoot();

    Fantom.runTask(() => {
      root.render(<Animated.View style={{opacity}} />);
    });
    expect(connectSpy).not.toBeCalled();
    expect(disconnectSpy).not.toBeCalled();

    Fantom.runTask(() => {
      Animated.timing(opacity, {
        toValue: 1,
        duration: 1000,
        useNativeDriver: true,
      }).start();
    });
    expect(connectSpy).toBeCalledTimes(1);
    expect(disconnectSpy).not.toBeCalled();

    Fantom.runTask(() => {
      root.destroy();
    });

    expect(connectSpy).toBeCalledTimes(1);
    expect(disconnectSpy).toBeCalledTimes(1);

    // TODO: investigate why previous task enqueues more tasks.
    Fantom.runWorkLoop();
  });
});

describe('AnimatedProps#__getValue', () => {
  function getValue(inputProps: {[key: string]: unknown}) {
    const animatedProps = new AnimatedProps(inputProps, jest.fn());
    return animatedProps.__getValue();
  }

  test('returns original `style` if it has no nodes', () => {
    const style = {color: 'red'};
    expect(getValue({style}).style).toBe(style);
  });

  test('returns original `style` for invalid style values', () => {
    const values = [undefined, null, function () {}, true, 123, 'foo'];
    for (const value of values) {
      expect(getValue({style: value})).toEqual({style: value});
    }
  });
});
