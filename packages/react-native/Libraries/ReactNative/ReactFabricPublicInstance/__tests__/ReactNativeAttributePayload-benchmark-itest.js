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

import type {AttributeConfiguration} from '../../../Renderer/shims/ReactNativeTypes';

import * as Fantom from '@react-native/fantom';
import * as React from 'react';
import {View} from 'react-native';

const {diff} = require('../ReactNativeAttributePayload');

const VALID_ATTRIBUTES: AttributeConfiguration = {
  style: {
    flex: true,
    padding: true,
    margin: true,
    width: true,
    height: true,
    opacity: true,
    backgroundColor: true,
    borderWidth: true,
    borderColor: true,
  },
  collapsable: true,
  nativeID: true,
};

const richStyle = {
  flex: 1,
  padding: 4,
  margin: 2,
  backgroundColor: '#fafafa',
  borderWidth: 1,
  borderColor: '#cccccc',
  opacity: 1,
};

const leafStyleA = {
  width: 100,
  height: 40,
  padding: 8,
  backgroundColor: '#ffffff',
  opacity: 1,
};
const leafStyleB = {
  width: 100,
  height: 40,
  padding: 8,
  backgroundColor: '#ffffff',
  opacity: 0.5,
};

const identicalProps: {[key: string]: unknown} = {
  collapsable: false,
  nativeID: 'test',
  style: richStyle,
};

let root: ReturnType<typeof Fantom.createRoot>;
let setLeafTick: (tick: number) => void;
let tickCounter = 0;

Fantom.unstable_benchmark
  .suite('ReactNativeAttributePayload')
  .test(
    're-render leaf inside 20-deep unchanged ancestor Views',
    () => {
      tickCounter++;
      Fantom.runTask(() => {
        setLeafTick(tickCounter);
      });
    },
    {
      beforeAll: () => {
        root = Fantom.createRoot();
        function Leaf() {
          const [tick, setTick] = React.useState(0);
          setLeafTick = setTick;
          return (
            <View
              collapsable={false}
              style={tick % 2 === 0 ? leafStyleA : leafStyleB}
            />
          );
        }
        let node: React.MixedElement = <Leaf />;
        for (let i = 0; i < 20; i++) {
          node = (
            <View collapsable={false} style={richStyle}>
              {node}
            </View>
          );
        }
        Fantom.runTask(() => {
          root.render(node);
        });
      },
      afterAll: () => {
        root.destroy();
      },
    },
  )
  .test('diff identical props object', () => {
    diff(identicalProps, identicalProps, VALID_ATTRIBUTES);
  });
