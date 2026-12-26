/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @format
 */

import type {HostInstance} from 'react-native';

import RNTesterText from '../../components/RNTesterText';
import * as React from 'react';
import {useEffect, useRef, useState} from 'react';
import {
  Animated,
  Pressable,
  StyleSheet,
  Text,
  View,
  useAnimatedValue,
} from 'react-native';
import {ReactNativeFeatureFlags} from 'react-native/react-private-interface';

const AnimatedPressable = Animated.createAnimatedComponent(Pressable);

const flagsLog =
  `cxxNativeAnimatedEnabled: ${String(ReactNativeFeatureFlags.cxxNativeAnimatedEnabled())}\n` +
  // eslint-disable-next-line react-hooks/rules-of-hooks
  `useSharedAnimatedBackend: ${String(ReactNativeFeatureFlags.useSharedAnimatedBackend())}`;

export default function PressableNativeDrivenAnimationExample(): React.Node {
  const scale = useAnimatedValue(0);
  const pressableRef = useRef<?HostInstance>(null);
  const [pressInCount, setPressInCount] = useState(0);
  const [pressCount, setPressCount] = useState(0);
  const [measuredSize, setMeasuredSize] = useState<?string>(null);

  useEffect(() => {
    const animation = Animated.loop(
      Animated.sequence([
        Animated.timing(scale, {
          toValue: 1,
          duration: 1000,
          useNativeDriver: true,
        }),
        Animated.timing(scale, {
          toValue: 0,
          duration: 1000,
          useNativeDriver: true,
        }),
      ]),
    );
    animation.start();
    return () => animation.stop();
  }, [scale]);

  function handlePressIn() {
    pressableRef.current?.measure((x, y, width, height) => {
      setMeasuredSize(`${width.toFixed(1)} x ${height.toFixed(1)}`);
    });
    setPressInCount(count => count + 1);
  }

  return (
    <View>
      <RNTesterText style={styles.flags}>{flagsLog}</RNTesterText>
      <AnimatedPressable
        ref={pressableRef}
        testID="pressable_native_animation_target"
        style={[styles.box, {transform: [{scale}]}]}
        onPressIn={handlePressIn}
        onPress={() => setPressCount(count => count + 1)}>
        <View style={styles.center} />
      </AnimatedPressable>
      <View style={styles.logBox}>
        <Text testID="pressable_native_animation_counts">
          {`onPressIn: ${pressInCount}, onPress: ${pressCount}`}
        </Text>
        <Text testID="pressable_native_animation_measure">
          {`measure() on press in: ${measuredSize ?? '-'}`}
        </Text>
      </View>
    </View>
  );
}

const styles = StyleSheet.create({
  flags: {
    fontFamily: 'monospace',
    fontSize: 12,
    marginBottom: 10,
  },
  box: {
    marginTop: 10,
    height: 250,
    backgroundColor: 'lightblue',
    justifyContent: 'center',
    alignItems: 'center',
  },
  center: {
    width: 50,
    height: 50,
    backgroundColor: 'red',
  },
  logBox: {
    padding: 10,
    marginTop: 10,
    borderWidth: StyleSheet.hairlineWidth,
    borderColor: '#f0f0f0',
    backgroundColor: '#f9f9f9',
  },
});
