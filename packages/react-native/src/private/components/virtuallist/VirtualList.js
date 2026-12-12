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
  NativeStartReachedEvent,
  NativeVirtualListScrollEvent,
  NativeVisibleRangeEvent,
} from './specs/RNVirtualListNativeComponent';

import Animated from '../../../../Libraries/Animated/Animated';
import RefreshControl from '../../../../Libraries/Components/RefreshControl/RefreshControl';
import View from '../../../../Libraries/Components/View/View';
import {flushSync} from '../../../../Libraries/ReactNative/RendererImplementation';
import StyleSheet from '../../../../Libraries/StyleSheet/StyleSheet';
import Dimensions from '../../../../Libraries/Utilities/Dimensions';
import Platform from '../../../../Libraries/Utilities/Platform';
import RNVirtualListNativeComponent, {
  Commands,
} from './specs/RNVirtualListNativeComponent';
import RNVirtualListSlotNativeComponent from './specs/RNVirtualListSlotNativeComponent';
import * as React from 'react';
import {
  useCallback,
  useEffect,
  useImperativeHandle,
  useMemo,
  useRef,
  useState,
} from 'react';

export type VirtualListRenderItemInfo<ItemT> = Readonly<{
  item: ItemT,
  index: number,
}>;

export type VirtualListViewToken<ItemT> = Readonly<{
  item: ItemT,
  key: string,
  index: number,
  isViewable: boolean,
}>;

export type VirtualListViewabilityConfig = Readonly<{
  minimumViewTime?: number,
  viewAreaCoveragePercentThreshold?: number,
  itemVisiblePercentThreshold?: number,
  waitForInteraction?: boolean,
}>;

export type VirtualListViewableItemsChangedInfo<ItemT> = Readonly<{
  viewableItems: ReadonlyArray<VirtualListViewToken<ItemT>>,
  changed: ReadonlyArray<VirtualListViewToken<ItemT>>,
}>;

export type VirtualListViewabilityConfigCallbackPair<ItemT> = Readonly<{
  viewabilityConfig: VirtualListViewabilityConfig,
  onViewableItemsChanged: ?(
    info: VirtualListViewableItemsChangedInfo<ItemT>,
  ) => void,
}>;

export type VirtualListRef = Readonly<{
  scrollToIndex: (
    params: Readonly<{
      index: number,
      viewPosition?: number,
      viewOffset?: number,
      animated?: boolean,
    }>,
  ) => void,
  scrollToItem: (
    params: Readonly<{
      item: unknown,
      viewPosition?: number,
      viewOffset?: number,
      animated?: boolean,
    }>,
  ) => void,
  scrollToOffset: (
    params: Readonly<{offset: number, animated?: boolean}>,
  ) => void,
  scrollToEnd: (params?: Readonly<{animated?: boolean}>) => void,
}>;

type ComponentOrNode = React.ComponentType<{}> | React.Node;
type ScrollHandler =
  | ((event: NativeSyntheticEvent<NativeVirtualListScrollEvent>) => void)
  | Readonly<{__isNative?: boolean, ...}>;

