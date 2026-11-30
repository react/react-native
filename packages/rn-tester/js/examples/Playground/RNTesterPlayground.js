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
import {StyleSheet, Text, View} from 'react-native';

function Playground() {
  return (
    <View style={styles.container}>
      <Text numberOfLines={1} style={styles.text}>
        Cut inside the text, which is too long for one line
      </Text>
      <Text numberOfLines={1} style={styles.text}>
        Cut at a view <View style={styles.view} /> and more text
      </Text>
    </View>
  );
}

const styles = StyleSheet.create({
  container: {
    padding: 24,
    gap: 16,
    backgroundColor: '#3b4a5a',
  },
  text: {
    width: 200,
    fontSize: 24,
    color: 'white',
  },
  view: {
    width: 120,
    height: 12,
    backgroundColor: 'tomato',
  },
});

export default {
  title: 'Playground',
  name: 'playground',
  description: 'Test out new features and ideas.',
  render: (): React.Node => <Playground />,
} as RNTesterModuleExample;
