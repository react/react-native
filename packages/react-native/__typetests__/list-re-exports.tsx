/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @format
 */

import * as VirtualizedLists from '@react-native/virtualized-lists';
import * as React from 'react';
import {
  Animated,
  AnimatedFlatList,
  AnimatedSectionList,
  FlatList,
  FlatListProps,
  ListRenderItemInfo,
  SectionBase,
  SectionList,
  SectionListData,
  SectionListProps,
  SectionListRenderItemInfo,
  ViewabilityConfig,
  VirtualizedList,
} from 'react-native';

// Each component react-native exports is the package's component
const flatList: typeof VirtualizedLists.FlatList = FlatList;
const flatListFromPackage: typeof FlatList = VirtualizedLists.FlatList;
const sectionList: typeof VirtualizedLists.SectionList = SectionList;
const sectionListFromPackage: typeof SectionList = VirtualizedLists.SectionList;
const virtualizedList: typeof VirtualizedLists.VirtualizedList =
  VirtualizedList;
const virtualizedListFromPackage: typeof VirtualizedList =
  VirtualizedLists.VirtualizedList;
const animatedFlatList: typeof VirtualizedLists.AnimatedFlatList =
  AnimatedFlatList;
const animatedFlatListFromPackage: typeof AnimatedFlatList =
  VirtualizedLists.AnimatedFlatList;
const animatedSectionList: typeof VirtualizedLists.AnimatedSectionList =
  AnimatedSectionList;
const animatedSectionListFromPackage: typeof AnimatedSectionList =
  VirtualizedLists.AnimatedSectionList;
const animatedNamespaceFlatList: typeof VirtualizedLists.AnimatedFlatList =
  Animated.FlatList;
const animatedNamespaceSectionList: typeof VirtualizedLists.AnimatedSectionList =
  Animated.SectionList;

// The animated lists also name types, from react-native and from the package
type AnimatedFlatListType = AnimatedFlatList;
type AnimatedSectionListType = AnimatedSectionList;
type AnimatedNamespaceFlatListType = Animated.FlatList;
type AnimatedNamespaceSectionListType = Animated.SectionList;
type PackageAnimatedFlatListType = VirtualizedLists.AnimatedFlatList;
type PackageAnimatedSectionListType = VirtualizedLists.AnimatedSectionList;

// Each type react-native exports is the package's type
type Item = {key: string};
declare const flatListProps: FlatListProps<Item>;
const packageFlatListProps: VirtualizedLists.FlatListProps<Item> =
  flatListProps;
declare const sectionListProps: SectionListProps<Item>;
const packageSectionListProps: VirtualizedLists.SectionListProps<Item> =
  sectionListProps;
declare const renderItemInfo: ListRenderItemInfo<Item>;
const packageRenderItemInfo: VirtualizedLists.ListRenderItemInfo<Item> =
  renderItemInfo;
declare const section: SectionListData<Item>;
const packageSection: VirtualizedLists.SectionListData<Item> = section;
declare const sectionBase: SectionBase<Item>;
const packageSectionBase: VirtualizedLists.SectionBase<Item> = sectionBase;
declare const sectionRenderItemInfo: SectionListRenderItemInfo<Item>;
const packageSectionRenderItemInfo: VirtualizedLists.SectionListRenderItemInfo<Item> =
  sectionRenderItemInfo;
declare const viewabilityConfig: ViewabilityConfig;
const packageViewabilityConfig: VirtualizedLists.ViewabilityConfig =
  viewabilityConfig;

function FeedList(props: FlatListProps<Item>): React.ReactNode {
  return <FlatList {...props} />;
}
