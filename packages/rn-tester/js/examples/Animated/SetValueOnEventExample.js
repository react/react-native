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

import * as React from 'react';
import {useMemo, useState} from 'react';
import {
  Animated,
  Button,
  StyleSheet,
  Text,
  View,
  useAnimatedValue,
} from 'react-native';

component SetValueOnEventExample() {
  const opacity = useAnimatedValue(1);
  const [eventCount, setEventCount] = useState(0);
  const onScroll = useMemo(
    () =>
      Animated.setValueOnEvent(opacity, 0.25, () => {
        setEventCount(count => count + 1);
      }),
    [opacity],
  );

  return (
    <View style={styles.container}>
      <Text>
        Scroll events: {eventCount}. The blue square is updated to 25% opacity
        by the native driver without reading the scroll payload.
      </Text>
      <Animated.View style={[styles.square, {opacity}]} />
      <Button
        title="Reset opacity"
        onPress={() => {
          opacity.setValue(1);
          setEventCount(0);
        }}
      />
      <Animated.ScrollView
        onScroll={onScroll}
        scrollEventThrottle={16}
        style={styles.scrollView}>
        <View style={styles.scrollContent}>
          <Text>Scroll this area to trigger setValueOnEvent.</Text>
        </View>
      </Animated.ScrollView>
    </View>
  );
}

const styles = StyleSheet.create({
  container: {
    flex: 1,
    gap: 12,
    padding: 16,
  },
  scrollContent: {
    height: 800,
    padding: 16,
  },
  scrollView: {
    borderColor: '#999999',
    borderWidth: 1,
    flex: 1,
  },
  square: {
    backgroundColor: '#0064e0',
    height: 80,
    width: 80,
  },
});

export default {
  title: 'Set Value on Event',
  name: 'setValueOnEvent',
  description:
    'Uses Animated.setValueOnEvent to assign a fixed value on the native ' +
    'thread and invokes an optional JavaScript listener.',
  expect:
    'The square becomes translucent when the list scrolls, and the scroll ' +
    'event count increases. Reset restores the square and count.',
  render: () => <SetValueOnEventExample />,
} as RNTesterModuleExample;
