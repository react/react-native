/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @format
 */

import type {RNTesterModule} from '../../types/RNTesterTypes';
import type {VirtualListRef} from 'react-native/src/private/components/virtuallist/VirtualList';

import * as React from 'react';
import {useCallback, useMemo, useRef, useState} from 'react';
import {Pressable, StyleSheet, Text, View} from 'react-native';
import VirtualList, {
  useRecyclingState,
} from 'react-native/src/private/components/virtuallist/VirtualList';

type FeedItem = Readonly<{
  key: string,
  title: string,
  body: string,
  accent: string,
  extraLines: number,
  isSectionHeader?: boolean,
}>;

const ACCENTS = [
  '#2563EB',
  '#059669',
  '#D97706',
  '#DC2626',
  '#7C3AED',
  '#0891B2',
];

function createItem(id: number, prefix: string): FeedItem {
  const absId = Math.abs(id);
  const extraLines = absId % 4;
  const paragraphs = Array.from(
    {length: extraLines + 1},
    (_, p) =>
      `Paragraph ${p + 1}: Variable height content rendered inside a recycled native slot for ${prefix} #${id}.`,
  ).join('\n');
  return {
    key: `${prefix}-${id}`,
    title: `${prefix} #${id}`,
    body: paragraphs,
    accent: ACCENTS[absId % ACCENTS.length],
    extraLines,
  };
}

function createItems(count: number): Array<FeedItem> {
  const items: Array<FeedItem> = [];
  for (let i = 0; i < count; i++) {
    items.push(createItem(i, 'Item'));
  }
  return items;
}

function ExpandableCard({item}: Readonly<{item: FeedItem}>): React.Node {
  const [expanded, setExpanded] = useRecyclingState<boolean>(false, [item.key]);
  return (
    <Pressable style={styles.card} onPress={() => setExpanded(prev => !prev)}>
      <View style={[styles.badge, {backgroundColor: item.accent}]} />
      <View style={styles.cardBody}>
        <Text style={styles.title}>
          {item.title} {expanded ? '(expanded)' : ''}
        </Text>
        <Text style={styles.body}>{item.body}</Text>
        {expanded ? (
          <Text style={styles.expandedNote}>
            Local state managed with useRecyclingState resets cleanly when this
            slot is recycled.
          </Text>
        ) : null}
      </View>
    </Pressable>
  );
}

function VirtualListBasicExample(): React.Node {
  const listRef = useRef<VirtualListRef | null>(null);
  const nextPrependedIdRef = useRef(1);
  const [items, setItems] = useState<Array<FeedItem>>(() => createItems(1000));
  const [scrollY, setScrollY] = useState(0);
  const [refreshing, setRefreshing] = useState(false);

  const keyExtractor = useCallback((item: FeedItem): string => item.key, []);
  const getItemType = useCallback(
    (item: FeedItem): number => item.extraLines,
    [],
  );

  const prependFive = useCallback(() => {
    setItems(prev => {
      const start = nextPrependedIdRef.current;
      nextPrependedIdRef.current += 5;
      const fresh: Array<FeedItem> = [];
      for (let i = 0; i < 5; i++) {
        fresh.push(createItem(start + i, 'New'));
      }
      return [...fresh, ...prev];
    });
  }, []);

  const handleRefresh = useCallback(() => {
    setRefreshing(true);
    setTimeout(() => {
      prependFive();
      setRefreshing(false);
    }, 400);
  }, [prependFive]);

  const renderItem = useCallback(
    ({item}: Readonly<{item: FeedItem, index: number}>): React.Node => (
      <ExpandableCard item={item} />
    ),
    [],
  );

  return (
    <View style={styles.root}>
      <View style={styles.toolbar}>
        <Text style={styles.status}>
          {items.length} items · y={Math.round(scrollY)}
        </Text>
        <View style={styles.buttons}>
          <Pressable style={styles.button} onPress={prependFive}>
            <Text style={styles.buttonText}>+5</Text>
          </Pressable>
          <Pressable
            style={styles.button}
            onPress={() => listRef.current?.scrollToIndex({index: 0})}>
            <Text style={styles.buttonText}>Top</Text>
          </Pressable>
          <Pressable
            style={styles.button}
            onPress={() =>
              listRef.current?.scrollToIndex({index: 500, viewPosition: 0})
            }>
            <Text style={styles.buttonText}>#500</Text>
          </Pressable>
          <Pressable
            style={styles.button}
            onPress={() => listRef.current?.scrollToEnd()}>
            <Text style={styles.buttonText}>End</Text>
          </Pressable>
        </View>
      </View>
      <VirtualList
        ref={listRef}
        data={items}
        keyExtractor={keyExtractor}
        getItemType={getItemType}
        renderItem={renderItem}
        estimatedItemSize={96}
        refreshing={refreshing}
        onRefresh={handleRefresh}
        ListHeaderComponent={
          <View style={styles.headerBanner}>
            <Text style={styles.headerBannerText}>
              VirtualList Header · Pull down to prepend 5 items
            </Text>
          </View>
        }
        ListFooterComponent={
          <View style={styles.footerBanner}>
            <Text style={styles.footerBannerText}>End of 1000-item feed</Text>
          </View>
        }
        onScroll={event => {
          setScrollY(event.nativeEvent.contentOffset.y);
        }}
      />
    </View>
  );
}

