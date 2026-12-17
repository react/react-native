/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @format
 */

// Edited by edit-server.js while the app runs, to exercise Fast Refresh. See
// scripts/e2e/.maestro/fast-refresh.yml.

import {useState} from 'react';
import {Pressable, StyleSheet, Text, View} from 'react-native';

// Not exported, so Fast Refresh can only update it in place if the Babel
// transform registers it.
function Child() {
  const [childCount, setChildCount] = useState(0);
  return (
    <Pressable onPress={() => setChildCount(count => count + 1)}>
      <Text style={styles.text}>{`Child A: ${childCount}`}</Text>
    </Pressable>
  );
}

export default function FastRefreshFixture() {
  const [parentCount, setParentCount] = useState(0);
  return (
    <View style={styles.container}>
      <Pressable onPress={() => setParentCount(count => count + 1)}>
        <Text style={styles.text}>{`Parent A: ${parentCount}`}</Text>
      </Pressable>
      <Child />
    </View>
  );
}

const styles = StyleSheet.create({
  container: {
    alignItems: 'center',
    gap: 16,
    paddingBottom: 16,
    // Clears the status bar, as this renders outside the template's safe area.
    paddingTop: 80,
  },
  text: {
    fontSize: 24,
  },
});
