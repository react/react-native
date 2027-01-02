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

import DeepImportAnimatedFlatList from '../../../Libraries/Animated/components/AnimatedFlatList';
import DeepImportAnimatedSectionList from '../../../Libraries/Animated/components/AnimatedSectionList';
import DeepImportFlatList from '../../../Libraries/Lists/FlatList';
import DeepImportSectionList from '../../../Libraries/Lists/SectionList';
import * as VirtualizedLists from '@react-native/virtualized-lists';
import * as ReactNative from 'react-native';

function expectSameComponent(
  reExported: unknown,
  packageExport: unknown,
): void {
  expect(packageExport).toBeTruthy();
  expect(reExported).toBe(packageExport);
}

describe('react-native list exports', () => {
  it('are the components of @react-native/virtualized-lists', () => {
    expectSameComponent(ReactNative.FlatList, VirtualizedLists.FlatList);
    expectSameComponent(ReactNative.SectionList, VirtualizedLists.SectionList);
    expectSameComponent(
      ReactNative.VirtualizedList,
      VirtualizedLists.VirtualizedList,
    );
    expectSameComponent(
      ReactNative.VirtualizedSectionList,
      VirtualizedLists.VirtualizedSectionList,
    );
    expectSameComponent(
      ReactNative.AnimatedFlatList,
      VirtualizedLists.AnimatedFlatList,
    );
    expectSameComponent(
      ReactNative.AnimatedSectionList,
      VirtualizedLists.AnimatedSectionList,
    );
  });

  it('include Animated.FlatList and Animated.SectionList', () => {
    expectSameComponent(
      ReactNative.Animated.FlatList,
      VirtualizedLists.AnimatedFlatList,
    );
    expectSameComponent(
      ReactNative.Animated.SectionList,
      VirtualizedLists.AnimatedSectionList,
    );
  });

  it('include the deep imports of the moved lists', () => {
    expectSameComponent(DeepImportFlatList, VirtualizedLists.FlatList);
    expectSameComponent(DeepImportSectionList, VirtualizedLists.SectionList);
    expectSameComponent(
      DeepImportAnimatedFlatList,
      VirtualizedLists.AnimatedFlatList,
    );
    expectSameComponent(
      DeepImportAnimatedSectionList,
      VirtualizedLists.AnimatedSectionList,
    );
  });

  it('include Modal.Context', () => {
    expectSameComponent(
      ReactNative.Modal.Context,
      VirtualizedLists.default.VirtualizedListContextResetter,
    );
  });
});
