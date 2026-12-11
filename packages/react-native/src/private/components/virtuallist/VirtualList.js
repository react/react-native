/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @format
 */

import type {ViewStyleProp} from '../../../../Libraries/StyleSheet/StyleSheet';
import type {NativeSyntheticEvent} from '../../../../Libraries/Types/CoreEventTypes';
import type {
  NativeBindSlotsEvent,
  NativeEndReachedEvent,
  NativeVirtualListScrollEvent,
} from './specs/RNVirtualListNativeComponent';

import StyleSheet from '../../../../Libraries/StyleSheet/StyleSheet';
import RNVirtualListNativeComponent, {
  Commands,
} from './specs/RNVirtualListNativeComponent';
import RNVirtualListSlotNativeComponent from './specs/RNVirtualListSlotNativeComponent';
import * as React from 'react';
import {
  startTransition,
  useCallback,
  useImperativeHandle,
  useMemo,
  useRef,
  useState,
} from 'react';

export type VirtualListRenderItemInfo<ItemT> = Readonly<{
  item: ItemT,
  index: number,
}>;

export type VirtualListRef = Readonly<{
  scrollToIndex: (
    params: Readonly<{index: number, animated?: boolean}>,
  ) => void,
  scrollToOffset: (
    params: Readonly<{offset: number, animated?: boolean}>,
  ) => void,
}>;

export type VirtualListProps<ItemT> = Readonly<{
  data: ?ReadonlyArray<ItemT>,
  renderItem: (info: VirtualListRenderItemInfo<ItemT>) => React.Node,
  estimatedItemSize?: number,
  slotCount?: number,
  prefetchDistance?: number,
  contentInsetTop?: number,
  contentInsetBottom?: number,
  showsVerticalScrollIndicator?: boolean,
  ListEmptyComponent?: ?React.Node,
  onEndReached?: ?(info: Readonly<{distanceFromEnd: number}>) => void,
  onScroll?: ?(
    event: NativeSyntheticEvent<NativeVirtualListScrollEvent>,
  ) => void,
  style?: ViewStyleProp,
  testID?: ?string,
  ref?: React.RefSetter<VirtualListRef>,
}>;

const DEFAULT_SLOT_COUNT = 20;
const DEFAULT_ESTIMATED_ITEM_SIZE = 100;
const DEFAULT_PREFETCH_DISTANCE = 400;

type SlotProps = Readonly<{
  slotIndex: number,
  boundItemIndex: number,
  renderItemAtIndex: (index: number) => React.Node,
}>;

const VirtualListSlot = React.memo(function VirtualListSlot({
  slotIndex,
  boundItemIndex,
  renderItemAtIndex,
}: SlotProps): React.Node {
  const content =
    boundItemIndex >= 0 ? renderItemAtIndex(boundItemIndex) : null;

  return (
    <RNVirtualListSlotNativeComponent
      slotIndex={slotIndex}
      boundItemIndex={boundItemIndex}>
      {content}
    </RNVirtualListSlotNativeComponent>
  );
});

function createInitialSlots(
  slotCount: number,
  itemCount: number,
): Array<number> {
  const slots = new Array<number>(slotCount);
  const initialBound = Math.min(slotCount, itemCount);
  for (let i = 0; i < slotCount; i++) {
    slots[i] = i < initialBound ? i : -1;
  }
  return slots;
}