export type VirtualListProps<ItemT> = Readonly<{
  data: ?ReadonlyArray<ItemT>,
  renderItem: (info: VirtualListRenderItemInfo<ItemT>) => React.Node,
  /**
   * Stable unique key per item. Used by the native layout engine to preserve
   * cached heights and maintain visible content position across insertions,
   * prepends, and deletions without disabling slot recycling.
   */
  keyExtractor?: ?(item: ItemT, index: number) => string,
  /**
   * Returns a row-shape type identifier (e.g., `'text'`, `'media'`, `'quote'`)
   * so recycled slots prefer matching item subtrees.
   */
  getItemType?: ?(item: ItemT, index: number) => string | number,
  extraData?: unknown,
  estimatedItemSize?: number,
  slotCount?: number,
  prefetchDistance?: number,
  horizontal?: boolean,
  inverted?: boolean,
  numColumns?: number,
  columnWrapperStyle?: ViewStyleProp,
  stickyHeaderIndices?: ?ReadonlyArray<number>,
  contentInsetTop?: number,
  contentInsetBottom?: number,
  contentContainerStyle?: ViewStyleProp,
  scrollEnabled?: boolean,
  showsVerticalScrollIndicator?: boolean,
  showsHorizontalScrollIndicator?: boolean,
  ListHeaderComponent?: ?ComponentOrNode,
  ListHeaderComponentStyle?: ViewStyleProp,
  ListFooterComponent?: ?ComponentOrNode,
  ListFooterComponentStyle?: ViewStyleProp,
  ListEmptyComponent?: ?ComponentOrNode,
  ItemSeparatorComponent?: ?React.ComponentType<{}>,
  refreshing?: ?boolean,
  onRefresh?: ?() => void,
  refreshControl?: ?React.MixedElement,
  onEndReached?: ?(info: Readonly<{distanceFromEnd: number}>) => void,
  onEndReachedThreshold?: number,
  onStartReached?: ?(info: Readonly<{distanceFromStart: number}>) => void,
  onStartReachedThreshold?: number,
  onViewableItemsChanged?: ?(
    info: VirtualListViewableItemsChangedInfo<ItemT>,
  ) => void,
  viewabilityConfig?: ?VirtualListViewabilityConfig,
  viewabilityConfigCallbackPairs?: ?ReadonlyArray<
    VirtualListViewabilityConfigCallbackPair<ItemT>,
  >,
  onScroll?: ?ScrollHandler,
  onScrollBeginDrag?: ?(
    event: NativeSyntheticEvent<NativeVirtualListScrollEvent>,
  ) => void,
  onScrollEndDrag?: ?(
    event: NativeSyntheticEvent<NativeVirtualListScrollEvent>,
  ) => void,
  onMomentumScrollBegin?: ?(
    event: NativeSyntheticEvent<NativeVirtualListScrollEvent>,
  ) => void,
  onMomentumScrollEnd?: ?(
    event: NativeSyntheticEvent<NativeVirtualListScrollEvent>,
  ) => void,
  style?: ViewStyleProp,
  testID?: ?string,
  ref?: React.RefSetter<VirtualListRef>,
}>;

const DEFAULT_ESTIMATED_ITEM_SIZE = 100;
const DEFAULT_PREFETCH_DISTANCE = 400;
const MIN_ADAPTIVE_SLOTS = 36;
const MAX_ADAPTIVE_SLOTS = 48;
const EMPTY_KEYS: ReadonlyArray<string> = [];
const EMPTY_INT_ARRAY: ReadonlyArray<number> = [];
const HEADER_KEY = '__rn_vl_header__';
const FOOTER_KEY = '__rn_vl_footer__';
const HEADER_TYPE = -2;
const FOOTER_TYPE = -3;

const AnimatedRNVirtualList = Animated.createAnimatedComponent(
  RNVirtualListNativeComponent,
);

function areDepsEqual(
  a: ReadonlyArray<unknown>,
  b: ReadonlyArray<unknown>,
): boolean {
  if (a.length !== b.length) {
    return false;
  }
  for (let i = 0; i < a.length; i++) {
    if (!Object.is(a[i], b[i])) {
      return false;
    }
  }
  return true;
}

/**
 * Like `useState`, but automatically resets to `initialState` whenever `deps`
 * change (for example `[item.id]`) so recycled list rows do not leak local
 * component state across items.
 */
export function useRecyclingState<T>(
  initialState: T | (() => T),
  deps: ReadonlyArray<unknown>,
  resetCallback?: () => void,
): [T, React.Dispatch<React.SetStateAction<T>>] {
  const [state, setState] = useState<T>(initialState);
  const [prevDeps, setPrevDeps] = useState<ReadonlyArray<unknown>>(deps);

  if (!areDepsEqual(deps, prevDeps)) {
    setPrevDeps(deps);
    const nextValue: T =
      typeof initialState === 'function'
        ? // $FlowFixMe[incompatible-use] Function initializer check
          initialState()
        : initialState;
    setState(nextValue);
    resetCallback?.();
  }

  return [state, setState];
}

