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

import type {Root} from '@react-native/fantom';

import * as Fantom from '@react-native/fantom';
import * as React from 'react';
import {ScrollView, Text, View} from 'react-native';

function Comment({depth}: {depth: number}): React.Node {
  return (
    <View style={{padding: 4}}>
      <View style={{flexDirection: 'row'}}>
        <View style={{width: 32, height: 32}} />
        <View style={{flexShrink: 1}}>
          <Text>Author name</Text>
          <Text>{'Comment body at depth ' + depth}</Text>
          {depth > 1 ? <Comment depth={depth - 1} /> : null}
        </View>
      </View>
    </View>
  );
}

function ListItem({depth}: {depth: number}): React.Node {
  return (
    <View style={{flexDirection: 'row'}}>
      <Text>{'\u2022'}</Text>
      <View style={{flexShrink: 1}}>
        <Text>{'List item at depth ' + depth}</Text>
        {depth > 1 ? (
          <View>
            <ListItem depth={depth - 1} />
          </View>
        ) : null}
      </View>
    </View>
  );
}

let root: Root;
let element: React.MixedElement;

const suite = Fantom.unstable_benchmark.suite('Nested layout', {
  minIterations: 30,
});

for (const [name, Item] of [
  ['comment thread', Comment],
  ['list', ListItem],
]) {
  for (const depth of [2, 4, 6, 8, 10, 12]) {
    suite.test(
      `mount ${name} nested ${depth} deep`,
      () => {
        Fantom.runTask(() => root.render(element));
      },
      {
        beforeEach: () => {
          root = Fantom.createRoot({viewportWidth: 390, viewportHeight: 844});
          element = (
            <ScrollView>
              <Item depth={depth} />
            </ScrollView>
          );
        },
        afterEach: () => {
          root.destroy();
        },
      },
    );
  }
}
