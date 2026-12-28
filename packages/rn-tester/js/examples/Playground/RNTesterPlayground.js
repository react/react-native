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
import {StyleSheet, TextInput, View} from 'react-native';

function Playground() {
  return (
    <View style={styles.container}>
      <TextInput
        multiline
        defaultValue="jump back"
        style={[styles.input, styles.wide]}
      />
      <TextInput multiline defaultValue="jump back" style={styles.input} />
      <TextInput
        multiline
        defaultValue="Enjoy your f"
        style={[styles.input, styles.cursive]}
      />
    </View>
  );
}

const styles = StyleSheet.create({
  container: {
    alignItems: 'flex-start',
    padding: 24,
    gap: 16,
    backgroundColor: 'white',
  },
  input: {
    padding: 0,
    fontSize: 16,
    lineHeight: 22,
    color: 'black',
    backgroundColor: 'lightblue',
  },
  wide: {
    width: 200,
  },
  cursive: {
    fontFamily: 'cursive',
    fontSize: 18,
    lineHeight: 27,
  },
});

export default {
  title: 'Playground',
  name: 'playground',
  description: 'Test out new features and ideas.',
  render: (): React.Node => <Playground />,
} as RNTesterModuleExample;
