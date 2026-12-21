/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @fantom_flags enableFlexboxAutoMinSizeInStrictMode:* enablePercentHeightAgainstDefiniteOwnerInStrictMode:* enableFlexItemPercentMinMaxAgainstContainerInStrictMode:*
 * @format
 */

import '@react-native/fantom/src/setUpDefaultReactNativeEnvironment';

import type {HostInstance} from 'react-native';

import * as Fantom from '@react-native/fantom';
import nullthrows from 'nullthrows';
import * as React from 'react';
import {createRef} from 'react';
import {
  View,
  experimental_LayoutConformance as LayoutConformance,
} from 'react-native';
import {ReactNativeFeatureFlags} from 'react-native/react-private-interface';

type Mode = 'strict' | 'compatibility';

function renderRowWidth(mode: Mode, outerMode?: Mode): number {
  const root = Fantom.createRoot();
  const rowRef = createRef<HostInstance>();

  const content = (
    <LayoutConformance mode={mode}>
      <View
        collapsable={false}
        style={{
          width: 60,
          height: 60,
          flexDirection: 'row',
          alignItems: 'center',
        }}>
        {/* With YGErrataStretchFlexBasis this row grows to its parent's
            width, even though its content takes no space. */}
        <View collapsable={false} ref={rowRef} style={{flexDirection: 'row'}}>
          <View collapsable={false} style={{height: 30, flexGrow: 1}} />
        </View>
      </View>
    </LayoutConformance>
  );

  Fantom.runTask(() => {
    root.render(
      outerMode != null ? (
        <LayoutConformance mode={outerMode}>{content}</LayoutConformance>
      ) : (
        content
      ),
    );
  });

  const width = nullthrows(rowRef.current).getBoundingClientRect().width;
  root.destroy();
  return width;
}

test('strict mode lays out its subtree without the stretch flex-basis errata', () => {
  expect(renderRowWidth('strict')).toBe(0);
});

// Compatibility is also the default, so check it under a strict subtree.
test('compatibility mode inside strict mode brings the stretch flex-basis errata back', () => {
  expect(renderRowWidth('compatibility', 'strict')).toBe(60);
});

function renderPercentHeight(mode: Mode): number {
  const root = Fantom.createRoot();
  const childRef = createRef<HostInstance>();

  Fantom.runTask(() => {
    root.render(
      <LayoutConformance mode={mode}>
        <View
          style={{
            height: 300,
            flexDirection: 'row',
            alignItems: 'flex-start',
          }}>
          <View style={{width: 100}}>
            <View collapsable={false} ref={childRef} style={{height: '50%'}}>
              <View style={{height: 100}} />
            </View>
          </View>
        </View>
      </LayoutConformance>,
    );
  });

  const height = nullthrows(childRef.current).getBoundingClientRect().height;
  root.destroy();
  return height;
}

if (
  ReactNativeFeatureFlags.enablePercentHeightAgainstDefiniteOwnerInStrictMode()
) {
  test('strict mode uses the content height when the owner height is indefinite', () => {
    expect(renderPercentHeight('strict')).toBe(100);
  });
} else {
  test('strict mode resolves percentages against the available height by default', () => {
    expect(renderPercentHeight('strict')).toBe(150);
  });
}

test('compatibility mode still resolves percentages against the available height', () => {
  expect(renderPercentHeight('compatibility')).toBe(150);
});

function renderPercentFlexItemBounds(mode: Mode): number {
  const root = Fantom.createRoot();
  const growerRef = createRef<HostInstance>();

  Fantom.runTask(() => {
    root.render(
      <LayoutConformance mode={mode}>
        <View style={{height: 300}}>
          <View style={{height: 200}}>
            <View collapsable={false} style={{minHeight: '25%'}} />
            <View collapsable={false} style={{height: 120, maxHeight: '25%'}} />
            <View
              collapsable={false}
              ref={growerRef}
              style={{flexBasis: 0, flexGrow: 1, minHeight: 0}}
            />
          </View>
        </View>
      </LayoutConformance>,
    );
  });

  const height = nullthrows(growerRef.current).getBoundingClientRect().height;
  root.destroy();
  return height;
}

test('strict mode gates which height is used for percentage flex item bounds', () => {
  const enabled =
    ReactNativeFeatureFlags.enableFlexItemPercentMinMaxAgainstContainerInStrictMode();
  // The two bounds each take 25% of either the 200-point container or its
  // 300-point owner during flex sizing. The grower gets the remainder.
  expect(renderPercentFlexItemBounds('strict')).toBe(enabled ? 100 : 50);
});

test('compatibility mode keeps owner-based percentage flex item bounds', () => {
  expect(renderPercentFlexItemBounds('compatibility')).toBe(50);
});
