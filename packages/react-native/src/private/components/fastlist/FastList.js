/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow
 * @format
 */

import type {NativeSyntheticEvent} from '../../../../Libraries/Types/CoreEventTypes';
import type {
  FastListBindSlotsEvent,
  FastListScrollEvent,
  RNVirtualListNativeComponentType,
} from './RNVirtualListNativeComponent';

import RefreshControl from '../../../../Libraries/Components/RefreshControl/RefreshControl';
import View from '../../../../Libraries/Components/View/View';
import {
  findNodeHandle,
  flushSync,
} from '../../../../Libraries/ReactNative/RendererImplementation';
import StyleSheet from '../../../../Libraries/StyleSheet/StyleSheet';
import Dimensions from '../../../../Libraries/Utilities/Dimensions';
import Platform from '../../../../Libraries/Utilities/Platform';
import RNVirtualList, {
  Commands as RNVirtualListCommands,
} from './RNVirtualListNativeComponent';
import RNVirtualListSlot from './RNVirtualListSlotNativeComponent';
import * as React from 'react';
import {
  cloneElement,
  forwardRef,
  isValidElement,
  memo,
  useCallback,
  useImperativeHandle,
  useMemo,
  useRef,
  useState,
} from 'react';

const DEFAULT_POOL_SIZE = 44;
const NOOP_SEPARATORS = {
  highlight: () => {},
  unhighlight: () => {},
  updateProps: () => {},
};

const styles = StyleSheet.create({
  list: {
    flexGrow: 1,
    flexShrink: 1,
    flexDirection: 'column',
    overflow: 'hidden',
  },
  slot: {
    position: 'absolute',
    left: 0,
    right: 0,
    top: 0,
  },
});

type SlotProps = {
  slotIndex: number,
  itemIndex: number,
  data: any,
  getItem: (data: any, index: number) => any,
  itemCount: number,
  renderItem: ?(info: any) => React.Node,
  ListItemComponent: any,
  CellRendererComponent: any,
  ItemSeparatorComponent: any,
  extraData: any,
};

const FastListSlot = memo(function FastListSlot({
  slotIndex,
  itemIndex,
  data,
  getItem,
  itemCount,
  renderItem,
  ListItemComponent,
  CellRendererComponent,
  ItemSeparatorComponent,
}: SlotProps): React.Node {
  let content: React.Node = null;
  if (itemIndex >= 0 && itemIndex < itemCount) {
    const item = getItem(data, itemIndex);
    const info = {
      item,
      index: itemIndex,
      separators: NOOP_SEPARATORS,
    };
    let element: React.Node = null;
    if (ListItemComponent != null) {
      element = isValidElement(ListItemComponent) ? (
        ListItemComponent
      ) : (
        // $FlowFixMe[not-a-component]
        <ListItemComponent {...info} />
      );
    } else if (renderItem != null) {
      element = renderItem(info);
    }

    const separator =
      ItemSeparatorComponent != null && itemIndex < itemCount - 1 ? (
        isValidElement(ItemSeparatorComponent) ? (
          ItemSeparatorComponent
        ) : (
          // $FlowFixMe[not-a-component]
          <ItemSeparatorComponent highlighted={false} leadingItem={item} />
        )
      ) : null;

    if (CellRendererComponent != null) {
      content = (
        <CellRendererComponent
          index={itemIndex}
          item={item}
          cellKey={String(itemIndex)}>
          {element}
          {separator}
        </CellRendererComponent>
      );
    } else if (separator != null) {
      content = (
        <>
          {element}
          {separator}
        </>
      );
    } else {
      content = element;
    }
  }

  return (
    <RNVirtualListSlot
      slotIndex={slotIndex}
      itemIndex={itemIndex}
      collapsable={false}
      style={styles.slot}>
      {content}
    </RNVirtualListSlot>
  );
});

