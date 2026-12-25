/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @format
 */

'use strict';

import VirtualizedLists, {
  AnimatedFlatList,
  AnimatedSectionList,
  FlatList,
  SectionList,
  VirtualizedList,
  VirtualizedListContextResetter,
  VirtualizedSectionList,
} from '..';

describe('@react-native/virtualized-lists', () => {
  it.each([
    ['AnimatedFlatList', AnimatedFlatList],
    ['AnimatedSectionList', AnimatedSectionList],
    ['FlatList', FlatList],
    ['SectionList', SectionList],
    ['VirtualizedList', VirtualizedList],
    ['VirtualizedListContextResetter', VirtualizedListContextResetter],
    ['VirtualizedSectionList', VirtualizedSectionList],
  ])('exports %s by name', (_name, component) => {
    expect(component).toEqual(expect.anything());
  });

  it('exports the same components from its default export', () => {
    expect(VirtualizedLists.VirtualizedList).toBe(VirtualizedList);
    expect(VirtualizedLists.VirtualizedSectionList).toBe(
      VirtualizedSectionList,
    );
    expect(VirtualizedLists.VirtualizedListContextResetter).toBe(
      VirtualizedListContextResetter,
    );
    expect(VirtualizedLists.keyExtractor).toEqual(expect.any(Function));
    expect(VirtualizedLists.ViewabilityHelper).toEqual(expect.any(Function));
    expect(VirtualizedLists.FillRateHelper).toEqual(expect.any(Function));
  });
});
