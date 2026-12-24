/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @format
 */

import type {RNTesterModuleExample} from '../../types/RNTesterTypes';

import RNTesterButton from '../../components/RNTesterButton';
import * as React from 'react';
import {Animated, StyleSheet, Text, View, useAnimatedValue} from 'react-native';

const DURATION_MS = 10000;

/**
 * A text colour animation long enough to be photographed while it is running.
 *
 * `color` on a `<Text>` is not a prop the mounted view can apply: both
 * platforms paint from the attributed string the paragraph's shadow node
 * publishes as component state. When Animated sends an intermediate frame
 * through direct manipulation, the write is dropped and the text keeps its
 * old colour until the final frame forces a commit.
 *
 * The swatch below animates `backgroundColor` from the same driver.
 * `backgroundColor` *is* a real view prop, so if the two props travel on
 * different paths the swatch moves and the text does not.
 */
component AnimatedTextColor() {
  const progress = useAnimatedValue(0);
  const focus = useAnimatedValue(0);

  const color = progress.interpolate({
    inputRange: [0, 1],
    outputRange: ['rgb(255, 0, 0)', 'rgb(0, 0, 255)'],
  });
  const backgroundColor = progress.interpolate({
    inputRange: [0, 1],
    outputRange: ['rgb(0, 200, 0)', 'rgb(255, 255, 0)'],
  });
  const focusColor = focus.interpolate({
    inputRange: [0, 1],
    outputRange: ['rgb(255, 0, 0)', 'rgb(0, 0, 255)'],
  });
  const focusBackground = focus.interpolate({
    inputRange: [0, 1],
    outputRange: ['rgb(0, 200, 0)', 'rgb(255, 255, 0)'],
  });

  return (
    <View>
      <Text style={styles.heading}>Interpolated (10s)</Text>
      <Animated.Text style={[styles.sample, {color}]} testID="animated-text">
        RED to BLUE
      </Animated.Text>
      <Animated.View style={[styles.swatch, {backgroundColor}]} />
      <RNTesterButton
        onPress={() => {
          progress.setValue(0);
          Animated.timing(progress, {
            toValue: 1,
            duration: DURATION_MS,
            useNativeDriver: true,
          }).start();
        }}>
        Start 10s color animation
      </RNTesterButton>

      <Text style={styles.heading}>Same node, color + backgroundColor</Text>
      <Animated.Text
        style={[styles.sample, {color, backgroundColor}]}
        testID="animated-text-both">
        BOTH ON ONE NODE
      </Animated.Text>

      <Text style={styles.heading}>Duration 0 (focus state)</Text>
      <Animated.Text
        style={[styles.sample, {color: focusColor}]}
        testID="animated-text-focus">
        FOCUS STATE
      </Animated.Text>
      <Animated.View
        style={[styles.swatch, {backgroundColor: focusBackground}]}
      />
      <RNTesterButton
        onPress={() => {
          Animated.timing(focus, {
            toValue: 1,
            duration: 0,
            useNativeDriver: true,
          }).start();
        }}>
        Focus (duration 0)
      </RNTesterButton>
      <RNTesterButton
        onPress={() => {
          Animated.timing(focus, {
            toValue: 0,
            duration: 0,
            useNativeDriver: true,
          }).start();
        }}>
        Blur (duration 0)
      </RNTesterButton>

      <Text style={styles.heading}>Nested text</Text>
      <Animated.Text
        style={[styles.sample, {color}]}
        testID="animated-text-nested">
        outer <Text style={styles.inner}>inner</Text> outer
      </Animated.Text>
    </View>
  );
}

const styles = StyleSheet.create({
  heading: {
    fontSize: 12,
    fontWeight: 'bold',
    marginTop: 12,
    marginBottom: 4,
  },
  sample: {
    fontSize: 24,
    fontWeight: 'bold',
  },
  inner: {
    fontStyle: 'italic',
  },
  swatch: {
    width: 120,
    height: 20,
    marginTop: 4,
  },
});

export default {
  title: 'Animated Text color',
  name: 'animatedTextColor',
  description:
    'Animating `color` on <Text> with the native driver, including a 10s ' +
    'interpolation that can be observed mid-flight.',
  render: () => <AnimatedTextColor />,
} as RNTesterModuleExample;
