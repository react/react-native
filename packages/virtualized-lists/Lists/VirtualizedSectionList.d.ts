/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @format
 */

import type * as React from 'react';
import type {
  DefaultSectionT,
  SectionListData,
  SectionListRenderItemInfo,
} from './SectionList';
import type {
  VirtualizedList,
  VirtualizedListWithoutRenderItemProps,
} from './VirtualizedList';

export type SectionData<ItemT, SectionT = DefaultSectionT> = SectionListData<
  ItemT,
  SectionT
>;

export interface ScrollToLocationParamsType {
  animated?: boolean | undefined;
  itemIndex: number;
  sectionIndex: number;
  viewOffset?: number | undefined;
  viewPosition?: number | undefined;
}

export interface VirtualizedSectionListProps<
  ItemT,
  SectionT = DefaultSectionT,
> extends Omit<
  VirtualizedListWithoutRenderItemProps<ItemT>,
  'data' | 'getItem' | 'getItemCount'
> {
  sections: ReadonlyArray<SectionListData<ItemT, SectionT>>;
  getItem: (data: any, index: number) => ItemT | undefined;
  getItemCount: (data: any) => number;
  renderItem?:
    | ((info: SectionListRenderItemInfo<ItemT, SectionT>) => React.ReactNode)
    | undefined;
  renderSectionHeader?:
    | ((info: {section: SectionListData<ItemT, SectionT>}) => React.ReactNode)
    | undefined;
  renderSectionFooter?:
    | ((info: {section: SectionListData<ItemT, SectionT>}) => React.ReactNode)
    | undefined;
  SectionSeparatorComponent?: React.ComponentType<any> | null | undefined;
  stickySectionHeadersEnabled?: boolean | undefined;
}

/**
 * The virtualized list that `SectionList` renders
 */
export class VirtualizedSectionList<
  ItemT = any,
  SectionT = DefaultSectionT,
> extends React.Component<VirtualizedSectionListProps<ItemT, SectionT>> {
  scrollToLocation(params: ScrollToLocationParamsType): void;
  getListRef(): VirtualizedList<ItemT> | undefined;
}

export type VirtualizedSectionListInstance = VirtualizedSectionList<any, any>;
