/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @format
 */

import {create, unmount} from '@react-native/jest-preset/jest/renderer';
import * as React from 'react';
import {StyleSheet, Text, TextInput, TouchableOpacity} from 'react-native';
import TestRenderer from 'react-test-renderer';

const RNTesterExampleFilter = require('../RNTesterExampleFilter');

type Item = Readonly<{title: string, category: string}>;

const sections = [
  {
    key: 'COMPONENTS',
    title: 'Components',
    data: [
      {title: 'View', category: 'Basic'},
      {title: 'FlatList', category: 'ListView'},
    ],
  },
];

const filterFn = ({
  example,
  filterRegex,
  category,
}: {
  example: Item,
  filterRegex: RegExp,
  category: string,
}) =>
  filterRegex.test(example.title) &&
  (!category || example.category === category);

describe('RNTesterExampleFilter', () => {
  it('supports uncontrolled filterText and category state', async () => {
    let renderedTitles: Array<string> = [];
    const renderer = await create(
      <RNTesterExampleFilter
        testID="search"
        page="components_page"
        sections={sections}
        filter={filterFn}
        render={({filteredSections}) => {
          renderedTitles = filteredSections[0].data.map(item => item.title);
          return <Text>{renderedTitles.join(',')}</Text>;
        }}
      />,
    );
    try {
      expect(renderedTitles).toEqual(['View', 'FlatList']);

      await TestRenderer.act(() => {
        renderer.root.findByType(TextInput).props.onChangeText('Flat');
      });
      expect(renderer.root.findByType(TextInput).props.value).toBe('Flat');
      expect(renderedTitles).toEqual(['FlatList']);

      await TestRenderer.act(() => {
        renderer.root.findByType(TextInput).props.onChangeText('');
      });

      const basicPill = renderer.root
        .findAllByType(TouchableOpacity)
        .find(node => node.findByType(Text).props.children === 'Basic');
      if (basicPill == null) {
        throw new Error('Expected Basic category pill');
      }

      await TestRenderer.act(() => {
        basicPill.props.onPress();
      });
      expect(renderedTitles).toEqual(['View']);
      expect(StyleSheet.flatten(basicPill.props.style)?.backgroundColor).toBe(
        '#045cfc',
      );
    } finally {
      await unmount(renderer);
    }
  });

  it('supports controlled filterText and category across remounts', async () => {
    let filterText = '';
    let category = '';
    const onFilterTextChange = jest.fn((next: string) => {
      filterText = next;
    });
    const onCategoryChange = jest.fn((next: string) => {
      category = next;
    });

    const renderFilter = () => (
      <RNTesterExampleFilter
        testID="search"
        page="components_page"
        sections={sections}
        filter={filterFn}
        filterText={filterText}
        onFilterTextChange={onFilterTextChange}
        category={category}
        onCategoryChange={onCategoryChange}
        render={({filteredSections}) => (
          <Text>
            {filteredSections[0].data.map(item => item.title).join(',')}
          </Text>
        )}
      />
    );

    const renderer = await create(renderFilter());
    try {
      await TestRenderer.act(() => {
        renderer.root.findByType(TextInput).props.onChangeText('View');
      });
      expect(onFilterTextChange).toHaveBeenCalledWith('View');

      const basicPill = renderer.root
        .findAllByType(TouchableOpacity)
        .find(node => node.findByType(Text).props.children === 'Basic');
      if (basicPill == null) {
        throw new Error('Expected Basic category pill');
      }

      await TestRenderer.act(() => {
        basicPill.props.onPress();
      });
      expect(onCategoryChange).toHaveBeenCalledWith('Basic');

      // Simulate unmounting while viewing an example, then remounting with controlled state.
      await TestRenderer.act(() => {
        renderer.update(<></>);
      });
      await TestRenderer.act(() => {
        renderer.update(renderFilter());
      });

      expect(renderer.root.findByType(TextInput).props.value).toBe('View');
      const remountedBasicPill = renderer.root
        .findAllByType(TouchableOpacity)
        .find(node => node.findByType(Text).props.children === 'Basic');
      if (remountedBasicPill == null) {
        throw new Error('Expected Basic category pill after remount');
      }
      expect(
        StyleSheet.flatten(remountedBasicPill.props.style)?.backgroundColor,
      ).toBe('#045cfc');

      // Tapping the active pill toggles it back off instead of re-selecting it.
      await TestRenderer.act(() => {
        remountedBasicPill.props.onPress();
      });
      expect(onCategoryChange).toHaveBeenLastCalledWith('');
    } finally {
      await unmount(renderer);
    }
  });
});