function renderComponentOrNode(component: ?ComponentOrNode): React.Node {
  if (component == null) {
    return null;
  }
  if (React.isValidElement(component)) {
    // $FlowFixMe[incompatible-type] Narrowed by React.isValidElement
    return component;
  }
  if (typeof component === 'function') {
    const Comp: React.ComponentType<{}> =
      // $FlowFixMe[incompatible-type] Narrowed to component function
      component;
    return <Comp />;
  }
  // $FlowFixMe[incompatible-type] Remaining branches are React.Node primitives/iterables
  return component;
}

function computeAdaptiveSlotCount(
  estimatedItemSize: number,
  horizontal: boolean,
): number {
  const win = Dimensions.get('window');
  const viewport = horizontal ? win.width : win.height;
  const safeSize = Math.max(24, estimatedItemSize);
  const computed = Math.ceil((viewport / safeSize) * 5.0);
  return Math.max(MIN_ADAPTIVE_SLOTS, Math.min(MAX_ADAPTIVE_SLOTS, computed));
}

function extractNumber(value: unknown): number {
  return typeof value === 'number' && Number.isFinite(value) ? value : 0;
}

type SlotProps = Readonly<{
  slotIndex: number,
  boundItemIndex: number,
  horizontal: boolean,
  inverted: boolean,
  extraData: unknown,
  crossAxisPaddingStyle: ?ViewStyleProp,
  renderRowAtIndex: (rowIndex: number) => React.Node,
}>;

const VirtualListSlot = React.memo(function VirtualListSlot({
  slotIndex,
  boundItemIndex,
  horizontal,
  inverted,
  crossAxisPaddingStyle,
  renderRowAtIndex,
}: SlotProps): React.Node {
  const content = boundItemIndex >= 0 ? renderRowAtIndex(boundItemIndex) : null;

  const slotStyle = inverted
    ? [
        horizontal ? styles.invertedHorizontal : styles.invertedVertical,
        crossAxisPaddingStyle,
      ]
    : crossAxisPaddingStyle;

  return (
    <RNVirtualListSlotNativeComponent
      slotIndex={slotIndex}
      boundItemIndex={boundItemIndex}
      horizontal={horizontal}
      style={slotStyle}>
      {content}
    </RNVirtualListSlotNativeComponent>
  );
});

function createInitialSlots(
  slotCount: number,
  rowCount: number,
): Array<number> {
  const slots = new Array<number>(slotCount);
  const initialBound = Math.min(slotCount, rowCount);
  for (let i = 0; i < slotCount; i++) {
    slots[i] = i < initialBound ? i : -1;
  }
  return slots;
}

