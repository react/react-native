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

import RNTesterText from '../../components/RNTesterText';
import * as React from 'react';
import {useRef, useState} from 'react';
import {StyleSheet, View} from 'react-native';

// Hold a finger on the red view for about 1.5 seconds.
// While the finger is down, the red view is flattened (its background goes
// away) and unflattened again, so it is deleted and created with the same tag.
// After the finger is up, its parent is flattened, which moves the red and
// green views into the grandparent at index 0 and 1.
function Playground() {
  const [touchedFlattened, setTouchedFlattened] = useState(false);
  const [parentFlattened, setParentFlattened] = useState(false);
  const started = useRef(false);

  const onTouchStart = () => {
    if (started.current) {
      return;
    }
    started.current = true;
    setTimeout(() => setTouchedFlattened(true), 300);
    setTimeout(() => setTouchedFlattened(false), 700);
    setTimeout(() => setParentFlattened(true), 2600);
  };

  return (
    <View
      collapsable={false}
      style={styles.container}
      onTouchStart={onTouchStart}>
      <RNTesterText>Hold a finger on the red view for 1.5 seconds</RNTesterText>
      <View collapsable={false} style={styles.grandparent}>
        <View
          collapsable={parentFlattened}
          style={parentFlattened ? styles.fill : styles.parent}>
          <View style={touchedFlattened ? styles.fill : styles.touched} />
          <View collapsable={false} style={styles.sibling} />
        </View>
      </View>
    </View>
  );
}

const styles = StyleSheet.create({
  container: {
    flex: 1,
    padding: 10,
  },
  fill: {
    flex: 1,
  },
  grandparent: {
    height: 400,
    marginTop: 16,
  },
  parent: {
    backgroundColor: '#ccd',
    flex: 1,
  },
  sibling: {
    backgroundColor: '#3a3',
    height: 80,
  },
  touched: {
    backgroundColor: '#e33',
    flex: 1,
  },
});

export default {
  title: 'Playground',
  name: 'playground',
  description: 'Test out new features and ideas.',
  render: (): React.Node => <Playground />,
} as RNTesterModuleExample;
