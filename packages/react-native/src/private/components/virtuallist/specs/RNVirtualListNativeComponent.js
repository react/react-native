/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @format
 */

import type {ViewProps} from '../../../../../Libraries/Components/View/ViewPropTypes';
import type {
  DirectEventHandler,
  Double,
  Float,
  Int32,
  WithDefault,
} from '../../../../../Libraries/Types/CodegenTypes';
import type {HostComponent} from '../../../types/HostComponent';

import codegenNativeCommands from '../../../../../Libraries/Utilities/codegenNativeCommands';
import codegenNativeComponent from '../../../../../Libraries/Utilities/codegenNativeComponent';
import * as React from 'react';

export type NativeBindSlotsEvent = Readonly<{
  slotIndices: ReadonlyArray<Int32>,
  itemIndices: ReadonlyArray<Int32>,
  synchronous: boolean,
}>;

export type NativeVirtualListScrollEvent = Readonly<{
  contentOffset: Readonly<{
    x: Double,
    y: Double,
  }>,
  contentSize: Readonly<{
    width: Double,
    height: Double,
  }>,
  layoutMeasurement: Readonly<{
    width: Double,
    height: Double,
  }>,
}>;

export type NativeEndReachedEvent = Readonly<{
  distanceFromEnd: Double,
}>;

export type NativeStartReachedEvent = Readonly<{
  distanceFromStart: Double,
}>;

export type NativeVisibleRangeEvent = Readonly<{
  firstVisibleIndex: Int32,
  lastVisibleIndex: Int32,
}>;

export type RNVirtualListNativeProps = Readonly<{
  ...ViewProps,
  itemCount?: WithDefault<Int32, 0>,
  itemKeys?: ReadonlyArray<string>,
  itemTypes?: ReadonlyArray<Int32>,
  stickyHeaderIndices?: ReadonlyArray<Int32>,
  slotCount?: WithDefault<Int32, 20>,
  estimatedItemHeight?: WithDefault<Float, 100>,
  prefetchDistance?: WithDefault<Float, 400>,
  contentInsetTop?: WithDefault<Float, 0>,
  contentInsetBottom?: WithDefault<Float, 0>,
  horizontal?: WithDefault<boolean, false>,
  scrollEnabled?: WithDefault<boolean, true>,
  showsVerticalScrollIndicator?: WithDefault<boolean, true>,
  showsHorizontalScrollIndicator?: WithDefault<boolean, true>,
  endReachedThreshold?: WithDefault<Float, 0.5>,
  startReachedThreshold?: WithDefault<Float, 0.5>,
  onBindSlots?: ?DirectEventHandler<NativeBindSlotsEvent>,
  onScroll?: ?DirectEventHandler<NativeVirtualListScrollEvent>,
  onScrollBeginDrag?: ?DirectEventHandler<NativeVirtualListScrollEvent>,
  onScrollEndDrag?: ?DirectEventHandler<NativeVirtualListScrollEvent>,
  onMomentumScrollBegin?: ?DirectEventHandler<NativeVirtualListScrollEvent>,
  onMomentumScrollEnd?: ?DirectEventHandler<NativeVirtualListScrollEvent>,
  onEndReached?: ?DirectEventHandler<NativeEndReachedEvent>,
  onStartReached?: ?DirectEventHandler<NativeStartReachedEvent>,
  onVisibleRangeChange?: ?DirectEventHandler<NativeVisibleRangeEvent>,
}>;

type NativeType = HostComponent<RNVirtualListNativeProps>;

interface NativeCommands {
  readonly scrollToIndex: (
    viewRef: React.ElementRef<NativeType>,
    index: Int32,
    viewPosition: Double,
    viewOffset: Double,
    animated: boolean,
  ) => void;
  readonly scrollToOffset: (
    viewRef: React.ElementRef<NativeType>,
    offset: Double,
    animated: boolean,
  ) => void;
}

export const Commands: NativeCommands = codegenNativeCommands<NativeCommands>({
  supportedCommands: ['scrollToIndex', 'scrollToOffset'],
});

export default codegenNativeComponent<RNVirtualListNativeProps>(
  'RNVirtualList',
  {
    interfaceOnly: true,
  },
) as NativeType;
