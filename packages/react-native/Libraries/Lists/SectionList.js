/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @format
 */

import type {SectionBase as _SectionBase} from '@react-native/virtualized-lists';

type DefaultSectionT = {
  // $FlowFixMe[unclear-type]
  [key: string]: any,
};

export type SectionBase<
  SectionItemT,
  SectionT = DefaultSectionT,
> = _SectionBase<SectionItemT, SectionT>;

export type {
  SectionListData,
  SectionListInstance,
  SectionListProps,
  SectionListRenderItem,
  SectionListRenderItemInfo,
  SectionListScrollParams,
} from '@react-native/virtualized-lists';
export {SectionList as default} from '@react-native/virtualized-lists';
