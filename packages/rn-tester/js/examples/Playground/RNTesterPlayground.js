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
import {useEffect, useState} from 'react';
import {StyleSheet, View} from 'react-native';

// Reproducer for #60450: on iOS/macOS, performance.timeOrigin + performance.now()
// should approximate Date.now(), but it lags by the device's total sleep since
// boot. Run on an iOS simulator after the host Mac has slept (or on a device
// after it has slept), or leave this screen open and put the Mac to sleep for a
// minute: the drift jumps by the sleep duration. On Android it stays ~0.
function readDriftMs(): number {
  return Date.now() - (performance.timeOrigin + performance.now());
}

function Playground() {
  const [driftMs, setDriftMs] = useState(readDriftMs);

  useEffect(() => {
    const id = setInterval(() => setDriftMs(readDriftMs()), 1000);
    return () => clearInterval(id);
  }, []);

  return (
    <View style={styles.container}>
      <RNTesterText testID="timeorigin-drift">
        Date.now() - (performance.timeOrigin + performance.now()) ={' '}
        {(driftMs / 1000).toFixed(3)} s
      </RNTesterText>
      <RNTesterText>Expected: about 0 s on every platform.</RNTesterText>
    </View>
  );
}

const styles = StyleSheet.create({
  container: {
    padding: 10,
  },
});

export default {
  title: 'Playground',
  name: 'playground',
  description: 'Test out new features and ideas.',
  render: (): React.Node => <Playground />,
} as RNTesterModuleExample;
