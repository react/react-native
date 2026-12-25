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

import type {HostInstance} from 'react-native';

import * as Fantom from '@react-native/fantom';
import nullthrows from 'nullthrows';
import * as React from 'react';
import {SectionList, View} from 'react-native';

const ITEMS_PER_SECTION = 5;
const ROWS_PER_SECTION = ITEMS_PER_SECTION + 2; // Plus the header and footer.
const ROW_HEIGHT = 50;
const VIEWPORT_HEIGHT = 800;
// The default `windowSize` of 21 viewports.
const WINDOW_ROWS = (21 * VIEWPORT_HEIGHT) / ROW_HEIGHT;
const SECTION_COUNTS = [100, 365, 1000, 3000];

type Item = {id: string};
type Section = {key: string, data: Array<Item>};

function createSections(count: number): Array<Section> {
  return Array.from({length: count}, (_, section) => ({
    key: `s${section}`,
    data: Array.from({length: ITEMS_PER_SECTION}, (__, item) => ({
      id: `${section}-${item}`,
    })),
  }));
}

const rowStyle = {height: ROW_HEIGHT};
const listStyle = {height: VIEWPORT_HEIGHT};
const Row = React.memo(() => <View style={rowStyle} />);
const renderItem = () => <Row />;
const getItemLayout = (_data: unknown, index: number) => ({
  length: ROW_HEIGHT,
  offset: ROW_HEIGHT * index,
  index,
});
const onViewableItemsChanged = () => {};
const keyExtractor = (item: Item) => item.id;

let root;
let scrollNode: ?HostInstance;
let sections;
let offset = 0;
let direction = 1;
let tick = 0;

function renderList(viewability: boolean) {
  root.render(
    <SectionList
      ref={list => {
        // $FlowFixMe[incompatible-use] The benchmark only needs the host node.
        scrollNode = list?.getScrollResponder?.()?.getNativeScrollRef?.();
      }}
      style={listStyle}
      sections={sections}
      extraData={tick}
      keyExtractor={keyExtractor}
      renderItem={renderItem}
      renderSectionHeader={renderItem}
      stickySectionHeadersEnabled={false}
      getItemLayout={getItemLayout}
      initialScrollIndex={sections.length * ROWS_PER_SECTION - WINDOW_ROWS}
      initialNumToRender={WINDOW_ROWS}
      onViewableItemsChanged={viewability ? onViewableItemsChanged : undefined}
    />,
  );
}

// Mounts a full render window at the end of the list and scrolls to its middle.
function setUp(count: number, viewability: boolean) {
  sections = createSections(count);
  root = Fantom.createRoot({
    viewportWidth: 400,
    viewportHeight: VIEWPORT_HEIGHT,
  });
  Fantom.runTask(() => renderList(viewability));
  offset =
    (count * ROWS_PER_SECTION - WINDOW_ROWS / 2) * ROW_HEIGHT -
    VIEWPORT_HEIGHT / 2;
  Fantom.scrollTo(nullthrows(scrollNode), {x: 0, y: offset});
}

function tearDown() {
  Fantom.runTask(() => root.destroy());
}

function scroll() {
  direction = -direction;
  Fantom.scrollTo(nullthrows(scrollNode), {x: 0, y: offset + 5 * direction});
}

const suite = Fantom.unstable_benchmark.suite('SectionList', {
  minIterations: 100,
});

suite.test
  .each(
    SECTION_COUNTS,
    count => `scroll event at the end of ${count} sections`,
    () => scroll(),
    count => ({beforeAll: () => setUp(count, false), afterAll: tearDown}),
  )
  .test.each(
    SECTION_COUNTS,
    count =>
      `scroll event at the end of ${count} sections with onViewableItemsChanged`,
    () => scroll(),
    count => ({beforeAll: () => setUp(count, true), afterAll: tearDown}),
  )
  .test.each(
    SECTION_COUNTS,
    count => `re-render at the end of ${count} sections`,
    () => {
      tick++;
      Fantom.runTask(() => renderList(false));
    },
    count => ({beforeAll: () => setUp(count, false), afterAll: tearDown}),
  );