const FastList: component(ref?: React.RefSetter<any>, ...props: any) =
  forwardRef(function FastList(props: any, ref: any): React.Node {
    const {
      data,
      getItem,
      getItemCount,
      getItemType,
      renderItem,
      ListItemComponent,
      CellRendererComponent,
      ItemSeparatorComponent,
      ListHeaderComponent,
      ListHeaderComponentStyle,
      ListFooterComponent,
      ListFooterComponentStyle,
      ListEmptyComponent,
      extraData,
      initialNumToRender,
      refreshControl,
      refreshing,
      onRefresh,
      progressViewOffset,
      onScroll,
      onScrollBeginDrag,
      onScrollEndDrag,
      onMomentumScrollBegin,
      onMomentumScrollEnd,
      onLayout,
      showsVerticalScrollIndicator,
      scrollEnabled,
      scrollEventThrottle,
      style,
      contentContainerStyle,
      testID,
    } = props;

    const itemCount: number = getItemCount(data);
    const typeRegistryRef = useRef<Map<string | number, number>>(new Map());
    const itemTypes = useMemo(() => {
      if (typeof getItemType !== 'function' || itemCount <= 0) {
        return undefined;
      }
      const registry = typeRegistryRef.current;
      const result = new Array<number>(itemCount);
      for (let i = 0; i < itemCount; i++) {
        const key = getItemType(getItem(data, i), i);
        let id = registry.get(key);
        if (id === undefined) {
          id = registry.size;
          registry.set(key, id);
        }
        result[i] = id;
      }
      return result;
    }, [data, getItem, getItemType, itemCount]);
    const poolSize = useMemo(() => {
      const init =
        typeof initialNumToRender === 'number' && initialNumToRender > 0
          ? initialNumToRender
          : 8;
      return Math.max(DEFAULT_POOL_SIZE, Math.min(52, init + 28));
    }, [initialNumToRender]);

    // Pre-bind initial items into slots 0..min(itemCount, initCount)-1 on first render so frame 0
    // already renders visible items with zero extra JS roundtrips!
    const [slotItems, setSlotItems] = useState<Array<number>>(() => {
      const init = new Array<number>(poolSize).fill(-1);
      const initialCount = Math.min(
        itemCount,
        poolSize,
        typeof initialNumToRender === 'number' && initialNumToRender > 0
          ? initialNumToRender + 10
          : 16,
      );
      for (let i = 0; i < initialCount; i++) {
        init[i] = i;
      }
      return init;
    });

    const nativeRef = useRef<?React.ElementRef<RNVirtualListNativeComponentType>>(
      null,
    );
    const sentEndForCountRef = useRef<number>(-1);
    const prevVisibleRef = useRef<{first: number, last: number}>({
      first: 0,
      last: -1,
    });
    const latestPropsRef = useRef(props);
    latestPropsRef.current = props;

    useImperativeHandle(
      ref,
      () => ({
        scrollTo: (params?: ?{x?: number, y?: number, animated?: ?boolean}) => {
          const node = nativeRef.current;
          if (node != null && params != null) {
            RNVirtualListCommands.scrollToOffset(
              node,
              params.y ?? 0,
              params.animated !== false,
            );
          }
        },
        scrollToOffset: (params?: ?{animated?: ?boolean, offset: number}) => {
          const node = nativeRef.current;
          if (node != null && params != null) {
            RNVirtualListCommands.scrollToOffset(
              node,
              params.offset ?? 0,
              params.animated !== false,
            );
          }
        },
        scrollToIndex: (params: {
          animated?: ?boolean,
          index: number,
          viewOffset?: number,
          viewPosition?: number,
        }) => {
          const node = nativeRef.current;
          if (node != null) {
            RNVirtualListCommands.scrollToIndex(
              node,
              params.index,
              params.viewPosition ?? 0,
              params.viewOffset ?? 0,
              params.animated !== false,
            );
          }
        },
        scrollToEnd: (params?: ?{animated?: ?boolean}) => {
          const node = nativeRef.current;
          const curCount = latestPropsRef.current.getItemCount(
            latestPropsRef.current.data,
          );
          if (node != null && curCount > 0) {
            RNVirtualListCommands.scrollToIndex(
              node,
              curCount - 1,
              1,
              0,
              params?.animated !== false,
            );
          }
        },
        flashScrollIndicators: () => {
          const node = nativeRef.current;
          if (node != null) {
            RNVirtualListCommands.flashScrollIndicators(node);
          }
        },
        getScrollableNode: () => {
          const node = nativeRef.current;
          return node != null ? findNodeHandle(node) : null;
        },
        getScrollRef: () => nativeRef.current,
        setNativeProps: (nativeProps: any) => {
          // $FlowFixMe[prop-missing]
          nativeRef.current?.setNativeProps?.(nativeProps);
        },
      }),
      [],
    );

    const notifyVisibilityAndEndReached = useCallback(
      (visibleFirst: number, visibleLast: number) => {
        const p = latestPropsRef.current;
        const count = p.getItemCount(p.data);
        if (count <= 0) {
          return;
        }

        // End reached check
        if (p.onEndReached != null && sentEndForCountRef.current !== count) {
          const threshold = p.onEndReachedThreshold ?? 2;
          const itemsLeft = count - 1 - visibleLast;
          if (itemsLeft <= Math.max(2, Math.ceil(threshold * 4))) {
            sentEndForCountRef.current = count;
            p.onEndReached({distanceFromEnd: itemsLeft});
          }
        }

        // Lightweight viewability notification
        const hasCallbacks =
          p.onViewableItemsChanged != null ||
          (p.viewabilityConfigCallbackPairs != null &&
            p.viewabilityConfigCallbackPairs.length > 0);
        if (!hasCallbacks) {
          return;
        }
        const prev = prevVisibleRef.current;
        if (prev.first === visibleFirst && prev.last === visibleLast) {
          return;
        }
        prevVisibleRef.current = {first: visibleFirst, last: visibleLast};

        const makeToken = (index: number, isViewable: boolean) => {
          const item = p.getItem(p.data, index);
          const key =
            p.keyExtractor != null
              ? p.keyExtractor(item, index)
              : String(item?.key ?? item?.id ?? index);
          return {index, item, key, isViewable};
        };

        const viewableItems = [];
        const changed = [];
        for (let i = visibleFirst; i <= visibleLast; i++) {
          if (i >= 0 && i < count) {
            const token = makeToken(i, true);
            viewableItems.push(token);
            if (i < prev.first || i > prev.last) {
              changed.push(token);
            }
          }
        }
        for (let i = prev.first; i <= prev.last; i++) {
          if (i >= 0 && i < count && (i < visibleFirst || i > visibleLast)) {
            changed.push(makeToken(i, false));
          }
        }
        if (changed.length > 0) {
          if (p.viewabilityConfigCallbackPairs != null) {
            for (const pair of p.viewabilityConfigCallbackPairs) {
              pair.onViewableItemsChanged?.({viewableItems, changed});
            }
          } else {
            p.onViewableItemsChanged?.({viewableItems, changed});
          }
        }
      },
      [],
    );

    const handleBindSlots = useCallback(
      (event: NativeSyntheticEvent<FastListBindSlotsEvent>) => {
        const {slotIndices, itemIndices, visibleFirst, visibleLast, synchronous} =
          event.nativeEvent;
        const applyUpdate = () => {
          setSlotItems(prev => {
            let next: ?Array<number> = null;
            for (let i = 0; i < slotIndices.length; i++) {
              const slotIndex = slotIndices[i];
              const itemIndex = itemIndices[i];
              if (
                slotIndex >= 0 &&
                slotIndex < prev.length &&
                prev[slotIndex] !== itemIndex
              ) {
                if (next == null) {
                  next = prev.slice();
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
        notifyVisibilityAndEndReached(visibleFirst, visibleLast);
      },
      [notifyVisibilityAndEndReached],
    );

    const handleScroll = useCallback(
      (event: NativeSyntheticEvent<FastListScrollEvent>) => {
        latestPropsRef.current.onScroll?.(event);
      },
      [],
    );

    const {listStyle, contentPaddingTop, contentPaddingBottom} = useMemo(() => {
      const flatStyle: any = StyleSheet.flatten(style);
      const flatContent: any = StyleSheet.flatten(contentContainerStyle);
      const padTop =
        (typeof flatStyle?.paddingTop === 'number' ? flatStyle.paddingTop : 0) +
        (typeof flatStyle?.paddingVertical === 'number'
          ? flatStyle.paddingVertical
          : 0) +
        (typeof flatContent?.paddingTop === 'number'
          ? flatContent.paddingTop
          : 0) +
        (typeof flatContent?.paddingVertical === 'number'
          ? flatContent.paddingVertical
          : 0);
      const padBottom =
        (typeof flatStyle?.paddingBottom === 'number'
          ? flatStyle.paddingBottom
          : 0) +
        (typeof flatStyle?.paddingVertical === 'number'
          ? flatStyle.paddingVertical
          : 0) +
        (typeof flatContent?.paddingBottom === 'number'
          ? flatContent.paddingBottom
          : 0) +
        (typeof flatContent?.paddingVertical === 'number'
          ? flatContent.paddingVertical
          : 0);

      const cleanedStyle: any = {
        ...flatStyle,
        paddingTop: 0,
        paddingBottom: 0,
        paddingVertical: undefined,
      };
      return {
        listStyle: [styles.list, cleanedStyle],
        contentPaddingTop: padTop,
        contentPaddingBottom: padBottom,
      };
    }, [style, contentContainerStyle]);

    const headerNode = useMemo(() => {
      if (!ListHeaderComponent) {
        return null;
      }
      const element = isValidElement(ListHeaderComponent) ? (
        ListHeaderComponent
      ) : (
        // $FlowFixMe[not-a-component]
        <ListHeaderComponent />
      );
      return (
        <RNVirtualListSlot
          key="$header"
          slotIndex={-1}
          itemIndex={-1}
          collapsable={false}
          style={[styles.slot, ListHeaderComponentStyle]}>
          {element}
        </RNVirtualListSlot>
      );
    }, [ListHeaderComponent, ListHeaderComponentStyle]);

    const footerNode = useMemo(() => {
      if (!ListFooterComponent) {
        return null;
      }
      const element = isValidElement(ListFooterComponent) ? (
        ListFooterComponent
      ) : (
        // $FlowFixMe[not-a-component]
        <ListFooterComponent />
      );
      return (
        <RNVirtualListSlot
          key="$footer"
          slotIndex={-2}
          itemIndex={-1}
          collapsable={false}
          style={[styles.slot, ListFooterComponentStyle]}>
          {element}
        </RNVirtualListSlot>
      );
    }, [ListFooterComponent, ListFooterComponentStyle]);

    const emptyNode = useMemo(() => {
      if (itemCount > 0 || !ListEmptyComponent) {
        return null;
      }
      return isValidElement(ListEmptyComponent) ? (
        ListEmptyComponent
      ) : (
        // $FlowFixMe[not-a-component]
        <ListEmptyComponent />
      );
    }, [itemCount, ListEmptyComponent]);

    const hasJsScrollListener =
      typeof onScroll === 'function' &&
      onScroll.__isNativeEmptyHandler !== true &&
      onScroll.workletEventHandler == null;

    const flowSpacerStyle = useMemo(
      () => ({
        height: Dimensions.get('window').height,
        width: '100%',
      }),
      [],
    );

    const iosRefreshControl =
      Platform.OS === 'ios'
        ? refreshControl != null
          ? refreshControl
          : onRefresh != null
            ? (
                <RefreshControl
                  refreshing={Boolean(refreshing)}
                  onRefresh={onRefresh}
                  progressViewOffset={progressViewOffset}
                />
              )
            : null
        : null;

    const listElement = (
      <RNVirtualList
        ref={nativeRef}
        testID={testID}
        style={listStyle}
        itemCount={itemCount}
        itemTypes={itemTypes}
        estimatedItemSize={220}
        poolSize={poolSize}
        contentPaddingTop={contentPaddingTop}
        contentPaddingBottom={contentPaddingBottom}
        showsVerticalScrollIndicator={showsVerticalScrollIndicator ?? true}
        scrollEnabled={scrollEnabled ?? true}
        hasHeader={headerNode != null}
        hasFooter={footerNode != null}
        hasJsScrollListener={hasJsScrollListener}
        scrollEventThrottle={
          typeof scrollEventThrottle === 'number' ? scrollEventThrottle : 1
        }
        onBindSlots={handleBindSlots}
        onScroll={hasJsScrollListener ? handleScroll : undefined}
        onScrollBeginDrag={onScrollBeginDrag}
        onScrollEndDrag={onScrollEndDrag}
        onMomentumScrollBegin={onMomentumScrollBegin}
        onMomentumScrollEnd={onMomentumScrollEnd}
        onLayout={onLayout}>
        <View pointerEvents="none" style={flowSpacerStyle} />
        {iosRefreshControl}
        {headerNode}
        {emptyNode}
        {slotItems.map((boundItemIndex, slotIndex) => (
          <FastListSlot
            key={slotIndex}
            slotIndex={slotIndex}
            itemIndex={boundItemIndex}
            data={data}
            getItem={getItem}
            itemCount={itemCount}
            renderItem={renderItem}
            ListItemComponent={ListItemComponent}
            CellRendererComponent={CellRendererComponent}
            ItemSeparatorComponent={ItemSeparatorComponent}
            extraData={extraData}
          />
        ))}
        {footerNode}
      </RNVirtualList>
    );

    if (Platform.OS !== 'ios') {
      if (refreshControl != null) {
        return cloneElement(refreshControl, {style: styles.list}, listElement);
      }
      if (onRefresh != null) {
        return (
          <RefreshControl
            style={styles.list}
            refreshing={Boolean(refreshing)}
            onRefresh={onRefresh}
            progressViewOffset={progressViewOffset}>
            {listElement}
          </RefreshControl>
        );
      }
    }
    return listElement;
  });

export default FastList;
