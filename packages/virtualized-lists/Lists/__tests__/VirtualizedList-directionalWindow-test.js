/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @format
 */

import type {CellMetricProps} from '../ListMetricsAggregator';
import type {ReactTestRenderer} from 'react-test-renderer';

import ListMetricsAggregator from '../ListMetricsAggregator';
import VirtualizedList from '../VirtualizedList';
import CellRenderer from '../VirtualizedListCellRenderer';
import nullthrows from 'nullthrows';
import * as React from 'react';
import {I18nManager, View} from 'react-native';
import {ReactNativeFeatureFlags} from 'react-native/react-private-interface';
import {act, create} from 'react-test-renderer';

ReactNativeFeatureFlags.override({
  enableVirtualizedListDirectionalWindow: () => true,
});

jest.useFakeTimers();

type Item = {key: string};

const CELL_LENGTH = 10;
const VIEWPORT = {width: 10, height: 50};

function generateItems(count: number): Array<Item> {
  return Array.from({length: count}, (_, i) => ({key: String(i)}));
}

function listProps(items: Array<Item>) {
  return {
    data: items,
    renderItem: ({item}: {item: Item, ...}) => (
      <View style={{height: CELL_LENGTH}} testID={item.key} />
    ),
    getItem: (data: Array<Item>, index: number) => data[index],
    getItemCount: (data: Array<Item>) => data.length,
    keyExtractor: (item: Item) => item.key,
  };
}

function renderedIndices(component: ReactTestRenderer): Array<number> {
  return (
    component.root
      // $FlowFixMe[invalid-compare]
      .findAll(node => node.type === CellRenderer)
      .map(node => node.props.index)
      .sort((a, b) => a - b)
  );
}

// The list's private handlers stand in for native layout and scroll events.
function listInstance(component: ReactTestRenderer): $FlowFixMe {
  return nullthrows(component.getInstance());
}

function simulateViewport(component: ReactTestRenderer, contentLength: number) {
  const instance = listInstance(component);
  instance._onLayout({nativeEvent: {layout: VIEWPORT}, zoomScale: 1});
  instance._onContentSizeChange(VIEWPORT.width, contentLength);
}

function simulateCellLayouts(
  component: ReactTestRenderer,
  items: Array<Item>,
  indices: Array<number>,
) {
  const instance = listInstance(component);
  for (const index of indices) {
    instance._onCellLayout(
      {
        nativeEvent: {
          layout: {
            x: 0,
            y: index * CELL_LENGTH,
            width: VIEWPORT.width,
            height: CELL_LENGTH,
          },
          zoomScale: 1,
        },
      },
      items[index].key,
      index,
    );
  }
}

function simulateScroll(
  component: ReactTestRenderer,
  offset: number,
  contentLength: number,
) {
  listInstance(component)._onScroll({
    timeStamp: offset,
    nativeEvent: {
      contentOffset: {x: 0, y: offset},
      contentSize: {width: VIEWPORT.width, height: contentLength},
      layoutMeasurement: VIEWPORT,
      zoomScale: 1,
    },
  });
}

