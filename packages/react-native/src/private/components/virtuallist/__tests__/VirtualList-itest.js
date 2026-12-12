/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @format
 */

import '@react-native/fantom/src/setUpDefaultReactNativeEnvironment';

import type {
  VirtualListRef,
  VirtualListViewableItemsChangedInfo,
} from '../VirtualList';

import View from '../../../../../Libraries/Components/View/View';
import Text from '../../../../../Libraries/Text/Text';
import VirtualList, {useRecyclingState} from '../VirtualList';
import * as Fantom from '@react-native/fantom';
import nullthrows from 'nullthrows';
import * as React from 'react';
import {createRef} from 'react';

type TestItem = Readonly<{
  id: string,
  label: string,
  height: number,
  kind: 'text' | 'media',
}>;

function makeItems(count: number, prefix: string = 'item'): Array<TestItem> {
  const items: Array<TestItem> = [];
  for (let i = 0; i < count; i++) {
    items.push({
      id: `${prefix}-${i}`,
      label: `${prefix} #${i}`,
      height: 60 + (i % 3) * 40,
      kind: i % 2 === 0 ? 'text' : 'media',
    });
  }
  return items;
}

function getOutputJson(
  root: Fantom.Root,
  props?: ReadonlyArray<string>,
): string {
  return JSON.stringify(
    root.getRenderedOutput(props != null ? {props} : {}).toJSON(),
  );
}

function getVirtualListHostNode(root: Fantom.Root): Element {
  return nullthrows(root.document.documentElement?.firstElementChild);
}

