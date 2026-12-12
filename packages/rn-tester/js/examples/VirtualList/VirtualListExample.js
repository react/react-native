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
import {useCallback, useRef, useState} from 'react';
import {Pressable, StyleSheet, Text, View} from 'react-native';
import VirtualList from 'react-native/src/private/components/virtuallist/VirtualList';

type FeedItem = Readonly<{
  key: string,
  title: string,
  body: string,
  accent: string,
  extraLines: number,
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

function VirtualListBasicExample(): React.Node {
  const listRef = useRef<VirtualListRef | null>(null);
  const nextPrependedIdRef = useRef(1);
  const [items, setItems] = useState<Array<FeedItem>>(() => createItems(1000));
  const [scrollY, setScrollY] = useState(0);

  const keyExtractor = useCallback((item: FeedItem): string => item.key, []);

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

  const renderItem = useCallback(
    ({item}: Readonly<{item: FeedItem, index: number}>): React.Node => (
      <View style={styles.card}>
        <View style={[styles.badge, {backgroundColor: item.accent}]} />
        <View style={styles.cardBody}>
          <Text style={styles.title}>{item.title}</Text>
          <Text style={styles.body}>{item.body}</Text>
        </View>
      </View>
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
            onPress={() => listRef.current?.scrollToIndex({index: 500})}>
            <Text style={styles.buttonText}>#500</Text>
          </Pressable>
          <Pressable
            style={styles.button}
            onPress={() =>
              listRef.current?.scrollToIndex({index: items.length - 1})
            }>
            <Text style={styles.buttonText}>End</Text>
          </Pressable>
        </View>
      </View>
      <VirtualList
        ref={listRef}
        data={items}
        keyExtractor={keyExtractor}
        renderItem={renderItem}
        estimatedItemSize={96}
        onScroll={event => {
          setScrollY(event.nativeEvent.contentOffset.y);
        }}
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
});

export default {
  title: 'VirtualList',
  category: 'ListView',
  description: 'Slot-pooled native virtualized list with shared C++ layout.',
  showIndividualExamples: true,
  examples: [
    {
      title: 'Basic 1000 Variable-Height Items',
      name: 'basic',
      render: () => <VirtualListBasicExample />,
    },
  ],
} as RNTesterModule;