function VirtualListStickyHeadersExample(): React.Node {
  const {items, stickyIndices} = useMemo(() => {
    const out: Array<FeedItem> = [];
    const sticky: Array<number> = [];
    for (let i = 0; i < 120; i++) {
      if (i % 10 === 0) {
        sticky.push(i);
        out.push({
          key: `section-${i}`,
          title: `Section ${i / 10 + 1}`,
          body: '',
          accent: ACCENTS[(i / 10) % ACCENTS.length],
          extraLines: 0,
          isSectionHeader: true,
        });
      } else {
        out.push(createItem(i, 'Row'));
      }
    }
    return {items: out, stickyIndices: sticky};
  }, []);

  const renderItem = useCallback(
    ({item}: Readonly<{item: FeedItem, index: number}>): React.Node =>
      item.isSectionHeader === true ? (
        <View style={[styles.sectionHeader, {backgroundColor: item.accent}]}>
          <Text style={styles.sectionHeaderText}>{item.title}</Text>
        </View>
      ) : (
        <ExpandableCard item={item} />
      ),
    [],
  );

  return (
    <View style={styles.root}>
      <VirtualList
        data={items}
        keyExtractor={item => item.key}
        getItemType={item => (item.isSectionHeader === true ? 'hdr' : 'row')}
        stickyHeaderIndices={stickyIndices}
        renderItem={renderItem}
        estimatedItemSize={88}
      />
    </View>
  );
}

function VirtualListHorizontalExample(): React.Node {
  const items = useMemo(() => createItems(200), []);
  return (
    <View style={styles.root}>
      <View style={styles.horizontalContainer}>
        <VirtualList
          data={items}
          horizontal={true}
          keyExtractor={item => item.key}
          estimatedItemSize={180}
          contentContainerStyle={styles.horizontalContent}
          renderItem={({item}) => (
            <View
              style={[
                styles.hCard,
                {
                  width: 140 + item.extraLines * 36,
                  borderTopColor: item.accent,
                },
              ]}>
              <Text style={styles.title}>{item.title}</Text>
              <Text style={styles.body} numberOfLines={4}>
                {item.body}
              </Text>
            </View>
          )}
        />
      </View>
    </View>
  );
}

function VirtualListGridExample(): React.Node {
  const items = useMemo(() => createItems(400), []);
  return (
    <View style={styles.root}>
      <VirtualList
        data={items}
        numColumns={2}
        keyExtractor={item => item.key}
        estimatedItemSize={120}
        columnWrapperStyle={styles.gridRow}
        renderItem={({item}) => (
          <View style={styles.gridCell}>
            <View style={[styles.gridSwatch, {backgroundColor: item.accent}]} />
            <Text style={styles.title}>{item.title}</Text>
            <Text style={styles.body} numberOfLines={2}>
              {item.body}
            </Text>
          </View>
        )}
      />
    </View>
  );
}

function VirtualListInvertedExample(): React.Node {
  const items = useMemo(() => createItems(200), []);
  return (
    <View style={styles.root}>
      <VirtualList
        data={items}
        inverted={true}
        keyExtractor={item => item.key}
        estimatedItemSize={84}
        renderItem={({item, index}) => (
          <View
            style={[
              styles.chatBubble,
              index % 2 === 0 ? styles.chatLeft : styles.chatRight,
            ]}>
            <Text style={styles.title}>{item.title}</Text>
            <Text style={styles.body}>{item.body}</Text>
          </View>
        )}
      />
    </View>
  );
}

