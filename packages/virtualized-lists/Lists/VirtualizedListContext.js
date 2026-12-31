/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @format
 */

import type VirtualizedList from './VirtualizedList';

import * as React from 'react';
import {createContext, useContext, useMemo} from 'react';
import {useModalLayer} from 'react-native/Libraries/Modal/ModalLayer';

export type Context = Readonly<{
  cellKey: ?string,
  getScrollMetrics: () => {
    contentLength: number,
    dOffset: number,
    dt: number,
    offset: number,
    timestamp: number,
    velocity: number,
    visibleLength: number,
    zoomScale: number,
  },
  horizontal: ?boolean,
  getOutermostParentListRef: () => VirtualizedList,
  registerAsNestedChild: (v: {
    cellKey: string,
    horizontal?: boolean,
    ref: VirtualizedList,
  }) => void,
  unregisterAsNestedChild: (v: {ref: VirtualizedList}) => void,
  getCellVisibilityByKey?: (cellKey: string) => ?boolean,
  // Enclosing `Modal` layer so a list inside a `Modal` ignores a parent list
  // behind it; typed `unknown` to keep `ModalLayer` out of the public API
  modalLayer?: unknown,
  ...
}>;

export const VirtualizedListContext: React.Context<?Context> =
  createContext(null);
if (__DEV__) {
  VirtualizedListContext.displayName = 'VirtualizedListContext';
}

/**
 * Resets the context. Intended for use by portal-like components.
 */
export function VirtualizedListContextResetter({
  children,
}: {
  children: React.Node,
}): React.Node {
  return (
    <VirtualizedListContext.Provider value={null}>
      {children}
    </VirtualizedListContext.Provider>
  );
}

/**
 * Sets the context with memoization. Intended to be used by `VirtualizedList`.
 *
 * Also reads the enclosing `Modal` layer and passes it to `renderContents`,
 * which class-based `VirtualizedList` uses instead of `children` so it
 * receives the layer without an extra wrapper component.
 */
export function VirtualizedListContextProvider({
  children,
  renderContents,
  value,
}: {
  children?: React.Node,
  renderContents?: (modalLayer: unknown) => React.Node,
  value: Context,
}): React.Node {
  const modalLayer = useModalLayer();
  // Avoid setting a newly created context object if the values are identical.
  const context = useMemo(
    () => ({
      cellKey: null,
      getScrollMetrics: value.getScrollMetrics,
      horizontal: value.horizontal,
      getOutermostParentListRef: value.getOutermostParentListRef,
      registerAsNestedChild: value.registerAsNestedChild,
      unregisterAsNestedChild: value.unregisterAsNestedChild,
      getCellVisibilityByKey: value.getCellVisibilityByKey,
      modalLayer,
    }),
    [
      value.getScrollMetrics,
      value.horizontal,
      value.getOutermostParentListRef,
      value.registerAsNestedChild,
      value.unregisterAsNestedChild,
      value.getCellVisibilityByKey,
      modalLayer,
    ],
  );
  return (
    <VirtualizedListContext.Provider value={context}>
      {renderContents != null ? renderContents(modalLayer) : children}
    </VirtualizedListContext.Provider>
  );
}

/**
 * Sets the `cellKey`. Intended to be used by `VirtualizedList` for each cell.
 */
export function VirtualizedListCellContextProvider({
  cellKey,
  children,
}: {
  cellKey: string,
  children: React.Node,
}): React.Node {
  // Avoid setting a newly created context object if the values are identical.
  const currContext = useContext(VirtualizedListContext);
  const context = useMemo(
    () => (currContext == null ? null : {...currContext, cellKey}),
    [currContext, cellKey],
  );
  return (
    <VirtualizedListContext.Provider value={context}>
      {children}
    </VirtualizedListContext.Provider>
  );
}