export default function VirtualList<ItemT>({
  data,
  renderItem,
  keyExtractor,
  getItemType,
  extraData,
  estimatedItemSize = DEFAULT_ESTIMATED_ITEM_SIZE,
  slotCount: slotCountProp,
  prefetchDistance = DEFAULT_PREFETCH_DISTANCE,
  horizontal = false,
  inverted = false,
  numColumns = 1,
  columnWrapperStyle,
  stickyHeaderIndices,
  contentInsetTop = 0,
  contentInsetBottom = 0,
  contentContainerStyle,
  scrollEnabled = true,
  showsVerticalScrollIndicator = true,
  showsHorizontalScrollIndicator = true,
  ListHeaderComponent,
  ListHeaderComponentStyle,
  ListFooterComponent,
  ListFooterComponentStyle,
  ListEmptyComponent,
  ItemSeparatorComponent,
  refreshing,
  onRefresh,
  refreshControl,
  onEndReached,
  onEndReachedThreshold = 0.5,
  onStartReached,
  onStartReachedThreshold = 0.5,
  onViewableItemsChanged,
  viewabilityConfig,
  viewabilityConfigCallbackPairs,
  onScroll,
  onScrollBeginDrag,
  onScrollEndDrag,
  onMomentumScrollBegin,
  onMomentumScrollEnd,
  style,
  testID,
  ref,
}: VirtualListProps<ItemT>): React.Node {
  const columns = Math.max(1, Math.floor(numColumns));
  const slotCount = useMemo(
    () =>
      slotCountProp != null
        ? Math.max(1, Math.floor(slotCountProp))
        : computeAdaptiveSlotCount(estimatedItemSize, horizontal),
    [slotCountProp, estimatedItemSize, horizontal],
  );

  const dataLen = data?.length ?? 0;
  const hasHeader = ListHeaderComponent != null;
  const hasFooter = ListFooterComponent != null;
  const headerOffsetIndex = hasHeader ? 1 : 0;
  const dataRowCount = columns === 1 ? dataLen : Math.ceil(dataLen / columns);
  const footerIndex = hasFooter ? headerOffsetIndex + dataRowCount : -1;
  const totalRowCount =
    (hasHeader ? 1 : 0) + dataRowCount + (hasFooter ? 1 : 0);

  const nativeRef = useRef<React.ElementRef<
    typeof RNVirtualListNativeComponent,
  > | null>(null);

  // Extract padding from contentContainerStyle into leading/trailing insets and
  // cross-axis padding so drop-in FlatList styles work naturally.
  const {resolvedInsetStart, resolvedInsetEnd, crossAxisPaddingStyle} =
    useMemo(() => {
      if (contentContainerStyle == null) {
        return {
          resolvedInsetStart: contentInsetTop,
          resolvedInsetEnd: contentInsetBottom,
          crossAxisPaddingStyle: null,
        };
      }
      const flat = StyleSheet.flatten(contentContainerStyle);
      if (flat == null || typeof flat !== 'object') {
        return {
          resolvedInsetStart: contentInsetTop,
          resolvedInsetEnd: contentInsetBottom,
          crossAxisPaddingStyle: null,
        };
      }
      const pAll = extractNumber(flat.padding);
      if (horizontal) {
        const pH = extractNumber(flat.paddingHorizontal) || pAll;
        const pV = extractNumber(flat.paddingVertical) || pAll;
        const pStart = extractNumber(flat.paddingLeft) || pH;
        const pEnd = extractNumber(flat.paddingRight) || pH;
        const pTop = extractNumber(flat.paddingTop) || pV;
        const pBottom = extractNumber(flat.paddingBottom) || pV;
        return {
          resolvedInsetStart: contentInsetTop + pStart,
          resolvedInsetEnd: contentInsetBottom + pEnd,
          crossAxisPaddingStyle:
            pTop !== 0 || pBottom !== 0
              ? {paddingTop: pTop, paddingBottom: pBottom}
              : null,
        };
      }
      const pV = extractNumber(flat.paddingVertical) || pAll;
      const pH = extractNumber(flat.paddingHorizontal) || pAll;
      const pTop = extractNumber(flat.paddingTop) || pV;
      const pBottom = extractNumber(flat.paddingBottom) || pV;
      const pLeft = extractNumber(flat.paddingLeft) || pH;
      const pRight = extractNumber(flat.paddingRight) || pH;
      return {
        resolvedInsetStart: contentInsetTop + pTop,
        resolvedInsetEnd: contentInsetBottom + pBottom,
        crossAxisPaddingStyle:
          pLeft !== 0 || pRight !== 0
            ? {paddingLeft: pLeft, paddingRight: pRight}
            : null,
      };
    }, [
      contentContainerStyle,
      contentInsetTop,
      contentInsetBottom,
      horizontal,
    ]);

  const itemKeys = useMemo<ReadonlyArray<string>>(() => {
    if (keyExtractor == null || data == null) {
      return EMPTY_KEYS;
    }
    const keys = new Array<string>(totalRowCount);
    let cursor = 0;
    if (hasHeader) {
      keys[cursor++] = HEADER_KEY;
    }
    if (columns === 1) {
      for (let i = 0; i < dataLen; i++) {
        keys[cursor++] = keyExtractor(data[i], i);
      }
    } else {
      for (let r = 0; r < dataRowCount; r++) {
        const base = r * columns;
        let composite = keyExtractor(data[base], base);
        for (let c = 1; c < columns && base + c < dataLen; c++) {
          composite += '|' + keyExtractor(data[base + c], base + c);
        }
        keys[cursor++] = composite;
      }
    }
    if (hasFooter) {
      keys[cursor++] = FOOTER_KEY;
    }
    return keys;
  }, [
    keyExtractor,
    data,
    dataLen,
    dataRowCount,
    columns,
    hasHeader,
    hasFooter,
    totalRowCount,
  ]);

  const itemTypes = useMemo<ReadonlyArray<number>>(() => {
    if (getItemType == null && !hasHeader && !hasFooter) {
      return EMPTY_INT_ARRAY;
    }
    const types = new Array<number>(totalRowCount);
    const typeMap = new Map<string | number, number>();
    let nextTypeId = 0;
    let cursor = 0;
    if (hasHeader) {
      types[cursor++] = HEADER_TYPE;
    }
    if (data != null) {
      for (let r = 0; r < dataRowCount; r++) {
        if (getItemType == null) {
          types[cursor++] = 0;
        } else {
          const itemIdx = r * columns;
          const raw = getItemType(data[itemIdx], itemIdx);
          let id = typeMap.get(raw);
          if (id == null) {
            id = nextTypeId++;
            typeMap.set(raw, id);
          }
          types[cursor++] = id;
        }
      }
    }
    if (hasFooter) {
      types[cursor++] = FOOTER_TYPE;
    }
    return types;
  }, [
    getItemType,
    data,
    dataRowCount,
    columns,
    hasHeader,
    hasFooter,
    totalRowCount,
  ]);

  const resolvedStickyIndices = useMemo<ReadonlyArray<number>>(
    () =>
      stickyHeaderIndices != null && stickyHeaderIndices.length > 0
        ? stickyHeaderIndices
        : EMPTY_INT_ARRAY,
    [stickyHeaderIndices],
  );

  const [slotItems, setSlotItems] = useState<Array<number>>(() =>
    createInitialSlots(slotCount, totalRowCount),
  );
  const [prevItemKeys, setPrevItemKeys] =
    useState<ReadonlyArray<string>>(itemKeys);

  // Remap existing slot bindings to their items' new indices in the same render
  // when keyed data changes (prepend/insert/delete) so slots keep showing the
  // same items without losing recycling or flashing.
  if (itemKeys !== prevItemKeys) {
    setPrevItemKeys(itemKeys);
    if (prevItemKeys.length > 0 && itemKeys.length > 0) {
      const keyToNewIndex = new Map<string, number>();
      for (let i = 0; i < itemKeys.length; i++) {
        keyToNewIndex.set(itemKeys[i], i);
      }
      const remapped = new Array<number>(slotCount);
      let changed = slotItems.length !== slotCount;
      for (let s = 0; s < slotCount; s++) {
        const prevIdx = s < slotItems.length ? slotItems[s] : -1;
        let nextIdx = -1;
        if (prevIdx >= 0 && prevIdx < prevItemKeys.length) {
          const mapped = keyToNewIndex.get(prevItemKeys[prevIdx]);
          if (mapped != null) {
            nextIdx = mapped;
          }
        }
        remapped[s] = nextIdx;
        if (nextIdx !== prevIdx) {
          changed = true;
        }
      }
      if (changed) {
        setSlotItems(remapped);
      }
    } else if (prevItemKeys.length === 0 && itemKeys.length > 0) {
      // Pre-bind slots immediately when transitioning from empty -> populated
      // (e.g. initial network fetch completing) to avoid an extra round-trip.
      setSlotItems(createInitialSlots(slotCount, totalRowCount));
    } else if (itemKeys.length === 0) {
      setSlotItems(createInitialSlots(slotCount, 0));
    }
  }

  // Resize slot array cleanly if slotCount changes, or clamp out-of-range
  // bindings when data shrinks.
  const normalizedSlotItems = useMemo(() => {
    let changed = slotItems.length !== slotCount;
    if (!changed) {
      for (let i = 0; i < slotItems.length; i++) {
        if (slotItems[i] >= totalRowCount) {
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
      next[i] = prev >= 0 && prev < totalRowCount ? prev : -1;
    }
    return next;
  }, [slotItems, slotCount, totalRowCount]);

  useImperativeHandle(
    ref,
    () => ({
      scrollToIndex: ({
        index,
        viewPosition = 0,
        viewOffset = 0,
        animated = true,
      }) => {
        if (nativeRef.current != null && dataLen > 0) {
          const clampedDataIdx = Math.max(0, Math.min(dataLen - 1, index));
          const rowIndex =
            headerOffsetIndex + Math.floor(clampedDataIdx / columns);
          Commands.scrollToIndex(
            nativeRef.current,
            rowIndex,
            viewPosition,
            viewOffset,
            animated,
          );
        }
      },
      scrollToItem: ({
        item,
        viewPosition = 0,
        viewOffset = 0,
        animated = true,
      }) => {
        if (nativeRef.current != null && data != null) {
          let idx = -1;
          for (let i = 0; i < data.length; i++) {
            if (Object.is(data[i], item)) {
              idx = i;
              break;
            }
          }
          if (idx >= 0) {
            const rowIndex = headerOffsetIndex + Math.floor(idx / columns);
            Commands.scrollToIndex(
              nativeRef.current,
              rowIndex,
              viewPosition,
              viewOffset,
              animated,
            );
          }
        }
      },
      scrollToOffset: ({offset, animated = true}) => {
        if (nativeRef.current != null) {
          Commands.scrollToOffset(nativeRef.current, offset, animated);
        }
      },
      scrollToEnd: params => {
        if (nativeRef.current != null && totalRowCount > 0) {
          Commands.scrollToIndex(
            nativeRef.current,
            totalRowCount - 1,
            1,
            0,
            params?.animated ?? true,
          );
        }
      },
    }),
    [data, dataLen, headerOffsetIndex, columns, totalRowCount],
  );

  // Viewability tracking backed by native visible-range events.
  const viewabilityPairs = useMemo<
    ReadonlyArray<VirtualListViewabilityConfigCallbackPair<ItemT>>,
  >(() => {
    if (viewabilityConfigCallbackPairs != null) {
      return viewabilityConfigCallbackPairs;
    }
    if (onViewableItemsChanged != null) {
      return [
        {
          viewabilityConfig: viewabilityConfig ?? {},
          onViewableItemsChanged,
        },
      ];
    }
    return [];
  }, [
    viewabilityConfigCallbackPairs,
    onViewableItemsChanged,
    viewabilityConfig,
  ]);

  const prevViewableMapsRef = useRef<
    Array<Map<string, VirtualListViewToken<ItemT>>>,
  >([]);
  const viewabilityTimersRef = useRef<Array<?TimeoutID>>([]);

  useEffect(() => {
    return () => {
      for (const timer of viewabilityTimersRef.current) {
        if (timer != null) {
          clearTimeout(timer);
        }
      }
      viewabilityTimersRef.current = [];
    };
  }, []);

  const handleVisibleRangeChange = useCallback(
    (event: NativeSyntheticEvent<NativeVisibleRangeEvent>) => {
      if (viewabilityPairs.length === 0 || data == null || dataLen === 0) {
        return;
      }
      const {firstVisibleIndex, lastVisibleIndex} = event.nativeEvent;
      const emitForPair = (
        pairIdx: number,
        pair: VirtualListViewabilityConfigCallbackPair<ItemT>,
      ) => {
        const callback = pair.onViewableItemsChanged;
        if (callback == null) {
          return;
        }
        const nextMap = new Map<string, VirtualListViewToken<ItemT>>();
        const viewableItems: Array<VirtualListViewToken<ItemT>> = [];

        if (firstVisibleIndex >= 0 && lastVisibleIndex >= firstVisibleIndex) {
          const firstRow = Math.max(0, firstVisibleIndex - headerOffsetIndex);
          const lastRow = Math.min(
            dataRowCount - 1,
            lastVisibleIndex - headerOffsetIndex,
          );
          for (let r = firstRow; r <= lastRow; r++) {
            const base = r * columns;
            for (let c = 0; c < columns && base + c < dataLen; c++) {
              const idx = base + c;
              const item = data[idx];
              const key =
                keyExtractor != null ? keyExtractor(item, idx) : String(idx);
              const token: VirtualListViewToken<ItemT> = {
                item,
                key,
                index: idx,
                isViewable: true,
              };
              nextMap.set(key, token);
              viewableItems.push(token);
            }
          }
        }

        const prevMap =
          prevViewableMapsRef.current[pairIdx] ??
          new Map<string, VirtualListViewToken<ItemT>>();
        const changed: Array<VirtualListViewToken<ItemT>> = [];
        for (const [k, token] of nextMap) {
          if (!prevMap.has(k)) {
            changed.push(token);
          }
        }
        for (const [k, token] of prevMap) {
          if (!nextMap.has(k)) {
            changed.push({
              item: token.item,
              key: token.key,
              index: token.index,
              isViewable: false,
            });
          }
        }
        prevViewableMapsRef.current[pairIdx] = nextMap;
        if (changed.length > 0) {
          callback({viewableItems, changed});
        }
      };

      for (let i = 0; i < viewabilityPairs.length; i++) {
        const pair = viewabilityPairs[i];
        const minTime = pair.viewabilityConfig.minimumViewTime ?? 0;
        const existingTimer = viewabilityTimersRef.current[i];
        if (existingTimer != null) {
          clearTimeout(existingTimer);
          viewabilityTimersRef.current[i] = null;
        }
        if (minTime > 0) {
          viewabilityTimersRef.current[i] = setTimeout(() => {
            viewabilityTimersRef.current[i] = null;
            emitForPair(i, pair);
          }, minTime);
        } else {
          emitForPair(i, pair);
        }
      }
    },
    [
      viewabilityPairs,
      data,
      dataLen,
      dataRowCount,
      columns,
      headerOffsetIndex,
      keyExtractor,
    ],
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

      if (synchronous && typeof flushSync === 'function') {
        flushSync(applyUpdate);
      } else {
        applyUpdate();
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

  const handleStartReached = useCallback(
    (event: NativeSyntheticEvent<NativeStartReachedEvent>) => {
      onStartReached?.({
        distanceFromStart: event.nativeEvent.distanceFromStart,
      });
    },
    [onStartReached],
  );

  const renderRowAtIndex = useCallback(
    (rowIndex: number): React.Node => {
      if (hasHeader && rowIndex === 0) {
        const headerNode = renderComponentOrNode(ListHeaderComponent);
        return ListHeaderComponentStyle != null ? (
          <View style={ListHeaderComponentStyle}>{headerNode}</View>
        ) : (
          headerNode
        );
      }
      if (hasFooter && rowIndex === footerIndex) {
        const footerNode = renderComponentOrNode(ListFooterComponent);
        return ListFooterComponentStyle != null ? (
          <View style={ListFooterComponentStyle}>{footerNode}</View>
        ) : (
          footerNode
        );
      }
      if (data == null) {
        return null;
      }
      const dataRow = rowIndex - headerOffsetIndex;
      if (dataRow < 0 || dataRow >= dataRowCount) {
        return null;
      }
      const isLastDataRow = dataRow === dataRowCount - 1;
      const Separator = ItemSeparatorComponent;

      if (columns === 1) {
        const itemNode = renderItem({item: data[dataRow], index: dataRow});
        if (Separator != null && !isLastDataRow) {
          return (
            <View style={horizontal ? styles.horizontalRow : undefined}>
              {itemNode}
              <Separator />
            </View>
          );
        }
        return itemNode;
      }

      const base = dataRow * columns;
      const rowCells: Array<React.Node> = [];
      for (let c = 0; c < columns && base + c < dataLen; c++) {
        const idx = base + c;
        rowCells.push(
          <React.Fragment key={c}>
            {renderItem({item: data[idx], index: idx})}
          </React.Fragment>,
        );
      }
      const rowContent = (
        <View style={[styles.columnRow, columnWrapperStyle]}>{rowCells}</View>
      );
      if (Separator != null && !isLastDataRow) {
        return (
          <View>
            {rowContent}
            <Separator />
          </View>
        );
      }
      return rowContent;
    },
    [
      hasHeader,
      hasFooter,
      footerIndex,
      headerOffsetIndex,
      data,
      dataLen,
      dataRowCount,
      columns,
      horizontal,
      renderItem,
      ListHeaderComponent,
      ListHeaderComponentStyle,
      ListFooterComponent,
      ListFooterComponentStyle,
      ItemSeparatorComponent,
      columnWrapperStyle,
    ],
  );

  const resolvedRefreshControl: ?React.MixedElement = useMemo(() => {
    if (refreshControl != null) {
      return refreshControl;
    }
    if (onRefresh != null) {
      return (
        <RefreshControl
          refreshing={Boolean(refreshing)}
          onRefresh={onRefresh}
        />
      );
    }
    return null;
  }, [refreshControl, onRefresh, refreshing]);

  const emptyNode: React.Node =
    dataLen === 0 ? (
      <View
        style={
          inverted
            ? horizontal
              ? styles.invertedHorizontal
              : styles.invertedVertical
            : undefined
        }>
        {renderComponentOrNode(ListEmptyComponent)}
      </View>
    ) : null;

  const isNativeAnimatedScroll =
    onScroll != null && typeof onScroll === 'object';

  const containerStyle = [
    styles.container,
    inverted
      ? horizontal
        ? styles.invertedHorizontal
        : styles.invertedVertical
      : null,
    style,
  ];

  const iosRefreshChild = Platform.OS === 'ios' ? resolvedRefreshControl : null;

  const slotChildren = normalizedSlotItems.map((boundItemIndex, slotIndex) => (
    <VirtualListSlot
      key={slotIndex}
      slotIndex={slotIndex}
      boundItemIndex={boundItemIndex}
      horizontal={horizontal}
      inverted={inverted}
      extraData={extraData}
      crossAxisPaddingStyle={crossAxisPaddingStyle}
      renderRowAtIndex={renderRowAtIndex}
    />
  ));

  const commonNativeProps = {
    style: containerStyle,
    testID,
    itemCount: totalRowCount,
    itemKeys,
    itemTypes,
    stickyHeaderIndices: resolvedStickyIndices,
    slotCount,
    estimatedItemHeight: estimatedItemSize,
    prefetchDistance,
    contentInsetTop: resolvedInsetStart,
    contentInsetBottom: resolvedInsetEnd,
    horizontal,
    scrollEnabled,
    showsVerticalScrollIndicator,
    showsHorizontalScrollIndicator,
    endReachedThreshold: onEndReachedThreshold,
    startReachedThreshold: onStartReachedThreshold,
    onBindSlots: handleBindSlots,
    onScrollBeginDrag,
    onScrollEndDrag,
    onMomentumScrollBegin,
    onMomentumScrollEnd,
    onEndReached: onEndReached != null ? handleEndReached : undefined,
    onStartReached: onStartReached != null ? handleStartReached : undefined,
    onVisibleRangeChange:
      viewabilityPairs.length > 0 ? handleVisibleRangeChange : undefined,
  };

  const listElement: React.Node = isNativeAnimatedScroll ? (
    <AnimatedRNVirtualList
      {...commonNativeProps}
      // $FlowFixMe[incompatible-type] Animated.createAnimatedComponent forwards native ref
      ref={nativeRef}
      // $FlowFixMe[incompatible-type] Native Animated.event scroll handler
      onScroll={onScroll}>
      {iosRefreshChild}
      {emptyNode}
      {slotChildren}
    </AnimatedRNVirtualList>
  ) : (
    <RNVirtualListNativeComponent
      {...commonNativeProps}
      ref={nativeRef}
      onScroll={typeof onScroll === 'function' ? onScroll : undefined}>
      {iosRefreshChild}
      {emptyNode}
      {slotChildren}
    </RNVirtualListNativeComponent>
  );

  if (Platform.OS === 'android' && resolvedRefreshControl != null) {
    // $FlowFixMe[incompatible-type] Mirrors ScrollView.js RefreshControl wrapping
    return React.cloneElement(
      resolvedRefreshControl,
      {style: styles.container},
      listElement,
    );
  }

  return listElement;
}

const styles = StyleSheet.create({
  container: {
    flex: 1,
    overflow: 'hidden',
  },
  columnRow: {
    flexDirection: 'row',
  },
  horizontalRow: {
    flexDirection: 'row',
  },
  invertedVertical: {
    transform: [{scaleY: -1}],
  },
  invertedHorizontal: {
    transform: [{scaleX: -1}],
  },
});
