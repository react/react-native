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

import * as Fantom from '@react-native/fantom';
import * as React from 'react';
import {View} from 'react-native';

let root: ReturnType<typeof Fantom.createRoot>;
let ref: {current: React.ElementRef<typeof View> | null};

const touch = {identifier: 0, pageX: 0, pageY: 0, timestamp: 100};
const touchStartPayload = {touches: [touch], changedTouches: [touch]};
const touchEndPayload = {touches: [], changedTouches: [touch]};

function createResponderTree(
  depth: number,
  innerRef: {current: React.ElementRef<typeof View> | null},
): React.MixedElement {
  let node: React.MixedElement = (
    <View ref={innerRef} collapsable={false} style={{width: 10, height: 10}} />
  );
  for (let i = 0; i < depth - 1; i++) {
    node = <View collapsable={false}>{node}</View>;
  }
  return (
    <View collapsable={false} onStartShouldSetResponder={() => false}>
      {node}
    </View>
  );
}

Fantom.unstable_benchmark.suite('Responder EventTarget').test.each(
  [20, 50],
  depth =>
    `negotiate responder on touchStart + touchEnd, nested ${depth.toString()} deep`,
  () => {
    Fantom.dispatchNativeEvent(ref, 'onTouchStart', touchStartPayload, {
      category: Fantom.NativeEventCategory.Discrete,
    });
    Fantom.dispatchNativeEvent(ref, 'onTouchEnd', touchEndPayload, {
      category: Fantom.NativeEventCategory.Discrete,
    });
  },
  depth => ({
    beforeAll: () => {
      ref = React.createRef();
      root = Fantom.createRoot();
      Fantom.runTask(() => {
        root.render(createResponderTree(depth, ref));
      });
    },
    afterAll: () => {
      root.destroy();
    },
  }),
);
