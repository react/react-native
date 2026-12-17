/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @format
 */

// Copied into the generated project by prepare-project.js, next to the
// template's own App.

import App from './App';
import FastRefreshFixture from './FastRefreshFixture';
import {StyleSheet, View} from 'react-native';

export default function FastRefreshE2EApp() {
  return (
    <View style={styles.container}>
      <FastRefreshFixture />
      <App />
    </View>
  );
}

const styles = StyleSheet.create({
  container: {
    flex: 1,
  },
});
