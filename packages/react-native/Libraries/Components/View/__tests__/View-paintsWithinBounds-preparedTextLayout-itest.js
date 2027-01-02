/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @format
 * @fantom_flags enableClipChildrenWhenPaintFitsAndroid:true enablePreparedTextLayout:true
 */

import '@react-native/fantom/src/setUpDefaultReactNativeEnvironment';

import * as Fantom from '@react-native/fantom';
import * as React from 'react';
import {Text, View} from 'react-native';

function paintsWithinBounds(element: React.MixedElement): Array<string> {
  const root = Fantom.createRoot({viewportWidth: 200, viewportHeight: 200});
  Fantom.runTask(() => {
    root.render(element);
  });
  const output = JSON.stringify(
    root
      .getRenderedOutput({
        includeLayoutMetrics: true,
        props: ['nativeID', 'layoutMetrics-paintsWithinBounds'],
      })
      .toJSON(),
  );
  return ['parent', 'text'].filter(id =>
    new RegExp(
      `"layoutMetrics-paintsWithinBounds":"true","nativeID":"${id}"|"nativeID":"${id}","layoutMetrics-paintsWithinBounds":"true"`,
    ).test(output),
  );
}

// The host view of a prepared text layout reports text that does not fit it.
describe('LayoutMetrics::paintsWithinBounds with a prepared text layout', () => {
  it('is true for visible plain text', () => {
    expect(
      paintsWithinBounds(
        <View nativeID="parent" style={{width: 200, height: 100}}>
          <Text nativeID="text" style={{overflow: 'visible'}}>
            Hello
          </Text>
        </View>,
      ),
    ).toEqual(['parent', 'text']);
  });

  it('is false for visible text that may paint outside its lines', () => {
    expect(
      paintsWithinBounds(
        <View nativeID="parent" style={{width: 200, height: 100}}>
          <Text nativeID="text" style={{overflow: 'visible', lineHeight: 10}}>
            Hello
          </Text>
        </View>,
      ),
    ).toEqual([]);
  });
});
