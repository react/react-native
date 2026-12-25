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

import * as Fantom from '@react-native/fantom';
import {Animated} from 'react-native';

const NODE_COUNTS = [1, 10, 50, 100, 300];

let scrollY: Animated.Value;
let translateYs: Array<Animated.Interpolation<number>> = [];
let position = 0;
let updateCount = 0;

// One natively driven value with `count` observed interpolations of it, as in a
// list whose sticky headers follow the scroll position.
function setUp(count: number) {
  Fantom.runTask(() => {
    scrollY = new Animated.Value(0, {useNativeDriver: true});
    translateYs = Array.from({length: count}, (_, i) => {
      const translateY = scrollY.interpolate({
        inputRange: [0, 1],
        outputRange: [0, i + 1],
      });
      translateY.addListener(() => {
        updateCount++;
      });
      translateY.__attach();
      return translateY;
    });
  });
  updateCount = 0;
  updateValue();
  if (updateCount !== count) {
    throw new Error(`Expected ${count} updates, but got ${updateCount}`);
  }
}

function tearDown() {
  Fantom.runTask(() => {
    translateYs.forEach(translateY => {
      translateY.removeAllListeners();
      translateY.__detach();
    });
  });
  Fantom.unstable_produceFramesForDuration(16);
  Fantom.runWorkLoop();
}

function updateValue() {
  Fantom.runTask(() => scrollY.setValue(++position));
  Fantom.unstable_produceFramesForDuration(16);
  Fantom.runWorkLoop();
}

Fantom.unstable_benchmark
  .suite('Animated listeners', {minIterations: 100})
  .test.each(
    NODE_COUNTS,
    count => `update a native value with ${count} observed interpolations`,
    updateValue,
    count => ({beforeAll: () => setUp(count), afterAll: tearDown}),
  );
