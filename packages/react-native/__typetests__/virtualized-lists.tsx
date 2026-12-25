/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @format
 */

import * as React from 'react';
import {
  FillRateInfo,
  FlatListInstance,
  ListViewToken,
  ScrollToLocationParamsType,
  SectionData,
  SectionListInstance,
  Separators,
  VirtualizedListContextResetter,
  VirtualizedListInstance,
  VirtualizedSectionList,
  VirtualizedSectionListInstance,
  VirtualizedSectionListProps,
} from '@react-native/virtualized-lists';

declare const fillRateInfo: FillRateInfo;
const blankCount: number = fillRateInfo.any_blank_count;

declare const viewToken: ListViewToken;
const isViewable: boolean = viewToken.isViewable;

declare const separators: Separators;
separators.highlight();

const scrollParams: ScrollToLocationParamsType = {
  itemIndex: 0,
  sectionIndex: 0,
};

const sections: ReadonlyArray<SectionData<string>> = [{data: ['a'], key: 'a'}];

const sectionListProps: VirtualizedSectionListProps<string> = {
  sections,
  renderItem: () => null,
  getItem: (data, index) => data[index],
  getItemCount: data => data.length,
};

const sectionListWithoutGetItem = (
  // @ts-expect-error VirtualizedSectionList needs getItem
  <VirtualizedSectionList
    sections={sections}
    getItemCount={data => data.length}
  />
);

const sectionListWithoutGetItemCount = (
  // @ts-expect-error VirtualizedSectionList needs getItemCount
  <VirtualizedSectionList
    sections={sections}
    getItem={(data, index) => data[index]}
  />
);

const sectionListWithItemArrays = (
  <VirtualizedSectionList
    {...sectionListProps}
    renderItem={() => [
      <React.Fragment key="first" />,
      <React.Fragment key="second" />,
    ]}
  />
);

function VirtualizedListsExports(): React.ReactNode {
  const flatListRef = React.useRef<FlatListInstance>(null);
  const sectionListRef = React.useRef<SectionListInstance>(null);
  const virtualizedListRef = React.useRef<VirtualizedListInstance>(null);
  const virtualizedSectionListRef =
    React.useRef<VirtualizedSectionListInstance>(null);

  flatListRef.current?.scrollToOffset({offset: 0});
  sectionListRef.current?.scrollToLocation(scrollParams);
  virtualizedListRef.current?.scrollToOffset({offset: 0});
  virtualizedSectionListRef.current?.scrollToLocation(scrollParams);

  return (
    <VirtualizedListContextResetter>
      <VirtualizedSectionList
        {...sectionListProps}
        ref={virtualizedSectionListRef}
      />
    </VirtualizedListContextResetter>
  );
}