describe('VirtualList Fantom E2E integration', () => {
  test('mounts fixed slot pool and measures variable-height slots independently via ShadowNodes', () => {
    const root = Fantom.createRoot({viewportWidth: 360, viewportHeight: 640});
    const items = makeItems(50);
    const slotItemRefs: Array<?React.ElementRef<typeof View>> = [];

    Fantom.runTask(() => {
      root.render(
        <VirtualList
          data={items}
          slotCount={6}
          keyExtractor={item => item.id}
          renderItem={({item, index}) => (
            <View
              ref={node => {
                slotItemRefs[index] = node;
              }}
              style={{height: item.height}}>
              <Text>{item.label}</Text>
            </View>
          )}
        />,
      );
    });

    const output = root.getRenderedOutput({
      props: ['itemCount', 'slotCount', 'boundItemIndex'],
    });
    const jsx = output.toJSX();
    expect(jsx).toBeTruthy();

    // All 6 pre-bound slots must independently auto-measure at full viewport width
    // with their exact variable heights (60, 100, 140, 60, 100, 140).
    for (let i = 0; i < 6; i++) {
      const node = slotItemRefs[i];
      expect(node).not.toBeNull();
      // $FlowFixMe[incompatible-use] asserted non-null above
      const rect = node.getBoundingClientRect();
      expect(rect.width).toBe(360);
      expect(rect.height).toBe(items[i].height);
    }

    root.destroy();
  });

  test('horizontal mode measures variable-width slots at full viewport height', () => {
    const root = Fantom.createRoot({viewportWidth: 360, viewportHeight: 200});
    const items = makeItems(20);
    const cellRefs: Array<?React.ElementRef<typeof View>> = [];

    Fantom.runTask(() => {
      root.render(
        <VirtualList
          data={items}
          horizontal={true}
          slotCount={4}
          keyExtractor={item => item.id}
          renderItem={({item, index}) => (
            <View
              ref={node => {
                cellRefs[index] = node;
              }}
              style={{width: 100 + index * 25, height: 180}}>
              <Text>{item.label}</Text>
            </View>
          )}
        />,
      );
    });

    for (let i = 0; i < 4; i++) {
      const node = cellRefs[i];
      expect(node).not.toBeNull();
      // $FlowFixMe[incompatible-use] asserted non-null above
      const rect = node.getBoundingClientRect();
      expect(rect.width).toBe(100 + i * 25);
      expect(rect.height).toBe(180);
    }

    root.destroy();
  });

  test('rebinds slots synchronously and asynchronously without unmounting slot hosts', () => {
    const root = Fantom.createRoot({viewportWidth: 360, viewportHeight: 640});
    const items = makeItems(100);
    let renderCalls = 0;

    Fantom.runTask(() => {
      root.render(
        <VirtualList
          testID="vlist"
          data={items}
          slotCount={4}
          keyExtractor={item => item.id}
          renderItem={({item}) => {
            renderCalls++;
            return (
              <View style={{height: item.height}}>
                <Text>{item.label}</Text>
              </View>
            );
          }}
        />,
      );
    });

    expect(renderCalls).toBe(4);
    const hostNode = getVirtualListHostNode(root);

    // Rebind slots 0 and 1 synchronously to items 50 and 51.
    Fantom.dispatchNativeEvent(hostNode, 'bindSlots', {
      slotIndices: [0, 1],
      itemIndices: [50, 51],
      synchronous: true,
    });

    // Only the 2 rebound slots should re-render (React.memo skips slots 2 and 3).
    expect(renderCalls).toBe(6);
    const textOutput = getOutputJson(root);
    expect(textOutput).toContain('item #50');
    expect(textOutput).toContain('item #51');
    expect(textOutput).toContain('item #2');
    expect(textOutput).toContain('item #3');

    // Rebind slot 2 asynchronously via startTransition to item 80.
    Fantom.dispatchNativeEvent(hostNode, 'bindSlots', {
      slotIndices: [2],
      itemIndices: [80],
      synchronous: false,
    });

    expect(renderCalls).toBe(7);
    expect(getOutputJson(root)).toContain('item #80');

    root.destroy();
  });

  test('useRecyclingState resets local state when slot recycles to a new item', () => {
    const root = Fantom.createRoot({viewportWidth: 360, viewportHeight: 640});
    const items = makeItems(20);
    let toggleSlot0: ?() => void = null;

    function StatefulRow({item}: Readonly<{item: TestItem}>): React.Node {
      const [expanded, setExpanded] = useRecyclingState<boolean>(false, [
        item.id,
      ]);
      if (item.id === 'item-0') {
        toggleSlot0 = () => setExpanded(true);
      }
      return (
        <View style={{height: 60}}>
          <Text>{`${item.label}:${expanded ? 'open' : 'closed'}`}</Text>
        </View>
      );
    }

    Fantom.runTask(() => {
      root.render(
        <VirtualList
          testID="vlist-state"
          data={items}
          slotCount={3}
          keyExtractor={item => item.id}
          renderItem={({item}) => <StatefulRow item={item} />}
        />,
      );
    });

    expect(getOutputJson(root)).toContain('item #0:closed');

    // Expand item-0 inside slot 0.
    Fantom.runTask(() => {
      toggleSlot0?.();
    });
    expect(getOutputJson(root)).toContain('item #0:open');

    // Recycle slot 0 to item-10 -> state must reset to 'closed' (no state leak!).
    const hostNode = getVirtualListHostNode(root);
    Fantom.dispatchNativeEvent(hostNode, 'bindSlots', {
      slotIndices: [0],
      itemIndices: [10],
      synchronous: true,
    });
    expect(getOutputJson(root)).toContain('item #10:closed');

    root.destroy();
  });

  test('keyed prepend remaps slot boundItemIndex in-place without flashing', () => {
    const root = Fantom.createRoot({viewportWidth: 360, viewportHeight: 640});
    const initial = makeItems(20, 'orig');

    Fantom.runTask(() => {
      root.render(
        <VirtualList
          testID="vlist-keyed"
          data={initial}
          slotCount={4}
          keyExtractor={item => item.id}
          renderItem={({item}) => (
            <View style={{height: 80}}>
              <Text>{item.label}</Text>
            </View>
          )}
        />,
      );
    });

    // Bind slot 0..3 to orig-10..orig-13.
    const hostNode = getVirtualListHostNode(root);
    Fantom.dispatchNativeEvent(hostNode, 'bindSlots', {
      slotIndices: [0, 1, 2, 3],
      itemIndices: [10, 11, 12, 13],
      synchronous: true,
    });
    expect(getOutputJson(root)).toContain('orig #10');

    // Prepend 5 new items at the top of data.
    const prepended = [...makeItems(5, 'fresh'), ...initial];
    Fantom.runTask(() => {
      root.render(
        <VirtualList
          testID="vlist-keyed"
          data={prepended}
          slotCount={4}
          keyExtractor={item => item.id}
          renderItem={({item}) => (
            <View style={{height: 80}}>
              <Text>{item.label}</Text>
            </View>
          )}
        />,
      );
    });

    // Slots must remap 10..13 -> 15..18 in the same render so orig #10..#13 stay visible.
    const tree = root
      .getRenderedOutput({props: ['boundItemIndex', 'itemCount']})
      .toJSONObject();
    const str = JSON.stringify(tree);
    expect(str).toContain('orig #10');
    expect(str).toContain('orig #13');
    expect(tree.props.itemCount).toBe('25');
    const boundIndices = tree.children.map(child =>
      typeof child === 'object' ? child.props.boundItemIndex : null,
    );
    expect(boundIndices).toEqual(['15', '16', '17', '18']);

    root.destroy();
  });

  test('renders ListHeaderComponent, ListFooterComponent, ItemSeparatorComponent, and extraData', () => {
    const root = Fantom.createRoot({viewportWidth: 360, viewportHeight: 640});
    const items = makeItems(3);

    function Separator(): React.Node {
      return <Text>---SEP---</Text>;
    }

    Fantom.runTask(() => {
      root.render(
        <VirtualList
          data={items}
          slotCount={6}
          keyExtractor={item => item.id}
          getItemType={item => item.kind}
          extraData="v1"
          ListHeaderComponent={<Text>HEADER_BANNER</Text>}
          ListFooterComponent={() => <Text>FOOTER_BANNER</Text>}
          ItemSeparatorComponent={Separator}
          renderItem={({item}) => (
            <View style={{height: 60}}>
              <Text>{`${item.label}:v1`}</Text>
            </View>
          )}
        />,
      );
    });

    const tree1 = root.getRenderedOutput({props: ['itemCount']}).toJSONObject();
    const out1 = JSON.stringify(tree1);
    // 1 header + 3 items + 1 footer = 5 total rows.
    expect(tree1.props.itemCount).toBe('5');
    expect(out1).toContain('HEADER_BANNER');
    expect(out1).toContain('FOOTER_BANNER');
    expect(out1).toContain('item #0:v1');
    // 2 separators between 3 items (none after last item).
    expect(out1.split('---SEP---').length - 1).toBe(2);

    // Updating extraData re-renders memoized visible slots.
    Fantom.runTask(() => {
      root.render(
        <VirtualList
          data={items}
          slotCount={6}
          keyExtractor={item => item.id}
          getItemType={item => item.kind}
          extraData="v2"
          ListHeaderComponent={<Text>HEADER_BANNER</Text>}
          ListFooterComponent={() => <Text>FOOTER_BANNER</Text>}
          ItemSeparatorComponent={Separator}
          renderItem={({item}) => (
            <View style={{height: 60}}>
              <Text>{`${item.label}:v2`}</Text>
            </View>
          )}
        />,
      );
    });
    expect(getOutputJson(root)).toContain('item #0:v2');

    root.destroy();
  });

  test('supports numColumns grid packing, onViewableItemsChanged, onEndReached, and ListEmptyComponent', () => {
    const root = Fantom.createRoot({viewportWidth: 360, viewportHeight: 640});
    const items = makeItems(6);
    const viewableEvents: Array<VirtualListViewableItemsChangedInfo<TestItem>> =
      [];
    const endDistances: Array<number> = [];
    const listRef = createRef<VirtualListRef>();

    Fantom.runTask(() => {
      root.render(
        <VirtualList
          ref={listRef}
          testID="vlist-grid"
          data={items}
          numColumns={2}
          slotCount={4}
          keyExtractor={item => item.id}
          onViewableItemsChanged={info => {
            viewableEvents.push(info);
          }}
          onEndReached={({distanceFromEnd}) => {
            endDistances.push(distanceFromEnd);
          }}
          ListEmptyComponent={<Text>EMPTY_STATE</Text>}
          renderItem={({item}) => (
            <View style={{flex: 1, height: 80}}>
              <Text>{item.label}</Text>
            </View>
          )}
        />,
      );
    });

    // 6 items / 2 columns = 3 virtualized rows.
    const tree = root.getRenderedOutput({props: ['itemCount']}).toJSONObject();
    const out = JSON.stringify(tree);
    expect(tree.props.itemCount).toBe('3');
    expect(out).toContain('item #0');
    expect(out).toContain('item #5');

    const hostNode = getVirtualListHostNode(root);
    Fantom.dispatchNativeEvent(hostNode, 'visibleRangeChange', {
      firstVisibleIndex: 0,
      lastVisibleIndex: 1,
    });
    Fantom.dispatchNativeEvent(hostNode, 'endReached', {
      distanceFromEnd: 42,
    });

    // Rows 0..1 cover 4 items (indices 0, 1, 2, 3).
    expect(viewableEvents).toHaveLength(1);
    expect(viewableEvents[0].viewableItems.map(v => v.index)).toEqual([
      0, 1, 2, 3,
    ]);
    expect(endDistances).toEqual([42]);

    // Transition visible range to row 2 (items 4, 5): 0..3 become isViewable: false.
    Fantom.dispatchNativeEvent(hostNode, 'visibleRangeChange', {
      firstVisibleIndex: 2,
      lastVisibleIndex: 2,
    });
    expect(viewableEvents).toHaveLength(2);
    expect(viewableEvents[1].viewableItems.map(v => v.index)).toEqual([4, 5]);
    const leftItems = viewableEvents[1].changed
      .filter(c => !c.isViewable)
      .map(c => c.index);
    expect(leftItems).toEqual([0, 1, 2, 3]);

    // Imperative ref methods should execute without throwing.
    expect(() => {
      listRef.current?.scrollToIndex({index: 4, viewPosition: 0.5});
      listRef.current?.scrollToItem({item: items[2]});
      listRef.current?.scrollToOffset({offset: 120, animated: false});
      listRef.current?.scrollToEnd({animated: false});
    }).not.toThrow();

    // Switching to empty data renders ListEmptyComponent.
    const emptyItems: ReadonlyArray<TestItem> = [];
    Fantom.runTask(() => {
      root.render(
        <VirtualList
          testID="vlist-grid"
          data={emptyItems}
          numColumns={2}
          slotCount={4}
          ListEmptyComponent={<Text>EMPTY_STATE</Text>}
          renderItem={({item}) => <Text>{item.label}</Text>}
        />,
      );
    });
    expect(getOutputJson(root)).toContain('EMPTY_STATE');

    root.destroy();
  });
});