export default function VirtualList<ItemT>({
  data,
  renderItem,
  estimatedItemSize = DEFAULT_ESTIMATED_ITEM_SIZE,
  slotCount = DEFAULT_SLOT_COUNT,
  prefetchDistance = DEFAULT_PREFETCH_DISTANCE,
  contentInsetTop = 0,
  contentInsetBottom = 0,
  showsVerticalScrollIndicator = true,
  ListEmptyComponent,
  onEndReached,
  onScroll,
  style,
  testID,
  ref,
}: VirtualListProps<ItemT>): React.Node {
  const itemCount = data?.length ?? 0;
  const nativeRef = useRef<React.ElementRef<
    typeof RNVirtualListNativeComponent,
  > | null>(null);

  const [slotItems, setSlotItems] = useState<Array<number>>(() =>
    createInitialSlots(slotCount, itemCount),
  );

  // Resize slot array cleanly if slotCount prop changes, or clamp out-of-range
  // bindings when data shrinks.
  const normalizedSlotItems = useMemo(() => {
    let changed = slotItems.length !== slotCount;
    if (!changed) {
      for (let i = 0; i < slotItems.length; i++) {
        if (slotItems[i] >= itemCount) {
          changed = true;
          break;
        }
      }
    }
    if (!changed) {
      return slotItems;
    }
    const next = new Array<number>(slotCount);
    for (let i = 0; i < slotCount; i++) {
      const prev = i < slotItems.length ? slotItems[i] : -1;
      next[i] = prev >= 0 && prev < itemCount ? prev : -1;
    }
    return next;
  }, [slotItems, slotCount, itemCount]);

  useImperativeHandle(
    ref,
    () => ({
      scrollToIndex: ({index, animated = true}) => {
        if (nativeRef.current != null) {
          Commands.scrollToIndex(nativeRef.current, index, animated);
        }
      },
      scrollToOffset: ({offset, animated = true}) => {
        if (nativeRef.current != null) {
          Commands.scrollToOffset(nativeRef.current, offset, animated);
        }
      },
    }),
    [],
  );

  const handleBindSlots = useCallback(
    (event: NativeSyntheticEvent<NativeBindSlotsEvent>) => {
      const {slotIndices, itemIndices, synchronous} = event.nativeEvent;
      const count = Math.min(slotIndices.length, itemIndices.length);
      if (count === 0) {
        return;
      }
      const applyUpdate = () => {
        setSlotItems(prev => {
          let next: ?Array<number> = null;
          for (let i = 0; i < count; i++) {
            const slotIndex = slotIndices[i];
            const itemIndex = itemIndices[i];
            if (slotIndex < 0 || slotIndex >= slotCount) {
              continue;
            }
            const current =
              next != null
                ? next[slotIndex]
                : slotIndex < prev.length
                  ? prev[slotIndex]
                  : -1;
            if (current !== itemIndex) {
              if (next == null) {
                next = new Array<number>(slotCount);
                for (let j = 0; j < slotCount; j++) {
                  next[j] = j < prev.length ? prev[j] : -1;
                }
              }
              next[slotIndex] = itemIndex;
            }
          }
          return next ?? prev;
        });
      };

      if (synchronous) {
        applyUpdate();
      } else {
        startTransition(applyUpdate);
      }
    },
    [slotCount],
  );

  const handleEndReached = useCallback(
    (event: NativeSyntheticEvent<NativeEndReachedEvent>) => {
      onEndReached?.({distanceFromEnd: event.nativeEvent.distanceFromEnd});
    },
    [onEndReached],
  );

  const renderItemAtIndex = useCallback(
    (index: number): React.Node =>
      data != null && index >= 0 && index < data.length
        ? renderItem({item: data[index], index})
        : null,
    [data, renderItem],
  );

  const emptyNode: React.Node = itemCount === 0 ? ListEmptyComponent : null;

  return (
    <RNVirtualListNativeComponent
      ref={nativeRef}
      style={[styles.container, style]}
      testID={testID}
      itemCount={itemCount}
      slotCount={slotCount}
      estimatedItemHeight={estimatedItemSize}
      prefetchDistance={prefetchDistance}
      contentInsetTop={contentInsetTop}
      contentInsetBottom={contentInsetBottom}
      showsVerticalScrollIndicator={showsVerticalScrollIndicator}
      onBindSlots={handleBindSlots}
      onScroll={onScroll}
      onEndReached={onEndReached != null ? handleEndReached : undefined}>
      {emptyNode}
      {normalizedSlotItems.map((boundItemIndex, slotIndex) => (
        <VirtualListSlot
          key={slotIndex}
          slotIndex={slotIndex}
          boundItemIndex={boundItemIndex}
          renderItemAtIndex={renderItemAtIndex}
        />
      ))}
    </RNVirtualListNativeComponent>
  );
}

const styles = StyleSheet.create({
  container: {
    flex: 1,
    overflow: 'hidden',
  },
});