describe('ListMetricsAggregator with the directional window', () => {
  it('estimates a gap of unmeasured cells from the nearest measured cell before it', () => {
    const listMetrics = new ListMetricsAggregator();
    listMetrics.setGapEstimateEnabled(true);
    const orientation = {horizontal: false, rtl: false};
    const props: CellMetricProps = {
      data: [1, 2, 3, 4, 5],
      getItemCount: () => nullthrows(props.data).length,
      getItem: (data: $FlowFixMe, i: number) => nullthrows(props.data)[i],
    };
    // A 100-long header, then cells 0, 1 and 3; cell 2 was never measured.
    for (const [index, y, height] of [
      [0, 100, 10],
      [1, 110, 20],
      [3, 150, 30],
    ]) {
      listMetrics.notifyCellLayout({
        cellIndex: index,
        cellKey: String(index),
        orientation,
        layout: {x: 0, y, width: 5, height},
      });
    }

    // Average length is 20. The stock estimate (20 * 2 = 40) would put cell 2
    // before cell 1; the gap estimate starts at the end of cell 1.
    expect(listMetrics.getCellMetricsApprox(2, props)).toEqual({
      index: 2,
      length: 20,
      offset: 130,
      isMounted: false,
    });
  });

  it('keeps offsets monotonic across a long gap after rows of different heights', () => {
    const listMetrics = new ListMetricsAggregator();
    listMetrics.setGapEstimateEnabled(true);
    const orientation = {horizontal: false, rtl: false};
    const props: CellMetricProps = {
      data: Array.from({length: 400}, (_, i) => i),
      getItemCount: () => nullthrows(props.data).length,
      getItem: (data: $FlowFixMe, i: number) => nullthrows(props.data)[i],
    };
    // Cells 0-41 are 10 long and 42-49 are 200 long (average 40.4), then a gap
    // until 300. A strided scan that anchored before the end of the measured
    // run would count the tall rows at the average length and step backwards.
    let y = 0;
    for (let index = 0; index < 50; index++) {
      const height = index < 42 ? 10 : 200;
      listMetrics.notifyCellLayout({
        cellIndex: index,
        cellKey: String(index),
        orientation,
        layout: {x: 0, y, width: 5, height},
      });
      y += height;
    }
    listMetrics.notifyCellLayout({
      cellIndex: 300,
      cellKey: '300',
      orientation,
      layout: {x: 0, y: 10000, width: 5, height: 20},
    });

    let previousOffset = -1;
    for (let index = 50; index < 300; index++) {
      const {offset} = listMetrics.getCellMetricsApprox(index, props);
      expect(offset).toBeGreaterThan(previousOffset);
      previousOffset = offset;
    }
  });

  it('keeps the stock estimate when the list does not enable the gap estimate', () => {
    const listMetrics = new ListMetricsAggregator();
    const orientation = {horizontal: false, rtl: false};
    const props: CellMetricProps = {
      data: [1, 2, 3, 4, 5],
      getItemCount: () => nullthrows(props.data).length,
      getItem: (data: $FlowFixMe, i: number) => nullthrows(props.data)[i],
    };
    for (const [index, y, height] of [
      [0, 100, 10],
      [1, 110, 20],
      [3, 150, 30],
    ]) {
      listMetrics.notifyCellLayout({
        cellIndex: index,
        cellKey: String(index),
        orientation,
        layout: {x: 0, y, width: 5, height},
      });
    }
    // Average length 20, so cell 2 is estimated at 20 * 2 = 40 as in stock.
    expect(listMetrics.getCellMetricsApprox(2, props).offset).toBe(40);
  });

  it('keeps offsets monotonic across a gap longer than the one-by-one scan', () => {
    const listMetrics = new ListMetricsAggregator();
    listMetrics.setGapEstimateEnabled(true);
    const orientation = {horizontal: false, rtl: false};
    const props: CellMetricProps = {
      data: Array.from({length: 200}, (_, i) => i),
      getItemCount: () => nullthrows(props.data).length,
      getItem: (data: $FlowFixMe, i: number) => nullthrows(props.data)[i],
    };
    // A 100-long header, cells 0-9 measured (10 each), then a gap, then cell
    // 150 measured far below. Average length is 10.
    for (let index = 0; index < 10; index++) {
      listMetrics.notifyCellLayout({
        cellIndex: index,
        cellKey: String(index),
        orientation,
        layout: {x: 0, y: 100 + 10 * index, width: 5, height: 10},
      });
    }
    listMetrics.notifyCellLayout({
      cellIndex: 150,
      cellKey: '150',
      orientation,
      layout: {x: 0, y: 2000, width: 5, height: 10},
    });

    let previousOffset = -1;
    for (let index = 10; index < 150; index++) {
      const {offset} = listMetrics.getCellMetricsApprox(index, props);
      expect(offset).toBeGreaterThan(previousOffset);
      previousOffset = offset;
    }
    // Far into the gap the estimate is still anchored to the measured cells
    // (which include the header), not to average * index.
    expect(listMetrics.getCellMetricsApprox(100, props).offset).toBeGreaterThan(
      10 * 100,
    );
  });

  it('anchors a gap longer than 256 cells to a measured cell', () => {
    const listMetrics = new ListMetricsAggregator();
    listMetrics.setGapEstimateEnabled(true);
    const orientation = {horizontal: false, rtl: false};
    const props: CellMetricProps = {
      data: Array.from({length: 1000}, (_, i) => i),
      getItemCount: () => nullthrows(props.data).length,
      getItem: (data: $FlowFixMe, i: number) => nullthrows(props.data)[i],
    };
    // A 1000-long header and cells 0-9 (10 each), then cells 900-909 measured
    // far below: an 890-cell gap. Average length is 10, so average * index
    // would place cell 500 at 5000, before the end of the header and cell 9.
    for (const start of [0, 900]) {
      for (let index = start; index < start + 10; index++) {
        listMetrics.notifyCellLayout({
          cellIndex: index,
          cellKey: String(index),
          orientation,
          layout: {
            x: 0,
            y: 1000 + 10 * index + (start === 0 ? 0 : 5000),
            width: 5,
            height: 10,
          },
        });
      }
    }

    let previousOffset = -1;
    for (let index = 10; index < 900; index++) {
      const {offset} = listMetrics.getCellMetricsApprox(index, props);
      expect(offset).toBeGreaterThan(previousOffset);
      previousOffset = offset;
    }
    // Anchored to cell 9 (ends at 1100): 1100 + 10 * (500 - 10).
    expect(listMetrics.getCellMetricsApprox(500, props).offset).toBe(6000);
  });
});

