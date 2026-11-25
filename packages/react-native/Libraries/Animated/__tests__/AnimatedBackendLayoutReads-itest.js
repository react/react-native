/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @fantom_flags useSharedAnimatedBackend:true enableAnimatedPropsInLayoutReads:true updateRuntimeShadowNodeReferencesOnCommitThread:*
 * @flow strict-local
 * @format
 */

import '@react-native/fantom/src/setUpDefaultReactNativeEnvironment';

import type {HostInstance} from 'react-native';

import * as ReactNativeFeatureFlags from '../../../src/private/featureflags/ReactNativeFeatureFlags';
import * as Fantom from '@react-native/fantom';
import nullthrows from 'nullthrows';
import * as React from 'react';
import {createRef, useLayoutEffect, useState} from 'react';
import {Animated, Easing, View, useAnimatedValue} from 'react-native';

// Deferred start outputs the initial value on the first animation frame and
// re-anchors timing on the second, which delays the animation by one frame.
const DEFERRED_START_MS =
  ReactNativeFeatureFlags.animatedDeferStartOfTimingAnimations() ? 16 : 0;

type Layout = {pageY: number, height: number};

function measure(element: HostInstance): Layout {
  let layout: ?Layout;
  element.measure((x, y, width, height, pageX, pageY) => {
    layout = {pageY, height};
  });
  return nullthrows(layout);
}

test('layout reads include the transform of a running native-driven animation', () => {
  let _translateY;
  const childRef = createRef<HostInstance>();

  function MyApp() {
    const translateY = useAnimatedValue(0);
    _translateY = translateY;
    return (
      <Animated.View style={{transform: [{translateY}]}}>
        <View ref={childRef} style={{width: 100, height: 50}} />
      </Animated.View>
    );
  }

  const root = Fantom.createRoot();

  Fantom.runTask(() => {
    root.render(<MyApp />);
  });

  const childElement = nullthrows(childRef.current);

  expect(measure(childElement).pageY).toBe(0);

  let animation;
  Fantom.runTask(() => {
    animation = Animated.timing(_translateY, {
      toValue: 100,
      duration: 1000,
      easing: Easing.linear,
      useNativeDriver: true,
    });
    animation.start();
  });

  Fantom.unstable_produceFramesForDuration(500 + DEFERRED_START_MS);

  // Nothing was committed to the shadow tree since the animation started.
  expect(measure(childElement).pageY).toBeCloseTo(50, 0.001);
  expect(measure(childElement).height).toBe(50);
  expect(childElement.getBoundingClientRect().y).toBeCloseTo(50, 0.001);

  Fantom.runTask(() => {
    animation?.stop();
  });
  Fantom.runWorkLoop();
});

test('layout reads include the animated props applied after a re-render', () => {
  let _translateY;
  let _setHeight;
  const childRef = createRef<HostInstance>();

  function MyApp() {
    const translateY = useAnimatedValue(0);
    const [height, setHeight] = useState(50);
    _translateY = translateY;
    _setHeight = setHeight;
    return (
      <Animated.View style={{transform: [{translateY}]}}>
        <View ref={childRef} style={{width: 100, height}} />
      </Animated.View>
    );
  }

  const root = Fantom.createRoot();

  Fantom.runTask(() => {
    root.render(<MyApp />);
  });

  const childElement = nullthrows(childRef.current);

  let animation;
  Fantom.runTask(() => {
    animation = Animated.timing(_translateY, {
      toValue: 100,
      duration: 1000,
      easing: Easing.linear,
      useNativeDriver: true,
    });
    animation.start();
  });

  Fantom.unstable_produceFramesForDuration(500 + DEFERRED_START_MS);

  Fantom.runTask(() => {
    _setHeight(80);
  });

  expect(measure(childElement).pageY).toBeCloseTo(50, 0.001);
  expect(measure(childElement).height).toBe(80);

  Fantom.unstable_produceFramesForDuration(250);

  expect(measure(childElement).pageY).toBeCloseTo(75, 0.001);

  Fantom.runTask(() => {
    animation?.stop();
  });
  Fantom.runWorkLoop();
});

test('layout reads after a commit in the same task include the commit and the animated props', () => {
  let _translateY;
  const childRef = createRef<HostInstance>();

  function MyApp(props: {
    height: number,
    onRender?: () => void,
    onLayoutEffect?: () => void,
  }) {
    const {height, onRender, onLayoutEffect} = props;
    const translateY = useAnimatedValue(0);
    _translateY = translateY;
    onRender?.();
    useLayoutEffect(() => {
      onLayoutEffect?.();
    });
    return (
      <Animated.View style={{transform: [{translateY}]}}>
        <View ref={childRef} style={{width: 100, height}} />
      </Animated.View>
    );
  }

  const root = Fantom.createRoot();

  Fantom.runTask(() => {
    root.render(<MyApp height={50} />);
  });

  const childElement = nullthrows(childRef.current);

  let animation;
  Fantom.runTask(() => {
    animation = Animated.timing(_translateY, {
      toValue: 100,
      duration: 1000,
      easing: Easing.linear,
      useNativeDriver: true,
    });
    animation.start();
  });

  Fantom.unstable_produceFramesForDuration(500 + DEFERRED_START_MS);

  let layoutInRender: ?Layout;
  let layoutInLayoutEffect: ?Layout;
  Fantom.runTask(() => {
    root.render(
      <MyApp
        height={80}
        onRender={() => {
          layoutInRender = measure(childElement);
        }}
        onLayoutEffect={() => {
          layoutInLayoutEffect = measure(childElement);
        }}
      />,
    );
  });

  // Render and the layout effect run in the same task, so the read in render
  // captures the revision before the commit.
  expect(nullthrows(layoutInRender).height).toBe(50);
  expect(nullthrows(layoutInRender).pageY).toBeCloseTo(50, 0.001);
  expect(nullthrows(layoutInLayoutEffect).height).toBe(80);
  expect(nullthrows(layoutInLayoutEffect).pageY).toBeCloseTo(50, 0.001);

  Fantom.runTask(() => {
    animation?.stop();
  });
  Fantom.runWorkLoop();
});
