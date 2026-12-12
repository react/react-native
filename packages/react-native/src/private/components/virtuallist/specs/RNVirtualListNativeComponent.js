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

export type RNVirtualListNativeProps = Readonly<{
  ...ViewProps,
  itemCount?: WithDefault<Int32, 0>,
  itemKeys?: ReadonlyArray<string>,
  slotCount?: WithDefault<Int32, 20>,
  estimatedItemHeight?: WithDefault<Float, 100>,
  prefetchDistance?: WithDefault<Float, 400>,
  contentInsetTop?: WithDefault<Float, 0>,
  contentInsetBottom?: WithDefault<Float, 0>,
  showsVerticalScrollIndicator?: WithDefault<boolean, true>,
  onBindSlots?: ?DirectEventHandler<NativeBindSlotsEvent>,
  onScroll?: ?DirectEventHandler<NativeVirtualListScrollEvent>,
  onEndReached?: ?DirectEventHandler<NativeEndReachedEvent>,
}>;

type NativeType = HostComponent<RNVirtualListNativeProps>;

interface NativeCommands {
  readonly scrollToIndex: (
    viewRef: React.ElementRef<NativeType>,
    index: Int32,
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