const styles = StyleSheet.create({
  root: {
    flex: 1,
    backgroundColor: '#F3F4F6',
  },
  toolbar: {
    flexDirection: 'row',
    alignItems: 'center',
    justifyContent: 'space-between',
    paddingHorizontal: 12,
    paddingVertical: 8,
    backgroundColor: '#FFFFFF',
    borderBottomWidth: StyleSheet.hairlineWidth,
    borderBottomColor: '#D1D5DB',
  },
  status: {
    fontSize: 13,
    fontWeight: '600',
    color: '#111827',
  },
  buttons: {
    flexDirection: 'row',
    gap: 8,
  },
  button: {
    paddingHorizontal: 10,
    paddingVertical: 5,
    borderRadius: 6,
    backgroundColor: '#111827',
  },
  buttonText: {
    fontSize: 12,
    fontWeight: '600',
    color: '#FFFFFF',
  },
  headerBanner: {
    margin: 12,
    padding: 12,
    borderRadius: 10,
    backgroundColor: '#DBEAFE',
  },
  headerBannerText: {
    fontSize: 13,
    fontWeight: '600',
    color: '#1E40AF',
  },
  footerBanner: {
    margin: 12,
    padding: 16,
    alignItems: 'center',
  },
  footerBannerText: {
    fontSize: 13,
    color: '#6B7280',
  },
  card: {
    flexDirection: 'row',
    marginHorizontal: 12,
    marginVertical: 6,
    padding: 12,
    borderRadius: 10,
    backgroundColor: '#FFFFFF',
  },
  badge: {
    width: 6,
    borderRadius: 3,
    marginRight: 10,
  },
  cardBody: {
    flex: 1,
  },
  title: {
    fontSize: 15,
    fontWeight: '700',
    color: '#111827',
    marginBottom: 4,
  },
  body: {
    fontSize: 13,
    lineHeight: 18,
    color: '#4B5563',
  },
  expandedNote: {
    marginTop: 6,
    fontSize: 12,
    fontStyle: 'italic',
    color: '#2563EB',
  },
  sectionHeader: {
    paddingHorizontal: 16,
    paddingVertical: 10,
  },
  sectionHeaderText: {
    fontSize: 14,
    fontWeight: '700',
    color: '#FFFFFF',
  },
  horizontalContainer: {
    height: 220,
    marginTop: 24,
  },
  horizontalContent: {
    paddingHorizontal: 12,
  },
  hCard: {
    height: 196,
    marginHorizontal: 6,
    padding: 12,
    borderRadius: 10,
    borderTopWidth: 4,
    backgroundColor: '#FFFFFF',
  },
  gridRow: {
    paddingHorizontal: 8,
    gap: 8,
  },
  gridCell: {
    flex: 1,
    marginVertical: 4,
    padding: 10,
    borderRadius: 10,
    backgroundColor: '#FFFFFF',
  },
  gridSwatch: {
    height: 44,
    borderRadius: 6,
    marginBottom: 8,
  },
  chatBubble: {
    marginHorizontal: 12,
    marginVertical: 4,
    padding: 10,
    borderRadius: 12,
    maxWidth: '82%',
  },
  chatLeft: {
    alignSelf: 'flex-start',
    backgroundColor: '#FFFFFF',
  },
  chatRight: {
    alignSelf: 'flex-end',
    backgroundColor: '#DBEAFE',
  },
});

export default {
  title: 'VirtualList',
  category: 'ListView',
  description: 'Slot-pooled native virtualized list with shared C++ layout.',
  showIndividualExamples: true,
  examples: [
    {
      title: 'Basic 1000 Variable-Height Items + Pull to Refresh',
      name: 'basic',
      render: () => <VirtualListBasicExample />,
    },
    {
      title: 'Sticky Section Headers',
      name: 'sticky',
      render: () => <VirtualListStickyHeadersExample />,
    },
    {
      title: 'Horizontal Carousel',
      name: 'horizontal',
      render: () => <VirtualListHorizontalExample />,
    },
    {
      title: '2-Column Grid',
      name: 'grid',
      render: () => <VirtualListGridExample />,
    },
    {
      title: 'Inverted Chat List',
      name: 'inverted',
      render: () => <VirtualListInvertedExample />,
    },
  ],
} as RNTesterModule;