describe('VirtualizedList with the directional window', () => {
  it('extends the tail spacer past the last measured cell by one lead', async () => {
    const items = generateItems(100);
    let component;
    await act(() => {
      component = create(
        <VirtualizedList
          {...listProps(items)}
          initialNumToRender={5}
          maxToRenderPerBatch={1}
          windowSize={5}
        />,
      );
    });
    const list = nullthrows(component);

    await act(() => {
      simulateViewport(list, 50);
      simulateCellLayouts(list, items, [0, 1, 2, 3, 4]);
    });

    // Cells 0-4 are measured. windowSize 5 leaves 4 viewports of overscan, 3
    // of them for the lead (150), or 15 cells, so the scroll range reaches cell
    // 19 instead of ending at cell 4.
    // Spacers are the only Views without a testID whose style is just a height.
    const spacers = list.root
      // $FlowFixMe[invalid-compare]
      .findAll(node => node.type === View)
      .filter(
        node =>
          node.props.testID == null &&
          node.props.style != null &&
          Object.keys(node.props.style).join() === 'height',
      );
    const tailSpacer = spacers[spacers.length - 1]?.props.style;
    expect(tailSpacer).toEqual({height: 150});
  });

  it('keeps a long lead ahead of the scroll and a short trail behind it', async () => {
    const items = generateItems(200);
    const contentLength = items.length * CELL_LENGTH;
    let component;
    await act(() => {
      component = create(
        <VirtualizedList
          {...listProps(items)}
          initialNumToRender={5}
          maxToRenderPerBatch={100}
          getItemLayout={(_, index) => ({
            index,
            length: CELL_LENGTH,
            offset: index * CELL_LENGTH,
          })}
        />,
      );
    });
    const list = nullthrows(component);

    await act(() => {
      simulateViewport(list, contentLength);
      jest.runAllTimers();
    });
    // Scroll forward in steps, so the list learns the direction.
    for (let offset = 100; offset <= 1000; offset += 100) {
      await act(() => {
        simulateScroll(list, offset, contentLength);
        jest.runAllTimers();
      });
    }

    // The viewport shows cells 100-104. Ahead: 3 viewports (through cell 119).
    // Behind: 1 viewport (from cell 94, which touches the window edge), plus
    // the initial cells 0-4, which VirtualizedList always keeps. The stock
    // window would keep 10 viewports on each side.
    const indices = renderedIndices(list);
    expect(indices.filter(i => i >= 5)).toEqual(
      Array.from({length: 26}, (_, i) => 94 + i),
    );
    expect(indices.filter(i => i < 5)).toEqual([0, 1, 2, 3, 4]);
  });

  it('keeps the size of a windowSize set by the app, 3/4 ahead and 1/4 behind', async () => {
    const items = generateItems(200);
    const contentLength = items.length * CELL_LENGTH;
    let component;
    await act(() => {
      component = create(
        <VirtualizedList
          {...listProps(items)}
          initialNumToRender={5}
          maxToRenderPerBatch={100}
          windowSize={9}
          getItemLayout={(_, index) => ({
            index,
            length: CELL_LENGTH,
            offset: index * CELL_LENGTH,
          })}
        />,
      );
    });
    const list = nullthrows(component);

    await act(() => {
      simulateViewport(list, contentLength);
      jest.runAllTimers();
    });
    for (let offset = 100; offset <= 1000; offset += 100) {
      await act(() => {
        simulateScroll(list, offset, contentLength);
        jest.runAllTimers();
      });
    }

    // windowSize 9 leaves 8 viewports of overscan: 6 ahead and 2 behind. The
    // window was last computed at offset 900 (cells 90-94 visible): from cell
    // 79 (which touches the window edge) through cell 124. At 1000, 4
    // viewports are still rendered ahead, more than half the lead, so it is
    // kept. The stock window would keep 4 viewports on each side.
    const indices = renderedIndices(list);
    expect(indices.filter(i => i >= 5)).toEqual(
      Array.from({length: 46}, (_, i) => 79 + i),
    );
  });

  it('changes direction only after the list moved half a viewport back', async () => {
    const items = generateItems(200);
    const contentLength = items.length * CELL_LENGTH;
    let component;
    await act(() => {
      component = create(
        <VirtualizedList
          {...listProps(items)}
          initialNumToRender={5}
          maxToRenderPerBatch={100}
          getItemLayout={(_, index) => ({
            index,
            length: CELL_LENGTH,
            offset: index * CELL_LENGTH,
          })}
        />,
      );
    });
    const list = nullthrows(component);
    await act(() => {
      simulateViewport(list, contentLength);
      jest.runAllTimers();
    });
    for (let offset = 100; offset <= 1000; offset += 100) {
      await act(() => {
        simulateScroll(list, offset, contentLength);
        jest.runAllTimers();
      });
    }
    const windowed = () => renderedIndices(list).filter(i => i >= 5);

    // 20 back is less than half a viewport (25): still scrolling forward. The
    // rendered cells still cover the viewport with more than 1.5 viewports
    // ahead, so the window is kept as it was.
    await act(() => {
      simulateScroll(list, 980, contentLength);
      jest.runAllTimers();
    });
    expect(windowed()[0]).toBe(94);

    // 40 back in total: now scrolling backward, so the lead (3 viewports) is
    // above the viewport (from offset 810: cell 80, which touches it) and the
    // trail ends one viewport below the viewport (offset 1060: cell 105).
    await act(() => {
      simulateScroll(list, 960, contentLength);
      jest.runAllTimers();
    });
    const backward = windowed();
    expect(backward[0]).toBe(80);
    expect(backward[backward.length - 1]).toBe(105);
  });

  it('keeps the window until less than 1.5 viewports are rendered ahead', async () => {
    const items = generateItems(200);
    const contentLength = items.length * CELL_LENGTH;
    let component;
    await act(() => {
      component = create(
        <VirtualizedList
          {...listProps(items)}
          initialNumToRender={5}
          maxToRenderPerBatch={100}
          getItemLayout={(_, index) => ({
            index,
            length: CELL_LENGTH,
            offset: index * CELL_LENGTH,
          })}
        />,
      );
    });
    const list = nullthrows(component);
    await act(() => {
      simulateViewport(list, contentLength);
      jest.runAllTimers();
    });
    for (let offset = 100; offset <= 1000; offset += 100) {
      await act(() => {
        simulateScroll(list, offset, contentLength);
        jest.runAllTimers();
      });
    }
    const windowed = () => renderedIndices(list).filter(i => i >= 5);
    // Rendered through cell 119 (offset 1200); the viewport ends at 1050.
    expect(windowed()).toEqual(Array.from({length: 26}, (_, i) => 94 + i));

    // At 1060 the viewport ends at 1110: 90 (1.8 viewports) is still rendered
    // ahead, so nothing changes.
    await act(() => {
      simulateScroll(list, 1060, contentLength);
      jest.runAllTimers();
    });
    expect(windowed()[windowed().length - 1]).toBe(119);

    // At 1090 only 60 (1.2 viewports) is left ahead: the whole window moves.
    await act(() => {
      simulateScroll(list, 1090, contentLength);
      jest.runAllTimers();
    });
    const moved = windowed();
    expect(moved[moved.length - 1]).toBeGreaterThanOrEqual(128);
    expect(moved[0]).toBeGreaterThanOrEqual(103);
  });

  it('drops the direction at the start of the content, keeping the lead below', async () => {
    const items = generateItems(200);
    const contentLength = items.length * CELL_LENGTH;
    let component;
    await act(() => {
      component = create(
        <VirtualizedList
          {...listProps(items)}
          initialNumToRender={5}
          maxToRenderPerBatch={100}
          getItemLayout={(_, index) => ({
            index,
            length: CELL_LENGTH,
            offset: index * CELL_LENGTH,
          })}
        />,
      );
    });
    const list = nullthrows(component);
    await act(() => {
      simulateViewport(list, contentLength);
      jest.runAllTimers();
    });
    for (const offset of [100, 200, 300, 200, 100, 0]) {
      await act(() => {
        simulateScroll(list, offset, contentLength);
        jest.runAllTimers();
      });
    }
    // Scrolling up sets the direction to -1; at offset 0 there is nothing
    // above, so the direction is dropped and the lead (3 viewports, through
    // cell 19) is kept below the viewport instead of 1 viewport of trail.
    expect(listInstance(list)._scrollDirection).toBe(0);
    expect(renderedIndices(list).at(-1)).toBeGreaterThanOrEqual(19);
  });

  it('does not use the directional window for horizontal RTL lists', async () => {
    const isRTL = I18nManager.isRTL;
    // $FlowFixMe[cannot-write]
    I18nManager.isRTL = true;
    try {
      const items = generateItems(100);
      let component;
      await act(() => {
        component = create(
          <VirtualizedList
            {...listProps(items)}
            horizontal={true}
            initialNumToRender={5}
            maxToRenderPerBatch={1}
          />,
        );
      });
      const list = nullthrows(component);
      expect(listInstance(list)._useDirectionalWindow(list.root.props)).toBe(
        false,
      );
    } finally {
      // $FlowFixMe[cannot-write]
      I18nManager.isRTL = isRTL;
    }
  });

  it('re-anchors at the viewport when a scroll outruns rendering, then fills the gap', async () => {
    const items = generateItems(200);
    let component;
    await act(() => {
      component = create(
        <VirtualizedList
          {...listProps(items)}
          initialNumToRender={5}
          maxToRenderPerBatch={100}
        />,
      );
    });
    const list = nullthrows(component);
    const instance = listInstance(list);
    // Native layout: every rendered cell reports its real position.
    const settle = async () => {
      for (let i = 0; i < 5; i++) {
        await act(() => {
          simulateCellLayouts(list, items, renderedIndices(list));
          jest.runAllTimers();
        });
      }
    };
    const contentLength = () =>
      (instance._lastCellInScrollRange() + 1) * CELL_LENGTH;
    await act(() => {
      simulateViewport(list, 50);
    });
    await settle();
    for (const offset of [40, 80, 120]) {
      await act(() => {
        simulateScroll(list, offset, contentLength());
        jest.runAllTimers();
      });
      await settle();
    }
    // Rendered and measured through cell 27; the estimated range reaches cell
    // 42 (one lead, 15 cells, past it).
    expect(renderedIndices(list).at(-1)).toBe(27);
    expect(contentLength()).toBe(430);

    // A fling outruns rendering to the end of the range: cells 38-42 are
    // visible, none of them rendered yet.
    await act(() => {
      simulateScroll(list, 380, contentLength());
      jest.runAllTimers();
    });
    // The end of the estimated range is not the end of the data: the
    // direction is kept.
    expect(instance._scrollDirection).toBe(1);
    const anchored = renderedIndices(list);
    expect(anchored).toEqual(expect.arrayContaining([38, 39, 40, 41, 42]));
    // Cells 28-32 were skipped: a gap of unmeasured cells, placed after cell
    // 27 at the average length, so the visible cells sit where they would.
    expect(anchored).not.toContain(30);
    expect(
      instance._listMetrics.getCellMetricsApprox(30, list.root.props),
    ).toEqual(expect.objectContaining({offset: 300, isMounted: false}));
    await settle();

    // Scrolling back renders the gap.
    for (const offset of [330, 280, 230]) {
      await act(() => {
        simulateScroll(list, offset, contentLength());
        jest.runAllTimers();
      });
      await settle();
    }
    expect(renderedIndices(list)).toEqual(
      expect.arrayContaining([28, 29, 30, 31, 32]),
    );
  });

  it('refills with 2/3 of a batch, and a full batch once the lead runs low', async () => {
    const items = generateItems(200);
    const contentLength = items.length * CELL_LENGTH;
    let component;
    await act(() => {
      component = create(
        <VirtualizedList
          {...listProps(items)}
          initialNumToRender={5}
          maxToRenderPerBatch={9}
          getItemLayout={(_, index) => ({
            index,
            length: CELL_LENGTH,
            offset: index * CELL_LENGTH,
          })}
        />,
      );
    });
    const list = nullthrows(component);
    await act(() => {
      simulateViewport(list, contentLength);
      jest.runAllTimers();
    });
    for (let offset = 100; offset <= 1000; offset += 100) {
      await act(() => {
        simulateScroll(list, offset, contentLength);
        jest.runAllTimers();
      });
    }
    const scrollAndCountNew = async (offset: number) => {
      const before = new Set(renderedIndices(list));
      await act(() => {
        simulateScroll(list, offset, contentLength);
        jest.runOnlyPendingTimers();
      });
      return renderedIndices(list).filter(i => !before.has(i)).length;
    };
    // Rendered through cell 106 (offset 1070). At 1010 the viewport ends at
    // 1060: 10 (0.2 viewports) is left ahead, so the refill adds a full batch.
    expect(renderedIndices(list).at(-1)).toBe(106);
    expect(await scrollAndCountNew(1010)).toBe(9);
    // Through cell 113 (1140). At 1020, 70 (1.4 viewports) is left ahead: the
    // refill adds 2/3 of maxToRenderPerBatch (6 of 9).
    expect(await scrollAndCountNew(1020)).toBe(6);
    // Through cell 119: 2.4 viewports ahead, nothing to add.
    expect(await scrollAndCountNew(1030)).toBe(0);
  });
});
