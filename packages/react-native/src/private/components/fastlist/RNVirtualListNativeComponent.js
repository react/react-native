/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @format
 */

import type {ViewProps} from '../../../../Libraries/Components/View/ViewPropTypes';
import type {
  DirectEventHandler,
  Double,
  Float,
  Int32,
  WithDefault,
} from '../../../../Libraries/Types/CodegenTypes';
import type {HostComponent} from '../../types/HostComponent';

import codegenNativeCommands from '../../../../Libraries/Utilities/codegenNativeCommands';
import codegenNativeComponent from '../../../../Libraries/Utilities/codegenNativeComponent';
import * as React from 'react';

export type FastListBindSlotsEvent = Readonly<{
  slotIndices: ReadonlyArray<Int32>,
  itemIndices: ReadonlyArray<Int32>,
  visibleFirst: Int32,
  visibleLast: Int32,
  synchronous: boolean,
}>;

export type FastListScrollEvent = Readonly<{
  contentInset: Readonly<{
    bottom: Double,
    left: Double,
    right: Double,
    top: Double,
  }>,
  contentOffset: Readonly<{
    x: Double,
    y: Double,
  }>,
  contentSize: Readonly<{
    height: Double,
    width: Double,
  }>,
  layoutMeasurement: Readonly<{
    height: Double,
    width: Double,
  }>,
  velocity: Readonly<{
    x: Double,
    y: Double,
  }>,
  zoomScale: Double,
}>;

type RNVirtualListNativeProps = Readonly<{
  ...ViewProps,
  itemCount: Int32,
  itemTypes?: ReadonlyArray<Int32>,
  estimatedItemSize?: WithDefault<Float, 200>,
  poolSize?: WithDefault<Int32, 32>,
  contentPaddingTop?: WithDefault<Float, 0>,
  contentPaddingBottom?: WithDefault<Float, 0>,
  showsVerticalScrollIndicator?: WithDefault<boolean, true>,
  scrollEnabled?: WithDefault<boolean, true>,
  hasHeader?: WithDefault<boolean, false>,
  hasFooter?: WithDefault<boolean, false>,
  hasJsScrollListener?: WithDefault<boolean, false>,
  scrollEventThrottle?: WithDefault<Int32, 1>,
  onBindSlots?: ?DirectEventHandler<FastListBindSlotsEvent>,
  onScroll?: ?DirectEventHandler<FastListScrollEvent>,
  onScrollBeginDrag?: ?DirectEventHandler<FastListScrollEvent>,
  onScrollEndDrag?: ?DirectEventHandler<FastListScrollEvent>,
  onMomentumScrollBegin?: ?DirectEventHandler<FastListScrollEvent>,
  onMomentumScrollEnd?: ?DirectEventHandler<FastListScrollEvent>,
}>;

export type RNVirtualListNativeComponentType =
  HostComponent<RNVirtualListNativeProps>;

interface NativeCommands {
  readonly scrollToOffset: (
    viewRef: React.ElementRef<RNVirtualListNativeComponentType>,
    offset: Float,
    animated: boolean,
  ) => void;
  readonly scrollToIndex: (
    viewRef: React.ElementRef<RNVirtualListNativeComponentType>,
    index: Int32,
    viewPosition: Float,
    viewOffset: Float,
    animated: boolean,
  ) => void;
  readonly flashScrollIndicators: (
    viewRef: React.ElementRef<RNVirtualListNativeComponentType>,
  ) => void;
}

export const Commands: NativeCommands = codegenNativeCommands<NativeCommands>({
  supportedCommands: [
    'scrollToOffset',
    'scrollToIndex',
    'flashScrollIndicators',
  ],
});

export default codegenNativeComponent<RNVirtualListNativeProps>(
  'RNVirtualList',
) as HostComponent<RNVirtualListNativeProps>;
