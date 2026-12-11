/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @noflow
 * @format
 */

import VirtualizedList from '../VirtualizedList';
import CellRenderer from '../VirtualizedListCellRenderer';
import {format} from 'node:util';
import * as React from 'react';
import {createElement, createRef} from 'react';
import {act, create} from 'react-test-renderer';

jest.useFakeTimers();

function removeOwner(obj) {
  if (obj === null || typeof obj !== 'object') return obj;
  if (Array.isArray(obj)) return obj.map(removeOwner);

  const result = {};
  for (const key of Object.keys(obj)) {
    if (key === '_owner') continue;
    result[key] = removeOwner(obj[key]);
  }
  return result;
}

const skipTestSilenceLinter = it.skip;

describe('VirtualizedList', () => {
  it('renders simple list', async () => {
    let component;
    await act(() => {
      component = create(
        <VirtualizedList
          data={[{key: 'i1'}, {key: 'i2'}, {key: 'i3'}]}
          renderItem={({item}) => <item value={item.key} />}
          getItem={(data, index) => data[index]}
          getItemCount={data => data.length}
        />,
      );
    });
    expect(component).toMatchSnapshot();
  });

  it('keeps cell refs stable when the list re-renders', async () => {
    const listRef = createRef();
    const renderItem = jest.fn(({item}) => <item value={item.key} />);
    const props = {
      data: [{key: 'i1'}, {key: 'i2'}, {key: 'i3'}],
      renderItem,
      getItem: (data, index) => data[index],
      getItemCount: data => data.length,
    };
    let component;
    await act(() => {
      component = create(
        <VirtualizedList ref={listRef} {...props} style={{opacity: 1}} />,
      );
    });

    const cellRefs = {...listRef.current._cellRefs};
    expect(Object.keys(cellRefs)).toEqual(['i1', 'i2', 'i3']);
    const refWrites = jest.fn();
    listRef.current._cellRefs = new Proxy(listRef.current._cellRefs, {
      set(target, key, value) {
        refWrites(key, value);
        target[key] = value;
        return true;
      },
    });
    for (const [key, ref] of Object.entries(cellRefs)) {
      let current = ref.current;
      Object.defineProperty(ref, 'current', {
        get: () => current,
        set: value => {
          refWrites(key, value);
          current = value;
        },
      });
    }
    renderItem.mockClear();

    // Re-render the list with a prop that doesn't affect the cells.
    await act(() => {
      component.update(
        <VirtualizedList ref={listRef} {...props} style={{opacity: 0.5}} />,
      );
    });

    expect(renderItem).not.toHaveBeenCalled();
    expect(refWrites).not.toHaveBeenCalled();
    for (const key of ['i1', 'i2', 'i3']) {
      expect(listRef.current._cellRefs[key]).toBe(cellRefs[key]);
      expect(cellRefs[key].current).toBeInstanceOf(CellRenderer);
    }
  });

  it('renders simple list using ListItemComponent', async () => {
    function ListItemComponent({item}) {
      return <item value={item.key} />;
    }
    let component;
    await act(() => {
      component = create(
        <VirtualizedList
          data={[{key: 'i1'}, {key: 'i2'}, {key: 'i3'}]}
          ListItemComponent={ListItemComponent}
          getItem={(data, index) => data[index]}
          getItemCount={data => data.length}
        />,
      );
    });
    expect(component).toMatchSnapshot();
  });

  it('warns if both renderItem or ListItemComponent are specified. Uses ListItemComponent', async () => {
    jest.spyOn(console, 'warn').mockImplementationOnce(() => {});
    function ListItemComponent({item}) {
      return <item value={item.key} testID={`${item.key}-ListItemComponent`} />;
    }
    let component;
    await act(() => {
      component = create(
        <VirtualizedList
          data={[{key: 'i1'}]}
          ListItemComponent={ListItemComponent}
          renderItem={({item}) => (
            <item value={item.key} testID={`${item.key}-renderItem`} />
          )}
          getItem={(data, index) => data[index]}
          getItemCount={data => data.length}
        />,
      );
    });

    expect(console.warn).toBeCalledWith(
      'VirtualizedList: Both ListItemComponent and renderItem props are present. ListItemComponent will take precedence over renderItem.',
    );
    expect(component).toMatchSnapshot();
    console.warn.mockRestore();
  });

  it('throws if no renderItem or ListItemComponent', async () => {
    // Silence the React error boundary warning; we expect an uncaught error.
    const consoleError = console.error;
    jest.spyOn(console, 'error').mockImplementation((...args) => {
      const message = format(...args);
      if (message.includes('The above error occurred in the ')) {
        return;
      }
      consoleError(...args);
    });

    await expect(async () => {
      await act(() => {
        create(
          <VirtualizedList
            data={[{key: 'i1'}, {key: 'i2'}, {key: 'i3'}]}
            getItem={(data, index) => data[index]}
            getItemCount={data => data.length}
          />,
        );
      });
    }).rejects.toThrow(
      'VirtualizedList: Either ListItemComponent or renderItem props are required but none were found.',
    );

    console.error.mockRestore();
  });

  it('renders empty list', async () => {
    let component;
    await act(() => {
      component = create(
        <VirtualizedList
          data={[]}
          renderItem={({item}) => <item value={item.key} />}
          getItem={(data, index) => data[index]}
          getItemCount={data => data.length}
        />,
      );
    });
    expect(component).toMatchSnapshot();
  });

  it('renders empty list after batch', async () => {
    let component;
    await act(() => {
      component = create(
        <VirtualizedList
          data={[]}
          renderItem={({item}) => <item value={item.key} />}
          getItem={(data, index) => data[index]}
          getItemCount={data => data.length}
        />,
      );
    });

    await act(() => {
      simulateLayout(component, {
        viewport: {width: 10, height: 50},
        content: {width: 10, height: 200},
      });

      performAllBatches();
    });

    expect(component).toMatchSnapshot();
  });

  it('renders null list', async () => {
    let component;
    await act(() => {
      component = create(
        <VirtualizedList
          data={undefined}
          renderItem={({item}) => <item value={item.key} />}
          getItem={(data, index) => data[index]}
          getItemCount={data => 0}
        />,
      );
    });
    expect(component).toMatchSnapshot();
  });

  it('scrollToEnd works with null list', async () => {
    const listRef = createRef(null);
    await act(() => {
      create(
        <VirtualizedList
          data={undefined}
          renderItem={({item}) => <item value={item.key} />}
          getItem={(data, index) => data[index]}
          getItemCount={data => 0}
          ref={listRef}
        />,
      );
    });
    listRef.current.scrollToEnd();
  });

  it('renders empty list with empty component', async () => {
    let component;
    await act(() => {
      component = create(
        <VirtualizedList
          data={[]}
          ListEmptyComponent={() => <empty />}
          ListFooterComponent={() => <footer />}
          ListHeaderComponent={() => <header />}
          getItem={(data, index) => data[index]}
          getItemCount={data => data.length}
          renderItem={({item}) => <item value={item.key} />}
        />,
      );
    });
    expect(component).toMatchSnapshot();
  });

  it('renders list with empty component', async () => {
    let component;
    await act(() => {
      component = create(
        <VirtualizedList
          data={[{key: 'hello'}]}
          ListEmptyComponent={() => <empty />}
          getItem={(data, index) => data[index]}
          getItemCount={data => data.length}
          renderItem={({item}) => <item value={item.key} />}
        />,
      );
    });
    expect(component).toMatchSnapshot();
  });

  it('renders all the bells and whistles', async () => {
    let component;
    await act(() => {
      component = create(
        <VirtualizedList
          ItemSeparatorComponent={() => <separator />}
          ListEmptyComponent={() => <empty />}
          ListFooterComponent={() => <footer />}
          ListHeaderComponent={() => <header />}
          data={new Array(5).fill().map((_, ii) => ({id: String(ii)}))}
          getItem={(data, index) => data[index]}
          getItemCount={data => data.length}
          getItemLayout={({index}) => ({length: 50, offset: index * 50})}
          inverted={true}
          keyExtractor={(item, index) => item.id}
          onRefresh={jest.fn()}
          refreshing={false}
          renderItem={({item}) => <item value={item.id} />}
        />,
      );
    });
    expect(removeOwner(component.toJSON())).toMatchSnapshot();
  });

  it('test getItem functionality where data is not an Array', async () => {
    let component;
    await act(() => {
      component = create(
        <VirtualizedList
          data={new Map([['id_0', {key: 'item_0'}]])}
          getItem={(data, index) => data.get('id_' + index)}
          getItemCount={(data: Map) => data.size}
          renderItem={({item}) => <item value={item.key} />}
        />,
      );
    });
    expect(component).toMatchSnapshot();
  });

  it('handles separators correctly', async () => {
    const infos = [];
    let component;
    await act(() => {
      component = create(
        <VirtualizedList
          ItemSeparatorComponent={props => <separator {...props} />}
          data={[{key: 'i0'}, {key: 'i1'}, {key: 'i2'}]}
          renderItem={info => {
            infos.push(info);
            return <item title={info.item.key} />;
          }}
          getItem={(data, index) => data[index]}
          getItemCount={data => data.length}
        />,
      );
    });
    expect(component).toMatchSnapshot();
    await act(() => {
      infos[1].separators.highlight();
    });
    expect(component).toMatchSnapshot();
    await act(() => {
      infos[2].separators.updateProps('leading', {press: true});
    });
    expect(component).toMatchSnapshot();
    await act(() => {
      infos[1].separators.unhighlight();
    });
  });

  it('handles nested lists', async () => {
    let component;
    await act(() => {
      component = create(
        <VirtualizedList
          data={[{key: 'outer0'}, {key: 'outer1'}]}
          renderItem={outerInfo => (
            <VirtualizedList
              data={[
                {key: outerInfo.item.key + ':inner0'},
                {key: outerInfo.item.key + ':inner1'},
              ]}
              horizontal={outerInfo.item.key === 'outer1'}
              renderItem={innerInfo => {
                return <item title={innerInfo.item.key} />;
              }}
              getItem={(data, index) => data[index]}
              getItemCount={data => data.length}
            />
          )}
          getItem={(data, index) => data[index]}
          getItemCount={data => data.length}
        />,
      );
    });
    expect(component).toMatchSnapshot();
  });

  it('handles nested list in ListEmptyComponent', async () => {
    const ListEmptyComponent = (
      <VirtualizedList {...baseItemProps(generateItems(1))} />
    );

    let component;

    await act(() => {
      component = create(
        <VirtualizedList
          {...baseItemProps([])}
          ListEmptyComponent={ListEmptyComponent}
        />,
      );
    });

    await act(() => {
      component.update(
        <VirtualizedList
          {...baseItemProps(generateItems(5))}
          ListEmptyComponent={ListEmptyComponent}
        />,
      );
    });
  });

  it('empty component returns the original element if it is a React.Fragment', () => {
    const listRef = createRef();
    const fragment = (
      <React.Fragment>
        <div>Test</div>
      </React.Fragment>
    );

    act(() => {
      create(
        <VirtualizedList
          ref={listRef}
          data={[]}
          ListEmptyComponent={fragment}
          getItem={(data, index) => data[index]}
          getItemCount={data => data.length}
          renderItem={({item}) => <item value={item.key} />}
        />,
      );
    });

    const result = listRef.current._renderEmptyComponent(fragment, null);
    expect(result).toBe(fragment);
  });

  it('empty component clones the element and adds the style prop if not a Fragment', () => {
    const listRef = createRef();
    const element = <div>Test</div>;
    const inversionStyle = {transform: [{scaleY: -1}]};

    act(() => {
      create(
        <VirtualizedList
          ref={listRef}
          data={[]}
          ListEmptyComponent={element}
          getItem={(data, index) => data[index]}
          getItemCount={data => data.length}
          renderItem={({item}) => <item value={item.key} />}
        />,
      );
    });

    const result = listRef.current._renderEmptyComponent(
      element,
      inversionStyle,
    );

    // The result should be a cloned element with the inversion style
    expect(result).not.toBe(element);
    expect(result.props).toEqual(
      expect.objectContaining({
        style: inversionStyle,
      }),
    );
    expect(result.props.onLayout).toBeUndefined();
  });

  it('empty component preserves original onLayout handler if present', () => {
    const listRef = createRef();
    const originalOnLayout = jest.fn();
    const element = <div onLayout={originalOnLayout}>Test</div>;
    const inversionStyle = {transform: [{scaleY: -1}]};

    act(() => {
      create(
        <VirtualizedList
          ref={listRef}
          data={[]}
          ListEmptyComponent={element}
          getItem={(data, index) => data[index]}
          getItemCount={data => data.length}
          renderItem={({item}) => <item value={item.key} />}
        />,
      );
    });

    const result = listRef.current._renderEmptyComponent(
      element,
      inversionStyle,
    );

    // Call the onLayout handler
    result.props.onLayout({nativeEvent: {layout: {width: 100, height: 100}}});

    // The original onLayout should still be called
    expect(originalOnLayout).toHaveBeenCalled();
  });

  it('does not call onLayout with the layout of ListEmptyComponent', () => {
    const listRef = createRef();
    const onLayout = jest.fn();
    const emptyOnLayout = jest.fn();
    const element = <div onLayout={emptyOnLayout}>Empty</div>;

    act(() => {
      create(
        <VirtualizedList
          ref={listRef}
          data={[]}
          onLayout={onLayout}
          ListEmptyComponent={element}
          getItem={(data, index) => data[index]}
          getItemCount={data => data.length}
          renderItem={({item}) => <item value={item.key} />}
        />,
      );
    });

    const result = listRef.current._renderEmptyComponent(element, null);
    result.props.onLayout({
      nativeEvent: {layout: {x: 24, y: 24, width: 338, height: 66}},
    });

    expect(emptyOnLayout).toHaveBeenCalledTimes(1);
    expect(onLayout).not.toHaveBeenCalled();
  });

  it('returns the viewableItems correctly in the onViewableItemsChanged callback after changing the data', async () => {
    const ITEM_HEIGHT = 800;
    let data = [{key: 'i1'}, {key: 'i2'}, {key: 'i3'}];
    const nativeEvent = {
      contentOffset: {y: 0, x: 0},
      layoutMeasurement: {width: 300, height: 600},
      contentSize: {width: 300, height: data.length * ITEM_HEIGHT},
      zoomScale: 1,
      contentInset: {right: 0, top: 0, left: 0, bottom: 0},
    };
    const onViewableItemsChanged = jest.fn();
    const props = {
      data,
      renderItem: ({item}) => <item value={item.key} />,
      getItem: (items, index) => items[index],
      getItemCount: items => items.length,
      getItemLayout: (items, index) => ({
        length: ITEM_HEIGHT,
        offset: ITEM_HEIGHT * index,
        index,
      }),
      onViewableItemsChanged,
    };

    let component;
    await act(() => {
      component = create(<VirtualizedList {...props} />);
    });

    const instance = component.getInstance();

    simulateViewportLayout(component, {width: 300, height: 600});
    instance._onScrollBeginDrag({nativeEvent});
    instance._onScroll({
      timeStamp: 1000,
      nativeEvent,
    });

    expect(onViewableItemsChanged).toHaveBeenCalledTimes(1);
    expect(onViewableItemsChanged).toHaveBeenLastCalledWith(
      expect.objectContaining({
        viewableItems: [expect.objectContaining({isViewable: true, key: 'i1'})],
      }),
    );
    data = [{key: 'i4'}, ...data];

    await act(() => {
      component.update(<VirtualizedList {...props} data={data} />);
    });

    await act(() => {
      instance._onScroll({
        timeStamp: 2000,
        nativeEvent: {
          ...nativeEvent,
          contentOffset: {y: 100, x: 0},
        },
      });
    });

    expect(onViewableItemsChanged).toHaveBeenCalledTimes(2);
    expect(onViewableItemsChanged).toHaveBeenLastCalledWith(
      expect.objectContaining({
        viewableItems: [expect.objectContaining({isViewable: true, key: 'i4'})],
      }),
    );
  });

  it('does not report viewable items when scroll metrics have an empty cross-axis viewport', async () => {
    const data = [{key: 'i1'}, {key: 'i2'}, {key: 'i3'}];
    const onViewableItemsChanged = jest.fn();
    let component;

    await act(() => {
      component = create(
        <VirtualizedList
          data={data}
          getItem={(items, index) => items[index]}
          getItemCount={items => items.length}
          getItemLayout={(items, index) => ({
            index,
            length: 100,
            offset: index * 100,
          })}
          horizontal={true}
          onViewableItemsChanged={onViewableItemsChanged}
          renderItem={({item}) => <item value={item.key} />}
        />,
      );
    });

    component.getInstance()._onScroll({
      timeStamp: 1000,
      nativeEvent: {
        contentInset: {bottom: 0, left: 0, right: 0, top: 0},
        contentOffset: {x: 0, y: 0},
        contentSize: {width: 300, height: 0},
        layoutMeasurement: {width: 300, height: 0},
        zoomScale: 1,
      },
    });

    expect(onViewableItemsChanged).not.toHaveBeenCalled();

    component.getInstance()._onScroll({
      timeStamp: 2000,
      nativeEvent: {
        contentInset: {bottom: 0, left: 0, right: 0, top: 0},
        contentOffset: {x: 0, y: 0},
        contentSize: {width: 300, height: 100},
        layoutMeasurement: {width: 300, height: 100},
        zoomScale: 1,
      },
    });

    expect(onViewableItemsChanged).toHaveBeenCalledTimes(1);
  });

  it('getScrollRef for case where it returns a ScrollView', async () => {
    const listRef = createRef(null);

    await act(() => {
      create(
        <VirtualizedList
          data={[{key: 'i1'}, {key: 'i2'}, {key: 'i3'}]}
          renderItem={({item}) => <item value={item.key} />}
          getItem={(data, index) => data[index]}
          getItemCount={data => data.length}
          ref={listRef}
        />,
      );
    });

    const scrollRef = listRef.current.getScrollRef();

    // This is checking if the ref acts like a ScrollView. If we had an
    // `isScrollView(ref)` method, that would be preferred.
    expect(scrollRef.scrollTo).toBeInstanceOf(jest.fn().constructor);
  });

  it('getScrollRef for case where it returns a View', async () => {
    const listRef = createRef(null);

    await act(() => {
      create(
        <VirtualizedList
          data={[{key: 'outer0'}, {key: 'outer1'}]}
          renderItem={outerInfo => (
            <VirtualizedList
              data={[
                {key: outerInfo.item.key + ':inner0'},
                {key: outerInfo.item.key + ':inner1'},
              ]}
              renderItem={innerInfo => {
                return <item title={innerInfo.item.key} />;
              }}
              getItem={(data, index) => data[index]}
              getItemCount={data => data.length}
              ref={listRef}
            />
          )}
          getItem={(data, index) => data[index]}
          getItemCount={data => data.length}
        />,
      );
    });
    const scrollRef = listRef.current.getScrollRef();

    // This is checking if the ref acts like a host component. If we had an
    // `isHostComponent(ref)` method, that would be preferred.
    expect(scrollRef.measure).toBeInstanceOf(jest.fn().constructor);
    expect(scrollRef.measureLayout).toBeInstanceOf(jest.fn().constructor);
    expect(scrollRef.measureInWindow).toBeInstanceOf(jest.fn().constructor);
  });

  // TODO: Revisit this test case after upgrading to React 19.
  skipTestSilenceLinter(
    'calls onStartReached when near the start',
    async () => {
      const ITEM_HEIGHT = 40;
      const layout = {width: 300, height: 600};
      let data = Array(40)
        .fill()
        .map((_, index) => ({key: `key-${index}`}));
      const onStartReached = jest.fn();
      const props = {
        data,
        initialNumToRender: 10,
        onStartReachedThreshold: 1,
        windowSize: 10,
        renderItem: ({item}) => <item value={item.key} />,
        getItem: (items, index) => items[index],
        getItemCount: items => items.length,
        getItemLayout: (items, index) => ({
          length: ITEM_HEIGHT,
          offset: ITEM_HEIGHT * index,
          index,
        }),
        onStartReached,
        initialScrollIndex: data.length - 1,
      };
      let component;
      await act(() => {
        component = create(<VirtualizedList {...props} />);
      });

      const instance = component.getInstance();

      await act(async () => {
        instance._onLayout({nativeEvent: {layout, zoomScale: 1}});
        instance._onContentSizeChange(300, data.length * ITEM_HEIGHT);

        // Make sure onStartReached is not called initially when initialScrollIndex is set.
        await jest.runAllTimersAsync();
      });
      expect(onStartReached).not.toHaveBeenCalled();

      await act(async () => {
        // Scroll for a small amount and make sure onStartReached is not called.
        instance._onScroll({
          timeStamp: 1000,
          nativeEvent: {
            contentOffset: {y: (data.length - 2) * ITEM_HEIGHT, x: 0},
            layoutMeasurement: layout,
            contentSize: {...layout, height: data.length * ITEM_HEIGHT},
            zoomScale: 1,
            contentInset: {right: 0, top: 0, left: 0, bottom: 0},
          },
        });
        await jest.runAllTimersAsync();
      });
      expect(onStartReached).not.toHaveBeenCalled();

      await act(async () => {
        // Scroll to start and make sure onStartReached is called.
        instance._onScroll({
          timeStamp: 1000,
          nativeEvent: {
            contentOffset: {y: 0, x: 0},
            layoutMeasurement: layout,
            contentSize: {...layout, height: data.length * ITEM_HEIGHT},
            zoomScale: 1,
            contentInset: {right: 0, top: 0, left: 0, bottom: 0},
          },
        });
        await jest.runAllTimersAsync();
      });
      expect(onStartReached).toHaveBeenCalled();
    },
  );

  it('calls onStartReached initially', async () => {
    const ITEM_HEIGHT = 40;
    const layout = {width: 300, height: 600};
    let data = Array(40)
      .fill()
      .map((_, index) => ({key: `key-${index}`}));
    const onStartReached = jest.fn();
    const props = {
      data,
      initialNumToRender: 10,
      onStartReachedThreshold: 1,
      windowSize: 10,
      renderItem: ({item}) => <item value={item.key} />,
      getItem: (items, index) => items[index],
      getItemCount: items => items.length,
      getItemLayout: (items, index) => ({
        length: ITEM_HEIGHT,
        offset: ITEM_HEIGHT * index,
        index,
      }),
      onStartReached,
    };

    let component;
    await act(() => {
      component = create(<VirtualizedList {...props} />);
    });

    const instance = component.getInstance();

    await act(() => {
      instance._onLayout({nativeEvent: {layout, zoomScale: 1}});
      instance._onContentSizeChange(300, data.length * ITEM_HEIGHT);

      performAllBatches();
    });

    expect(onStartReached).toHaveBeenCalled();
  });

  it('calls onEndReached when near the end', async () => {
    const ITEM_HEIGHT = 40;
    const layout = {width: 300, height: 600};
    let data = Array(40)
      .fill()
      .map((_, index) => ({key: `key-${index}`}));
    const onEndReached = jest.fn();
    const props = {
      data,
      initialNumToRender: 10,
      onEndReachedThreshold: 1,
      windowSize: 10,
      renderItem: ({item}) => <item value={item.key} />,
      getItem: (items, index) => items[index],
      getItemCount: items => items.length,
      getItemLayout: (items, index) => ({
        length: ITEM_HEIGHT,
        offset: ITEM_HEIGHT * index,
        index,
      }),
      onEndReached,
    };

    let component;
    await act(() => {
      component = create(<VirtualizedList {...props} />);
    });
    const instance = component.getInstance();

    await act(() => {
      instance._onLayout({nativeEvent: {layout, zoomScale: 1}});
      instance._onContentSizeChange(300, data.length * ITEM_HEIGHT);

      // Make sure onEndReached is not called initially.
      performAllBatches();
    });
    expect(onEndReached).not.toHaveBeenCalled();

    await act(() => {
      // Scroll for a small amount and make sure onEndReached is not called.
      instance._onScroll({
        timeStamp: 1000,
        nativeEvent: {
          contentOffset: {y: ITEM_HEIGHT, x: 0},
          layoutMeasurement: layout,
          contentSize: {...layout, height: data.length * ITEM_HEIGHT},
          zoomScale: 1,
          contentInset: {right: 0, top: 0, left: 0, bottom: 0},
        },
      });
      performAllBatches();
    });
    expect(onEndReached).not.toHaveBeenCalled();

    await act(() => {
      // Scroll to end and make sure onEndReached is called.
      instance._onScroll({
        timeStamp: 1000,
        nativeEvent: {
          contentOffset: {y: data.length * ITEM_HEIGHT, x: 0},
          layoutMeasurement: layout,
          contentSize: {...layout, height: data.length * ITEM_HEIGHT},
          zoomScale: 1,
          contentInset: {right: 0, top: 0, left: 0, bottom: 0},
        },
      });
      performAllBatches();
    });
    expect(onEndReached).toHaveBeenCalled();
  });

  it('does not call onEndReached when onContentSizeChange happens after onLayout', async () => {
    const ITEM_HEIGHT = 40;
    const layout = {width: 300, height: 600};
    let data = Array(20)
      .fill()
      .map((_, index) => ({key: `key-${index}`}));
    const onEndReached = jest.fn();
    const props = {
      data,
      initialNumToRender: 10,
      onEndReachedThreshold: 2,
      windowSize: 21,
      renderItem: ({item}) => <item value={item.key} />,
      getItem: (items, index) => items[index],
      getItemCount: items => items.length,
      onEndReached,
    };

    let component;
    await act(() => {
      component = create(<VirtualizedList {...props} />);
    });

    const instance = component.getInstance();

    await act(() => {
      instance._onLayout({nativeEvent: {layout, zoomScale: 1}});
    });
    const initialContentHeight = props.initialNumToRender * ITEM_HEIGHT;

    await act(() => {
      // We want to test the unusual case of onContentSizeChange firing after
      // onLayout, which can cause https://github.com/facebook/react-native/issues/16067
      instance._onContentSizeChange(300, initialContentHeight);
      instance._onContentSizeChange(300, data.length * ITEM_HEIGHT);
      performAllBatches();
    });

    expect(onEndReached).not.toHaveBeenCalled();

    await act(() => {
      for (let i = 0; i < 20; ++i) {
        simulateCellLayout(component, data, i, {
          width: 10,
          height: ITEM_HEIGHT,
          x: 0,
          y: i * ITEM_HEIGHT,
        });
      }

      instance._onScroll({
        timeStamp: 1000,
        nativeEvent: {
          contentOffset: {y: initialContentHeight, x: 0},
          layoutMeasurement: layout,
          contentSize: {...layout, height: data.length * ITEM_HEIGHT},
          zoomScale: 1,
          contentInset: {right: 0, top: 0, left: 0, bottom: 0},
        },
      });
      performAllBatches();
    });

    expect(onEndReached).toHaveBeenCalled();
  });

  it('throws if using scrollToIndex with index less than 0', async () => {
    let component;
    await act(() => {
      component = create(
        <VirtualizedList
          data={[{key: 'i1'}, {key: 'i2'}, {key: 'i3'}]}
          renderItem={({item}) => <item value={item.key} />}
          getItem={(data, index) => data[index]}
          getItemCount={data => data.length}
        />,
      );
    });
    const instance = component.getInstance();

    expect(() => instance.scrollToIndex({index: -1})).toThrow(
      'scrollToIndex out of range: requested index -1 but minimum is 0',
    );
  });

  it('throws if using scrollToIndex when item length is less than 1', async () => {
    let component;
    await act(() => {
      component = create(
        <VirtualizedList
          data={[]}
          renderItem={({item}) => <item value={item.key} />}
          getItem={(data, index) => data[index]}
          getItemCount={data => data.length}
        />,
      );
    });
    const instance = component.getInstance();

    expect(() => instance.scrollToIndex({index: 1})).toThrow(
      'scrollToIndex out of range: item length 0 but minimum is 1',
    );
  });

  it('throws if using scrollToIndex when requested index is bigger than or equal to item length', async () => {
    let component;
    await act(() => {
      component = create(
        <VirtualizedList
          data={[{key: 'i1'}, {key: 'i2'}, {key: 'i3'}]}
          renderItem={({item}) => <item value={item.key} />}
          getItem={(data, index) => data[index]}
          getItemCount={data => data.length}
        />,
      );
    });
    const instance = component.getInstance();

    expect(() => instance.scrollToIndex({index: 3})).toThrow(
      'scrollToIndex out of range: requested index 3 is out of 0 to 2',
    );
  });

  it('forwards correct stickyHeaderIndices when all in initial render window', async () => {
    const items = generateItemsStickyEveryN(10, 3);
    const ITEM_HEIGHT = 10;

    let component;
    await act(() => {
      component = create(
        <VirtualizedList
          initialNumToRender={10}
          {...baseItemProps(items)}
          {...fixedHeightItemLayoutProps(ITEM_HEIGHT)}
        />,
      );
    });
    // The initial render is specified to be the length of items provided.
    // Expect that all sticky items (1 every 3) are passed to the underlying
    // scrollview.
    expect(component).toMatchSnapshot();
  });

  it('forwards correct stickyHeaderIndices when ListHeaderComponent present', async () => {
    const items = generateItemsStickyEveryN(10, 3);
    const ITEM_HEIGHT = 10;

    let component;
    await act(() => {
      component = create(
        <VirtualizedList
          ListHeaderComponent={() => createElement('Header')}
          initialNumToRender={10}
          {...baseItemProps(items)}
          {...fixedHeightItemLayoutProps(ITEM_HEIGHT)}
        />,
      );
    });
    // The initial render is specified to be the length of items provided.
    // Expect that all sticky items (1 every 3) are passed to the underlying
    // scrollview, indices offset by 1 to account for the header component.
    expect(component).toMatchSnapshot();
  });

  it('forwards correct stickyHeaderIndices when partially in initial render window', async () => {
    const items = generateItemsStickyEveryN(10, 3);

    const ITEM_HEIGHT = 10;

    let component;
    await act(() => {
      component = create(
        <VirtualizedList
          initialNumToRender={5}
          {...baseItemProps(items)}
          {...fixedHeightItemLayoutProps(ITEM_HEIGHT)}
        />,
      );
    });
    // The initial render is specified to be half the length of items provided.
    // Expect that all sticky items of index < 5 are passed to the underlying
    // scrollview.
    expect(component).toMatchSnapshot();
  });

  it('renders sticky headers in viewport on batched render', async () => {
    const items = generateItemsStickyEveryN(10, 3);
    const ITEM_HEIGHT = 10;

    let component;
    await act(() => {
      component = create(
        <VirtualizedList
          initialNumToRender={1}
          windowSize={1}
          {...baseItemProps(items)}
          {...fixedHeightItemLayoutProps(ITEM_HEIGHT)}
        />,
      );
    });

    await act(() => {
      simulateLayout(component, {
        viewport: {width: 10, height: 50},
        content: {width: 10, height: 100},
      });
      performAllBatches();
    });

    // A windowSize of 1 means we will render just the viewport height (50dip).
    // Expect 5 10dip items to eventually be rendered, with sticky headers in
    // the first 5 propagated.
    expect(component).toMatchSnapshot();
  });

  it('keeps sticky headers above viewport visualized', async () => {
    const items = generateItemsStickyEveryN(20, 3);
    const ITEM_HEIGHT = 10;

    let component;
    await act(() => {
      component = create(
        <VirtualizedList
          initialNumToRender={1}
          windowSize={1}
          {...baseItemProps(items)}
          {...fixedHeightItemLayoutProps(ITEM_HEIGHT)}
        />,
      );
    });

    await act(() => {
      simulateLayout(component, {
        viewport: {width: 10, height: 50},
        content: {width: 10, height: 200},
      });
      performAllBatches();
    });

    await act(() => {
      simulateScroll(component, {x: 0, y: 150});
      performAllBatches();
    });

    // Scroll to the bottom 50 dip (last five items) of the content. Expect the
    // last five items to be rendered (possibly more if realization window is
    // larger), along with the most recent sticky header above the realization
    // region, even though they are out of the viewport window in layout
    // coordinates. This is because they will remain rendered even once
    // scrolled-past in layout space.
    expect(component).toMatchSnapshot();
  });

  it('does not forward stickyHeaderIndices when the prop is absent', async () => {
    let scrollProps;
    await act(() => {
      create(
        <VirtualizedList
          ListHeaderComponent={() => createElement('Header')}
          data={[{key: 'i1'}, {key: 'i2'}]}
          renderItem={({item}) => <item value={item.key} />}
          getItem={(data, index) => data[index]}
          getItemCount={data => data.length}
          renderScrollComponent={props => {
            scrollProps = props;
            return createElement('MockScrollView', props);
          }}
        />,
      );
    });
    expect(scrollProps).not.toBe(undefined);
    expect(scrollProps.stickyHeaderIndices).toEqual([]);
  });

  it('forwards stickyHeaderIndices including the header index when provided', async () => {
    let scrollProps;
    await act(() => {
      create(
        <VirtualizedList
          ListHeaderComponent={() => createElement('Header')}
          data={[{key: 'i1'}, {key: 'i2'}]}
          renderItem={({item}) => <item value={item.key} />}
          getItem={(data, index) => data[index]}
          getItemCount={data => data.length}
          stickyHeaderIndices={[0]}
          renderScrollComponent={props => {
            scrollProps = props;
            return createElement('MockScrollView', props);
          }}
        />,
      );
    });
    expect(scrollProps).not.toBe(undefined);
    expect(scrollProps.stickyHeaderIndices).toEqual([0]);
  });

  it('does not add a sticky header to the render mask when no sticky headers are configured', () => {
    const expectedRegions = [
      {first: 0, last: 9, isSpacer: true},
      {first: 10, last: 12, isSpacer: false},
      {first: 13, last: 19, isSpacer: true},
    ];

    expect(createRenderMaskForStickyHeaderTest().enumerateRegions()).toEqual(
      expectedRegions,
    );
    expect(
      createRenderMaskForStickyHeaderTest({
        stickyHeaderIndices: [],
      }).enumerateRegions(),
    ).toEqual(expectedRegions);
  });

  it('adds the closest sticky header above the viewport from unsorted stickyHeaderIndices', () => {
    expect(
      createRenderMaskForStickyHeaderTest({
        stickyHeaderIndices: [12, 0, 8.5, 7, 7, -1],
      }).enumerateRegions(),
    ).toEqual([
      {first: 0, last: 6, isSpacer: true},
      {first: 7, last: 7, isSpacer: false},
      {first: 8, last: 9, isSpacer: true},
      {first: 10, last: 12, isSpacer: false},
      {first: 13, last: 19, isSpacer: true},
    ]);
  });

  it('accounts for ListHeaderComponent offset when adding the closest sticky header', () => {
    expect(
      createRenderMaskForStickyHeaderTest({
        ListHeaderComponent: () => createElement('Header'),
        stickyHeaderIndices: [3],
      }).enumerateRegions(),
    ).toEqual([
      {first: 0, last: 1, isSpacer: true},
      {first: 2, last: 2, isSpacer: false},
      {first: 3, last: 9, isSpacer: true},
      {first: 10, last: 12, isSpacer: false},
      {first: 13, last: 19, isSpacer: true},
    ]);
  });

  it('uses the sticky wrapper layout for sticky header cells', async () => {
    // Sticky headers at 0, 5 and 10. Every cell is 50dip tall.
    const items = generateItemsStickyEveryN(15, 5);

    let component;
    await act(() => {
      component = create(
        <VirtualizedList initialNumToRender={15} {...baseItemProps(items)} />,
      );
    });

    await act(() => {
      simulateLayout(component, {
        viewport: {width: 10, height: 100},
        content: {width: 10, height: 750},
      });
      for (let i = 0; i < items.length; i++) {
        // Sticky header cells measure themselves relative to their wrapper.
        const y = items[i].sticky === true ? 0 : i * 50;
        simulateCellLayout(component, items, i, {
          width: 10,
          height: 50,
          x: 0,
          y,
        });
      }
    });

    // The wrapper reports after the cell's own layout.
    await act(() => {
      simulateStickyHeaderWrapperLayout(component, items, 5, {
        width: 10,
        height: 50,
        x: 0,
        y: 250,
      });
    });
    expect(getCellOffset(component, 5)).toBe(250);

    // The wrapper reports before the cell's own layout.
    await act(() => {
      simulateStickyHeaderWrapperLayout(component, items, 10, {
        width: 10,
        height: 50,
        x: 0,
        y: 500,
      });
      simulateCellLayout(component, items, 10, {
        width: 10,
        height: 50,
        x: 0,
        y: 0,
      });
    });
    expect(getCellOffset(component, 10)).toBe(500);

    // Cells that are not sticky keep using their own layout.
    expect(getCellOffset(component, 7)).toBe(350);
  });

  it('uses the cell layout again once a cell is no longer sticky', async () => {
    const items = generateItemsStickyEveryN(10, 5);
    const props = {initialNumToRender: 10, ...baseItemProps(items)};

    let component;
    await act(() => {
      component = create(<VirtualizedList {...props} />);
    });

    await act(() => {
      simulateLayout(component, {
        viewport: {width: 10, height: 100},
        content: {width: 10, height: 500},
      });
      simulateStickyHeaderWrapperLayout(component, items, 5, {
        width: 10,
        height: 50,
        x: 0,
        y: 250,
      });
    });
    expect(getCellOffset(component, 5)).toBe(250);

    await act(() => {
      component.update(<VirtualizedList {...props} stickyHeaderIndices={[]} />);
    });
    expect(findCellRenderer(component, items, 5).props.onLayout).toBe(
      undefined,
    );

    await act(() => {
      simulateCellLayout(component, items, 5, {
        width: 10,
        height: 50,
        x: 0,
        y: 260,
      });
    });
    expect(getCellOffset(component, 5)).toBe(260);
  });

  it('does not report items hidden behind a sticky list header', async () => {
    // A 120dip header is pinned over items 0-4. Items 5-10 are fully visible.
    expect(await viewableIndicesBelowStickyListHeader({})).toEqual([
      5, 6, 7, 8, 9, 10,
    ]);
  });

  it.each([
    ['inverted', {inverted: true}],
    ['invertStickyHeaders', {invertStickyHeaders: true}],
    ['stickyHeaderHiddenOnScroll', {stickyHeaderHiddenOnScroll: true}],
    [
      'StickyHeaderComponent',
      {StickyHeaderComponent: () => createElement('CustomStickyHeader')},
    ],
  ])(
    'keeps the whole viewport when sticky headers are drawn elsewhere (%s)',
    async (_name, props) => {
      expect(await viewableIndicesBelowStickyListHeader(props)).toEqual([
        4, 5, 6, 7, 8, 9, 10,
      ]);
    },
  );
});

it('unmounts sticky headers moved below viewport', async () => {
  const items = generateItemsStickyEveryN(20, 3);
  const ITEM_HEIGHT = 10;

  let component;
  await act(() => {
    component = create(
      <VirtualizedList
        initialNumToRender={1}
        windowSize={1}
        {...baseItemProps(items)}
        {...fixedHeightItemLayoutProps(ITEM_HEIGHT)}
      />,
    );
  });

  await act(() => {
    simulateLayout(component, {
      viewport: {width: 10, height: 50},
      content: {width: 10, height: 200},
    });
    performAllBatches();
  });

  await act(() => {
    simulateScroll(component, {x: 0, y: 150});
    performAllBatches();
  });

  await act(() => {
    simulateScroll(component, {x: 0, y: 0});
    performAllBatches();
  });

  // Scroll to the bottom 50 dip (last five items) of the content, then back up
  // to the first 5. Ensure that sticky items are unmounted once they are below
  // the render area.
  expect(component).toMatchSnapshot();
});

it('gracefully handles negative initialScrollIndex', async () => {
  const items = generateItems(10);
  const ITEM_HEIGHT = 10;

  const mockWarn = jest.spyOn(console, 'warn').mockImplementation(() => {});

  let component;
  await act(() => {
    component = create(
      <VirtualizedList
        initialScrollIndex={-1}
        initialNumToRender={4}
        {...baseItemProps(items)}
        {...fixedHeightItemLayoutProps(ITEM_HEIGHT)}
      />,
    );
  });

  expect(mockWarn).toHaveBeenCalledTimes(1);

  await act(() => {
    simulateLayout(component, {
      viewport: {width: 10, height: 50},
      content: {width: 10, height: 100},
    });
    performAllBatches();
  });

  expect(component).toMatchSnapshot();
  expect(mockWarn).toHaveBeenCalledTimes(1);
  mockWarn.mockRestore();
});

it('gracefully handles too large initialScrollIndex', async () => {
  const items = generateItems(10);
  const ITEM_HEIGHT = 10;

  const listRef = createRef();

  const mockWarn = jest.spyOn(console, 'warn').mockImplementation(() => {});

  let component;
  await act(() => {
    component = create(
      <VirtualizedList
        ref={listRef}
        initialScrollIndex={15}
        initialNumToRender={4}
        {...baseItemProps(items)}
        {...fixedHeightItemLayoutProps(ITEM_HEIGHT)}
      />,
    );
  });

  expect(mockWarn).toHaveBeenCalledTimes(1);
  listRef.current.scrollToEnd = jest.fn();

  await act(() => {
    simulateLayout(component, {
      viewport: {width: 10, height: 50},
      content: {width: 10, height: 100},
    });
    performAllBatches();
  });

  expect(mockWarn).toHaveBeenCalledTimes(1);
  mockWarn.mockRestore();

  expect(listRef.current.scrollToEnd).toHaveBeenLastCalledWith({
    animated: false,
  });
});

it('renders offset cells in initial render when initialScrollIndex set', async () => {
  const items = generateItems(10);
  const ITEM_HEIGHT = 10;

  let component;
  await act(() => {
    component = create(
      <VirtualizedList
        initialScrollIndex={4}
        initialNumToRender={4}
        {...baseItemProps(items)}
        {...fixedHeightItemLayoutProps(ITEM_HEIGHT)}
      />,
    );
  });

  // Check that the first render respects initialScrollIndex
  expect(component).toMatchSnapshot();
});

it('scrolls after content sizing with integer initialScrollIndex', async () => {
  const items = generateItems(10);
  const ITEM_HEIGHT = 10;

  const listRef = createRef(null);

  let component;
  await act(() => {
    component = create(
      <VirtualizedList
        initialScrollIndex={1}
        initialNumToRender={4}
        ref={listRef}
        {...baseItemProps(items)}
        {...fixedHeightItemLayoutProps(ITEM_HEIGHT)}
      />,
    );
  });

  const {scrollTo} = listRef.current.getScrollRef();

  await act(() => {
    simulateLayout(component, {
      viewport: {width: 10, height: 50},
      content: {width: 10, height: 200},
    });
    performAllBatches();
  });

  expect(scrollTo).toHaveBeenLastCalledWith({y: 10, animated: false});
});

it('scrolls after content sizing with near-zero initialScrollIndex', async () => {
  const items = generateItems(10);
  const ITEM_HEIGHT = 10;

  const listRef = createRef(null);

  let component;
  await act(() => {
    component = create(
      <VirtualizedList
        initialScrollIndex={0.0001}
        initialNumToRender={4}
        ref={listRef}
        {...baseItemProps(items)}
        {...fixedHeightItemLayoutProps(ITEM_HEIGHT)}
      />,
    );
  });

  const {scrollTo} = listRef.current.getScrollRef();

  await act(() => {
    simulateLayout(component, {
      viewport: {width: 10, height: 50},
      content: {width: 10, height: 200},
    });
    performAllBatches();
  });

  expect(scrollTo).toHaveBeenLastCalledWith({y: 0.001, animated: false});
});

it('scrolls after content sizing with near-end initialScrollIndex', async () => {
  const items = generateItems(10);
  const ITEM_HEIGHT = 10;

  const listRef = createRef(null);

  let component;
  await act(() => {
    component = create(
      <VirtualizedList
        initialScrollIndex={9.9999}
        initialNumToRender={4}
        ref={listRef}
        {...baseItemProps(items)}
        {...fixedHeightItemLayoutProps(ITEM_HEIGHT)}
      />,
    );
  });

  const {scrollTo} = listRef.current.getScrollRef();

  await act(() => {
    simulateLayout(component, {
      viewport: {width: 10, height: 50},
      content: {width: 10, height: 200},
    });
    performAllBatches();
  });

  expect(scrollTo).toHaveBeenLastCalledWith({y: 99.999, animated: false});
});

it('scrolls after content sizing with fractional initialScrollIndex (getItemLayout())', async () => {
  const items = generateItems(10);
  const itemHeights = [1, 2, 3, 4, 5, 6, 7, 8, 9, 10];
  const getItemLayout = (_, index) => ({
    length: itemHeights[index],
    offset: itemHeights.slice(0, index).reduce((a, b) => a + b, 0),
    index,
  });

  const listRef = createRef(null);

  let component;
  await act(() => {
    component = create(
      <VirtualizedList
        initialScrollIndex={1.5}
        initialNumToRender={4}
        ref={listRef}
        getItemLayout={getItemLayout}
        {...baseItemProps(items)}
      />,
    );
  });

  const {scrollTo} = listRef.current.getScrollRef();

  await act(() => {
    simulateLayout(component, {
      viewport: {width: 10, height: 50},
      content: {width: 10, height: 200},
    });
    performAllBatches();
  });

  expect(scrollTo).toHaveBeenLastCalledWith({y: 2.0, animated: false});
});

it('scrolls after content sizing with fractional initialScrollIndex (cached layout)', async () => {
  const items = generateItems(10);
  const listRef = createRef(null);

  let component;
  await act(() => {
    component = create(
      <VirtualizedList
        initialScrollIndex={1.5}
        initialNumToRender={4}
        ref={listRef}
        {...baseItemProps(items)}
      />,
    );
  });

  const {scrollTo} = listRef.current.getScrollRef();

  await act(() => {
    let y = 0;
    for (let i = 0; i < 10; ++i) {
      const height = i + 1;
      simulateCellLayout(component, items, i, {
        width: 10,
        height,
        x: 0,
        y,
      });
      y += height;
    }

    simulateLayout(component, {
      viewport: {width: 10, height: 50},
      content: {width: 10, height: 200},
    });
    performAllBatches();
  });

  expect(scrollTo).toHaveBeenLastCalledWith({y: 2.0, animated: false});
});

it('scrolls after content sizing with fractional initialScrollIndex (layout estimation)', async () => {
  const items = generateItems(10);
  const listRef = createRef(null);

  let component;
  await act(() => {
    component = create(
      <VirtualizedList
        initialScrollIndex={1.5}
        initialNumToRender={4}
        ref={listRef}
        {...baseItemProps(items)}
      />,
    );
  });

  const {scrollTo} = listRef.current.getScrollRef();

  await act(() => {
    let y = 0;
    for (let i = 5; i < 10; ++i) {
      const height = i + 1;
      simulateCellLayout(component, items, i, {
        width: 10,
        height,
        x: 0,
        y,
      });
      y += height;
    }

    simulateLayout(component, {
      viewport: {width: 10, height: 50},
      content: {width: 10, height: 200},
    });
    performAllBatches();
  });

  expect(scrollTo).toHaveBeenLastCalledWith({y: 12, animated: false});
});

it('initially renders nothing when initialNumToRender is 0', async () => {
  const items = generateItems(10);
  const ITEM_HEIGHT = 10;

  let component;
  await act(() => {
    component = create(
      <VirtualizedList
        initialNumToRender={0}
        {...baseItemProps(items)}
        {...fixedHeightItemLayoutProps(ITEM_HEIGHT)}
      />,
    );
  });

  // Only a spacer should be present (a single item is present in the legacy
  // implementation)
  expect(component).toMatchSnapshot();
});

it('does not over-render when there is less than initialNumToRender cells', async () => {
  const items = generateItems(10);
  const ITEM_HEIGHT = 10;

  let component;
  await act(() => {
    component = create(
      <VirtualizedList
        initialScrollIndex={4}
        initialNumToRender={20}
        {...baseItemProps(items)}
        {...fixedHeightItemLayoutProps(ITEM_HEIGHT)}
      />,
    );
  });

  // Check that the first render clamps to the last item when initialNumToRender
  // goes over it.
  expect(component).toMatchSnapshot();
});

it('retains initial render if initialScrollIndex == 0', async () => {
  const items = generateItems(20);
  const ITEM_HEIGHT = 10;

  let component;
  await act(() => {
    component = create(
      <VirtualizedList
        initialNumToRender={5}
        initialScrollIndex={0}
        windowSize={1}
        {...baseItemProps(items)}
        {...fixedHeightItemLayoutProps(ITEM_HEIGHT)}
      />,
    );
  });

  await act(() => {
    simulateLayout(component, {
      viewport: {width: 10, height: 50},
      content: {width: 10, height: 200},
    });
    performAllBatches();
  });

  await act(() => {
    simulateScroll(component, {x: 0, y: 150});
    performAllBatches();
  });

  // If initialScrollIndex is 0 (the default), we should never unmount the top
  // initialNumToRender as part of the "scroll to top optimization", even after
  // scrolling to the bottom five items.
  expect(component).toMatchSnapshot();
});

it('discards initial render if initialScrollIndex != 0', async () => {
  const items = generateItems(20);
  const ITEM_HEIGHT = 10;

  let component;
  await act(() => {
    component = create(
      <VirtualizedList
        initialScrollIndex={5}
        initialNumToRender={5}
        windowSize={1}
        {...baseItemProps(items)}
        {...fixedHeightItemLayoutProps(ITEM_HEIGHT)}
      />,
    );
  });

  await act(() => {
    simulateLayout(component, {
      viewport: {width: 10, height: 50},
      content: {width: 10, height: 200},
    });
    performAllBatches();
  });

  await act(() => {
    simulateScroll(component, {x: 0, y: 150});
    performAllBatches();
  });

  // If initialScrollIndex is not 0, we do not enable retaining initial render
  // as part of "scroll to top" optimization.
  expect(component).toMatchSnapshot();
});

it('expands render area by maxToRenderPerBatch on tick', async () => {
  const items = generateItems(20);
  const ITEM_HEIGHT = 10;

  const props = {
    initialNumToRender: 5,
    maxToRenderPerBatch: 2,
  };

  let component;
  await act(() => {
    component = create(
      <VirtualizedList
        {...baseItemProps(items)}
        {...fixedHeightItemLayoutProps(ITEM_HEIGHT)}
        {...props}
      />,
    );
  });

  await act(() => {
    simulateLayout(component, {
      viewport: {width: 10, height: 50},
      content: {width: 10, height: 200},
    });
    performNextBatch();
  });

  // We start by rendering 5 items in the initial render, but have default
  // windowSize, enabling eventual rendering up to 20 viewports worth of
  // content. We limit this to rendering 2 items per-batch via
  // maxToRenderPerBatch, so we should only have 7 items rendered after the
  // initial timer tick.
  expect(component).toMatchSnapshot();
});

it('does not adjust render area until content area layed out', async () => {
  const items = generateItems(20);
  const ITEM_HEIGHT = 10;

  let component;

  await act(() => {
    component = create(
      <VirtualizedList
        initialNumToRender={5}
        windowSize={10}
        {...baseItemProps(items)}
        {...fixedHeightItemLayoutProps(ITEM_HEIGHT)}
      />,
    );
  });

  await act(() => {
    simulateViewportLayout(component, {width: 10, height: 50});
    performAllBatches();
  });

  // We should not start layout-based logic to expand rendered area until
  // content is layed out. Expect only the 5 initial items to be rendered after
  // processing all batch work, even though the windowSize allows for more.
  expect(component).toMatchSnapshot();
});

it('does not move render area when initialScrollIndex is > 0 and offset not yet known', async () => {
  const items = generateItems(20);
  const ITEM_HEIGHT = 10;

  let component;

  await act(() => {
    component = create(
      <VirtualizedList
        initialNumToRender={5}
        initialScrollIndex={1}
        windowSize={10}
        {...baseItemProps(items)}
        {...fixedHeightItemLayoutProps(ITEM_HEIGHT)}
      />,
    );
  });

  await act(() => {
    simulateLayout(component, {
      viewport: {width: 10, height: 50},
      content: {width: 10, height: 100},
    });
    performAllBatches();
  });

  // 5 cells should be present starting at index 1, since we have not seen a
  // scroll event yet for current position.
  expect(component).toMatchSnapshot();
  const instance = component.getInstance();
  expect(instance.state.pendingScrollUpdateCount).toBe(1);
  expect(instance._hiPriInProgress).toBe(false);

  await act(() => {
    simulateScroll(component, {x: 0, y: 10});
  });

  expect(instance.state.pendingScrollUpdateCount).toBe(0);
  expect(instance.state.cellsAroundViewport.last).toBeGreaterThan(5);
  expect(instance._hiPriInProgress).toBe(false);
});

it('clamps render area when items removed for initialScrollIndex > 0 and scroller position not yet known', async () => {
  const items = generateItems(20);
  const lessItems = generateItems(15);
  const ITEM_HEIGHT = 10;

  let component;

  await act(() => {
    component = create(
      <VirtualizedList
        initialNumToRender={5}
        initialScrollIndex={14}
        windowSize={10}
        {...baseItemProps(items)}
        {...fixedHeightItemLayoutProps(ITEM_HEIGHT)}
      />,
    );
  });

  await act(() => {
    component.update(
      <VirtualizedList
        initialNumToRender={5}
        initialScrollIndex={14}
        windowSize={10}
        {...baseItemProps(lessItems)}
        {...fixedHeightItemLayoutProps(ITEM_HEIGHT)}
      />,
    );
  });

  await act(() => {
    simulateLayout(component, {
      viewport: {width: 10, height: 50},
      content: {width: 10, height: 100},
    });
    performAllBatches();
  });

  // The initial render range should be adjusted to not overflow the list
  expect(component).toMatchSnapshot();
});

it('adjusts render area with non-zero initialScrollIndex', async () => {
  const items = generateItems(20);
  const ITEM_HEIGHT = 10;

  let component;
  await act(() => {
    component = create(
      <VirtualizedList
        initialNumToRender={5}
        initialScrollIndex={1}
        windowSize={10}
        maxToRenderPerBatch={10}
        {...baseItemProps(items)}
        {...fixedHeightItemLayoutProps(ITEM_HEIGHT)}
      />,
    );
  });

  await act(() => {
    simulateLayout(component, {
      viewport: {width: 10, height: 50},
      content: {width: 10, height: 200},
    });
    simulateScroll(component, {x: 0, y: 10}); // simulate scroll offset for initialScrollIndex
  });

  await advanceUntilRenderAreaChanged(component);

  // We should expand the render area after receiving a message indicating we
  // arrived at initialScrollIndex.
  expect(component).toMatchSnapshot();
});

it('renders new items when data is updated with non-zero initialScrollIndex', async () => {
  const items = generateItems(2);
  const ITEM_HEIGHT = 10;

  let component;
  await act(() => {
    component = create(
      <VirtualizedList
        initialNumToRender={5}
        initialScrollIndex={1}
        windowSize={10}
        maxToRenderPerBatch={10}
        {...baseItemProps(items)}
        {...fixedHeightItemLayoutProps(ITEM_HEIGHT)}
      />,
    );
  });

  await act(() => {
    simulateLayout(component, {
      viewport: {width: 10, height: 20},
      content: {width: 10, height: 20},
    });
    performAllBatches();
  });

  const newItems = generateItems(4);

  await act(() => {
    component.update(
      <VirtualizedList
        initialNumToRender={5}
        initialScrollIndex={1}
        windowSize={10}
        maxToRenderPerBatch={10}
        {...baseItemProps(newItems)}
        {...fixedHeightItemLayoutProps(ITEM_HEIGHT)}
      />,
    );
  });

  await act(() => {
    performAllBatches();
  });

  // We expect all the items to be rendered
  expect(component).toMatchSnapshot();
});

it('renders initialNumToRender cells when virtualization disabled', async () => {
  const items = generateItems(10);
  const ITEM_HEIGHT = 10;

  let component;
  await act(() => {
    component = create(
      <VirtualizedList
        initialNumToRender={5}
        initialScrollIndex={1}
        disableVirtualization
        {...baseItemProps(items)}
        {...fixedHeightItemLayoutProps(ITEM_HEIGHT)}
      />,
    );
  });
  // We should render initialNumToRender items with no spacers on initial render
  // when virtualization is disabled
  expect(component).toMatchSnapshot();
});

it('renders no spacers up to initialScrollIndex on first render when virtualization disabled', async () => {
  const items = generateItems(10);
  const ITEM_HEIGHT = 10;

  let component;
  await act(() => {
    component = create(
      <VirtualizedList
        initialNumToRender={2}
        initialScrollIndex={4}
        maxToRenderPerBatch={1}
        disableVirtualization
        {...baseItemProps(items)}
        {...fixedHeightItemLayoutProps(ITEM_HEIGHT)}
      />,
    );
  });

  // There should be no spacers present in an offset initial render with
  // virtualization disabled. Only initialNumToRender items starting at
  // initialScrollIndex.
  expect(component).toMatchSnapshot();
});

it('expands first in viewport to render up to maxToRenderPerBatch on initial render', async () => {
  const items = generateItems(10);
  const ITEM_HEIGHT = 10;

  let component;
  await act(() => {
    component = create(
      <VirtualizedList
        initialNumToRender={2}
        initialScrollIndex={4}
        maxToRenderPerBatch={10}
        {...baseItemProps(items)}
        {...fixedHeightItemLayoutProps(ITEM_HEIGHT)}
      />,
    );
  });

  // When virtualization is disabled we may render items before initialItemIndex
  // if initialItemIndex + initialNumToRender < maxToRenderPerBatch. Expect cells
  // 0-3 to be rendered in this example, even though initialScrollIndex is 4.
  expect(component).toMatchSnapshot();
});

it('renders items before initialScrollIndex on first batch tick when virtualization disabled', async () => {
  const items = generateItems(10);
  const ITEM_HEIGHT = 10;

  let component;
  await act(() => {
    component = create(
      <VirtualizedList
        initialNumToRender={1}
        initialScrollIndex={5}
        maxToRenderPerBatch={1}
        disableVirtualization
        {...baseItemProps(items)}
        {...fixedHeightItemLayoutProps(ITEM_HEIGHT)}
      />,
    );
  });

  await act(() => {
    simulateLayout(component, {
      viewport: {width: 10, height: 50},
      content: {width: 10, height: 100},
    });
    performNextBatch();
  });

  // When virtualization is disabled, we render "maxToRenderPerBatch" items
  // sequentially per batch tick. Any items not yet rendered before
  // initialScrollIndex are currently rendered at this time. Expect the first
  // tick to render all items before initialScrollIndex, along with
  // maxToRenderPerBatch after.
  expect(component).toMatchSnapshot();
});

it('eventually renders all items when virtualization disabled', async () => {
  const items = generateItems(10);
  const ITEM_HEIGHT = 10;

  let component;
  await act(() => {
    component = create(
      <VirtualizedList
        initialNumToRender={5}
        initialScrollIndex={1}
        windowSize={1}
        maxToRenderPerBatch={10}
        disableVirtualization
        {...baseItemProps(items)}
        {...fixedHeightItemLayoutProps(ITEM_HEIGHT)}
      />,
    );
  });

  await act(() => {
    simulateLayout(component, {
      viewport: {width: 10, height: 50},
      content: {width: 10, height: 100},
    });
    performAllBatches();
  });

  // After all batch ticks, all items should eventually be rendered when\
  // virtualization is disabled.
  expect(component).toMatchSnapshot();
});

it('retains initial render region when an item is appended', async () => {
  const items = generateItems(10);
  const ITEM_HEIGHT = 10;

  let component;
  await act(() => {
    component = create(
      <VirtualizedList
        initialNumToRender={3}
        {...baseItemProps(items)}
        {...fixedHeightItemLayoutProps(ITEM_HEIGHT)}
      />,
    );
  });

  await act(() => {
    component.update(
      <VirtualizedList
        initialNumToRender={3}
        {...baseItemProps(items)}
        {...fixedHeightItemLayoutProps(ITEM_HEIGHT)}
        data={generateItems(11)}
      />,
    );
  });

  // Adding an item to the list before batch render should keep the existing
  // rendered items rendered. Expect the first 3 items rendered, and a spacer
  // for 8 items (including the 11th, added item).
  expect(component).toMatchSnapshot();
});

it('retains batch render region when an item is appended', async () => {
  const items = generateItems(10);
  const ITEM_HEIGHT = 10;

  let component;
  await act(() => {
    component = create(
      <VirtualizedList
        initialNumToRender={1}
        maxToRenderPerBatch={1}
        {...baseItemProps(items)}
        {...fixedHeightItemLayoutProps(ITEM_HEIGHT)}
      />,
    );
  });

  await act(() => {
    simulateLayout(component, {
      viewport: {width: 10, height: 50},
      content: {width: 10, height: 100},
    });
  });

  await advanceUntilLastCellIndexRendered(component, items.length - 1);

  await act(() => {
    component.update(
      <VirtualizedList
        initialNumToRender={1}
        maxToRenderPerBatch={1}
        {...baseItemProps(items)}
        {...fixedHeightItemLayoutProps(ITEM_HEIGHT)}
        data={generateItems(11)}
      />,
    );
  });

  // Adding an item to the list after batch render should keep the existing
  // rendered items rendered. We batch render 10 items, then add an 11th. Expect
  // the first ten items to be present, with a spacer for the 11th until the
  // next batch render.
  expect(component).toMatchSnapshot();
});

it('constrains batch render region when an item is removed', async () => {
  const items = generateItems(10);
  const ITEM_HEIGHT = 10;

  let component;
  await act(() => {
    component = create(
      <VirtualizedList
        initialNumToRender={1}
        maxToRenderPerBatch={1}
        {...baseItemProps(items)}
        {...fixedHeightItemLayoutProps(ITEM_HEIGHT)}
      />,
    );
  });

  await act(() => {
    simulateLayout(component, {
      viewport: {width: 10, height: 50},
      content: {width: 10, height: 100},
    });
    performAllBatches();
  });

  await act(() => {
    component.update(
      <VirtualizedList
        initialNumToRender={1}
        maxToRenderPerBatch={1}
        {...baseItemProps(items)}
        {...fixedHeightItemLayoutProps(ITEM_HEIGHT)}
        data={generateItems(5)}
      />,
    );
  });

  // If the number of items is reduced, we should remove the corresponding
  // already rendered items. Expect there to be 5 items present. New items in a
  // previously occupied index may also be immediately rendered.
  expect(component).toMatchSnapshot();
});

it('renders a zero-height tail spacer on initial render if getItemLayout not defined', async () => {
  const items = generateItems(10);

  let component;
  await act(() => {
    component = create(
      <VirtualizedList initialNumToRender={3} {...baseItemProps(items)} />,
    );
  });

  // Do not add space for out-of-viewport content on initial render when we do
  // not yet know how large it should be (no getItemLayout and cell onLayout not
  // yet called). Expect the tail spacer not to occupy space.
  expect(component).toMatchSnapshot();
});

it('renders zero-height tail spacer on batch render if cells not yet measured and getItemLayout not defined', async () => {
  const items = generateItems(10);

  let component;
  await act(() => {
    component = create(
      <VirtualizedList
        initialNumToRender={3}
        maxToRenderPerBatch={1}
        windowSize={1}
        {...baseItemProps(items)}
      />,
    );
  });

  await act(() => {
    simulateLayout(component, {
      viewport: {width: 10, height: 50},
      content: {width: 10, height: 200},
    });
    performNextBatch();
  });

  // Do not add space for out-of-viewport content unless the cell has previously
  // been layed out and measurements cached. Expect the tail spacer not to
  // occupy space.
  expect(component).toMatchSnapshot();
});

it('renders tail spacer up to last measured index if getItemLayout not defined', async () => {
  const items = generateItems(10);

  let component;
  await act(() => {
    component = create(
      <VirtualizedList
        initialNumToRender={3}
        maxToRenderPerBatch={1}
        windowSize={1}
        {...baseItemProps(items)}
      />,
    );
  });

  await act(() => {
    const LAST_MEASURED_CELL = 6;
    for (let i = 0; i <= LAST_MEASURED_CELL; ++i) {
      simulateCellLayout(component, items, i, {
        width: 10,
        height: 10,
        x: 0,
        y: 10 * i,
      });
    }

    simulateLayout(component, {
      viewport: {width: 10, height: 50},
      content: {width: 10, height: 30},
    });
    performNextBatch();
  });

  // If cells in the out-of-viewport area have been measured, their space can be
  // incorporated into the tail spacer, without space for the cells we can not
  // measure until layout. Expect there to be a tail spacer occupying the space
  // for measured, but not yet rendered items (up to and including item 6).
  expect(component).toMatchSnapshot();
});

it('renders tail spacer up to last measured with irregular layout when getItemLayout undefined', async () => {
  const items = generateItems(10);

  let component;
  await act(() => {
    component = create(
      <VirtualizedList
        initialNumToRender={3}
        maxToRenderPerBatch={1}
        windowSize={1}
        {...baseItemProps(items)}
      />,
    );
  });

  await act(() => {
    const LAST_MEASURED_CELL = 6;

    let currentY = 0;
    for (let i = 0; i <= LAST_MEASURED_CELL; ++i) {
      simulateCellLayout(component, items, i, {
        width: 10,
        height: i,
        x: 0,
        y: currentY + i,
      });
      currentY += i;
    }

    simulateLayout(component, {
      viewport: {width: 10, height: 50},
      content: {width: 10, height: 30},
    });
    performNextBatch();
  });

  // If cells in the out-of-viewport area have been measured, their space can be
  // incorporated into the tail spacer, without space for the cells we can not
  // measure until layout. Expect there to be a tail spacer occupying the space
  // for measured, but not yet rendered items (up to and including item 6).
  expect(component).toMatchSnapshot();
});

it('renders full tail spacer if all cells measured', async () => {
  const items = generateItems(10);

  let component;
  await act(() => {
    component = create(
      <VirtualizedList
        initialNumToRender={3}
        maxToRenderPerBatch={1}
        windowSize={1}
        {...baseItemProps(items)}
      />,
    );
  });

  await act(() => {
    const LAST_MEASURED_CELL = 9;
    for (let i = 0; i <= LAST_MEASURED_CELL; ++i) {
      simulateCellLayout(component, items, i, {
        width: 10,
        height: 10,
        x: 0,
        y: 10 * i,
      });
    }

    simulateLayout(component, {
      viewport: {width: 10, height: 50},
      content: {width: 10, height: 30},
    });
    performNextBatch();
  });

  // The tail-spacer should occupy the space of all non-rendered items if all
  // items have been measured.
  expect(component).toMatchSnapshot();
});

it('renders windowSize derived region at top', async () => {
  const items = generateItems(10);
  const ITEM_HEIGHT = 10;

  let component;
  await act(() => {
    component = create(
      <VirtualizedList
        initialNumToRender={1}
        maxToRenderPerBatch={1}
        windowSize={3}
        {...baseItemProps(items)}
        {...fixedHeightItemLayoutProps(ITEM_HEIGHT)}
      />,
    );
  });

  await act(() => {
    simulateLayout(component, {
      viewport: {width: 10, height: 20},
      content: {width: 10, height: 100},
    });
    performAllBatches();
  });

  await act(() => {
    jest.runAllTimers();
  });
  // A windowSize of 3 means that we should render a viewport's worth of content
  // above and below the current. A 20 dip viewport at the top of the list means
  // we should render the top 4 10-dip items (for the current viewport, and
  // 20dip below).
  expect(component).toMatchSnapshot();
});

it('does not update state on a scroll that keeps the render window', async () => {
  const items = generateItems(10);
  const ITEM_HEIGHT = 10;
  const onEndReached = jest.fn();

  let component;
  await act(() => {
    component = create(
      <VirtualizedList
        initialNumToRender={1}
        maxToRenderPerBatch={1}
        windowSize={3}
        onEndReached={onEndReached}
        {...baseItemProps(items)}
        {...fixedHeightItemLayoutProps(ITEM_HEIGHT)}
      />,
    );
  });

  await act(() => {
    simulateLayout(component, {
      viewport: {width: 10, height: 20},
      content: {width: 10, height: 100},
    });
    performAllBatches();
  });

  await act(() => {
    jest.runAllTimers();
  });

  const setStateSpy = jest.spyOn(component.getInstance(), 'setState');

  // The window already covers the viewport at the top and the 20 dip below
  // it, so a scroll back to the top doesn't change it.
  await act(() => {
    simulateScroll(component, {x: 0, y: 0});
    jest.runAllTimers();
  });

  expect(setStateSpy).not.toHaveBeenCalled();

  const instance = component.getInstance();
  const componentDidUpdateSpy = jest.spyOn(instance, 'componentDidUpdate');

  await act(() => {
    // The high-priority update reads the final scroll position when React
    // processes it, so returning to the top makes the queued update a no-op.
    simulateScroll(component, {x: 0, y: 60});
    simulateScroll(component, {x: 0, y: 0});
  });

  expect(setStateSpy).toHaveBeenCalledTimes(1);
  expect(componentDidUpdateSpy).not.toHaveBeenCalled();
  expect(instance._hiPriInProgress).toBe(false);

  const previousWindow = instance.state.cellsAroundViewport;
  await act(() => {
    simulateScroll(component, {x: 0, y: 60});
  });

  // No timer tick should be needed for the next high-priority update.
  expect(instance.state.cellsAroundViewport.last).toBeGreaterThan(
    previousWindow.last,
  );
  expect(componentDidUpdateSpy).toHaveBeenCalledTimes(1);
  expect(instance._hiPriInProgress).toBe(false);

  const updateCellsToRenderSpy = jest.spyOn(instance, '_updateCellsToRender');
  const computeCellsUpdateSpy = jest.spyOn(
    VirtualizedList,
    '_computeCellsUpdate',
  );
  componentDidUpdateSpy.mockClear();
  await act(() => {
    simulateScroll(component, {x: 0, y: 0});
    for (let i = 0; i < items.length; i++) {
      instance._updateCellsToRender();
    }
  });

  expect(
    computeCellsUpdateSpy.mock.results.some(({value}) => value == null),
  ).toBe(true);
  expect(
    computeCellsUpdateSpy.mock.results.some(({value}) => value != null),
  ).toBe(true);
  expect(componentDidUpdateSpy).toHaveBeenCalledTimes(1);
  expect(updateCellsToRenderSpy).toHaveBeenCalledTimes(items.length + 1);
  expect(instance._hiPriInProgress).toBe(false);
  computeCellsUpdateSpy.mockRestore();

  let reenteredFromOnEndReached = false;
  onEndReached.mockImplementationOnce(() => {
    reenteredFromOnEndReached = true;
    simulateScroll(component, {x: 0, y: 0});
    expect(instance._hiPriInProgress).toBe(true);
  });

  const setState = VirtualizedList.prototype.setState.bind(instance);
  setStateSpy.mockRestore();
  jest.spyOn(instance, 'setState').mockImplementation((updater, onComplete) => {
    setState(
      updater,
      onComplete == null
        ? undefined
        : () => {
            onComplete();
            if (
              reenteredFromOnEndReached &&
              instance.state.cellsAroundViewport.last === items.length - 1
            ) {
              // The old completion must not release the new update queued
              // by onEndReached during componentDidUpdate.
              expect(instance._hiPriInProgress).toBe(true);
              instance._updateCellsToRender();
              expect(instance._hiPriInProgress).toBe(true);
            }
          },
    );
  });

  await act(() => {
    simulateScroll(component, {x: 0, y: 80});
    for (let i = 0; i < items.length; i++) {
      instance._updateCellsToRender();
    }
  });

  expect(reenteredFromOnEndReached).toBe(true);
  expect(instance._hiPriInProgress).toBe(false);
});

it('renders windowSize derived region in middle', async () => {
  const items = generateItems(10);
  const ITEM_HEIGHT = 10;

  let component;
  await act(() => {
    component = create(
      <VirtualizedList
        initialNumToRender={1}
        maxToRenderPerBatch={1}
        windowSize={3}
        {...baseItemProps(items)}
        {...fixedHeightItemLayoutProps(ITEM_HEIGHT)}
      />,
    );
  });

  await act(() => {
    simulateLayout(component, {
      viewport: {width: 10, height: 20},
      content: {width: 10, height: 100},
    });
    performAllBatches();
  });

  await act(() => {
    simulateScroll(component, {x: 0, y: 50});
  });

  await act(() => {
    performAllBatches();
  });

  await act(() => {
    jest.runAllTimers();
  });

  // A windowSize of 3 means that we should render a viewport's worth of content
  // above and below the current. A 20 dip viewport in the top of the list means
  // we should render the 6 10-dip items (for the current viewport, 20 dip above
  // and below), along with retaining the top initialNumToRenderItems. We seem
  // to actually render 7 in the middle due to rounding at the moment.
  expect(component).toMatchSnapshot();
});

it('renders windowSize derived region at bottom', async () => {
  const items = generateItems(10);
  const ITEM_HEIGHT = 10;

  let component;
  await act(() => {
    component = create(
      <VirtualizedList
        initialNumToRender={1}
        maxToRenderPerBatch={1}
        windowSize={3}
        {...baseItemProps(items)}
        {...fixedHeightItemLayoutProps(ITEM_HEIGHT)}
      />,
    );
  });

  await act(() => {
    simulateLayout(component, {
      viewport: {width: 10, height: 20},
      content: {width: 10, height: 100},
    });
    performAllBatches();
  });
  await act(() => {
    simulateScroll(component, {x: 0, y: 80});
  });

  await act(() => {
    performAllBatches();
  });

  await act(() => {
    jest.runAllTimers();
  });

  // A windowSize of 3 means that we should render a viewport's worth of content
  // above and below the current. A 20 dip viewport at the bottom of the list
  // means we should render the bottom 4 10-dip items (for the current viewport,
  // and 20dip above), along with retaining the top initialNumToRenderItems. We
  // seem to actually render 4 at the bottom due to rounding at the moment.
  expect(component).toMatchSnapshot();
});

it('calls _onCellLayout properly', async () => {
  const items = [{key: 'i1'}, {key: 'i2'}, {key: 'i3'}];
  const mock = jest.fn();
  let component;
  await act(() => {
    component = create(
      <VirtualizedList
        data={items}
        renderItem={({item}) => <item value={item.key} />}
        getItem={(data, index) => data[index]}
        getItemCount={data => data.length}
      />,
    );
  });
  const virtualList: VirtualizedList = component.getInstance();
  virtualList._onCellLayout = mock;
  await act(() => {
    component.update(
      <VirtualizedList
        data={[...items, {key: 'i4'}]}
        renderItem={({item}) => <item value={item.key} />}
        getItem={(data, index) => data[index]}
        getItemCount={data => data.length}
      />,
    );
  });
  const cell = virtualList._cellRefs.i4.current;
  const event = {
    nativeEvent: {layout: {x: 0, y: 0, width: 50, height: 50}, zoomScale: 1},
  };
  cell._onLayout(event);
  expect(mock).toHaveBeenCalledWith(event, 'i4', 3);
  expect(mock).not.toHaveBeenCalledWith(event, 'i3', 2);
});

it('keeps viewport below last focused rendered', async () => {
  const items = generateItems(20);
  const ITEM_HEIGHT = 10;

  let component;
  await act(() => {
    component = create(
      <VirtualizedList
        initialNumToRender={1}
        windowSize={1}
        {...baseItemProps(items)}
        {...fixedHeightItemLayoutProps(ITEM_HEIGHT)}
      />,
    );
  });

  await act(() => {
    simulateLayout(component, {
      viewport: {width: 10, height: 50},
      content: {width: 10, height: 200},
    });

    performAllBatches();
  });

  await act(() => {
    component.getInstance()._onCellFocusCapture(3);
  });

  await act(() => {
    simulateScroll(component, {x: 0, y: 150});
    performAllBatches();
  });

  // Cells 1-8 should remain rendered after scrolling to the bottom of the list
  expect(component).toMatchSnapshot();
});

it('virtualizes away last focused item if focus changes to a new cell', async () => {
  const items = generateItems(20);
  const ITEM_HEIGHT = 10;

  let component;
  await act(() => {
    component = create(
      <VirtualizedList
        initialNumToRender={1}
        windowSize={1}
        {...baseItemProps(items)}
        {...fixedHeightItemLayoutProps(ITEM_HEIGHT)}
      />,
    );
  });

  await act(() => {
    simulateLayout(component, {
      viewport: {width: 10, height: 50},
      content: {width: 10, height: 200},
    });

    performAllBatches();
  });

  await act(() => {
    component.getInstance()._onCellFocusCapture(3);
  });

  await act(() => {
    simulateScroll(component, {x: 0, y: 150});
    performAllBatches();
  });

  await act(() => {
    component.getInstance()._onCellFocusCapture(17);
  });

  // Cells 1-8 should no longer be rendered after focus is moved to the end of
  // the list
  expect(component).toMatchSnapshot();
});

it('keeps viewport above last focused rendered', async () => {
  const items = generateItems(20);
  const ITEM_HEIGHT = 10;

  let component;
  await act(() => {
    component = create(
      <VirtualizedList
        initialNumToRender={1}
        windowSize={1}
        {...baseItemProps(items)}
        {...fixedHeightItemLayoutProps(ITEM_HEIGHT)}
      />,
    );
  });

  await act(() => {
    simulateLayout(component, {
      viewport: {width: 10, height: 50},
      content: {width: 10, height: 200},
    });

    performAllBatches();
  });

  await act(() => {
    component.getInstance()._onCellFocusCapture(3);
  });

  await act(() => {
    simulateScroll(component, {x: 0, y: 150});
    performAllBatches();
  });

  await act(() => {
    component.getInstance()._onCellFocusCapture(17);
  });

  await act(() => {
    simulateScroll(component, {x: 0, y: 0});
    performAllBatches();
  });

  // Cells 12-19 should remain rendered after scrolling to the top of the list
  expect(component).toMatchSnapshot();
});

it('virtualizes away last focused index if item removed', async () => {
  const items = generateItems(20);
  const ITEM_HEIGHT = 10;

  let component;
  await act(() => {
    component = create(
      <VirtualizedList
        initialNumToRender={1}
        windowSize={1}
        {...baseItemProps(items)}
        {...fixedHeightItemLayoutProps(ITEM_HEIGHT)}
      />,
    );
  });

  await act(() => {
    simulateLayout(component, {
      viewport: {width: 10, height: 50},
      content: {width: 10, height: 200},
    });

    performAllBatches();
  });

  await act(() => {
    component.getInstance()._onCellFocusCapture(3);
  });

  await act(() => {
    simulateScroll(component, {x: 0, y: 150});
    performAllBatches();
  });

  const itemsWithoutFocused = [...items.slice(0, 3), ...items.slice(4)];
  await act(() => {
    component.update(
      <VirtualizedList
        initialNumToRender={1}
        windowSize={1}
        {...baseItemProps(itemsWithoutFocused)}
        {...fixedHeightItemLayoutProps(ITEM_HEIGHT)}
      />,
    );
  });

  // Cells 1-8 should no longer be rendered
  expect(component).toMatchSnapshot();
});

// Trigger: Items inserted at beginning of data array. FlatList re-renders, native mounts new views at top.
// Expected: Anchor view shifts downward by total height of prepended items. MVCP captures anchor's pre-mount frame,
// computes delta = newFrame - oldFrame, adjusts contentOffset to keep anchor at same screen position.
it('handles maintainVisibleContentPosition', async () => {
  const items = generateItems(20);
  const ITEM_HEIGHT = 10;

  let component;
  await act(() => {
    component = create(
      <VirtualizedList
        initialNumToRender={1}
        windowSize={1}
        maintainVisibleContentPosition={{minIndexForVisible: 0}}
        {...baseItemProps(items)}
        {...fixedHeightItemLayoutProps(ITEM_HEIGHT)}
      />,
    );
  });

  await act(() => {
    simulateLayout(component, {
      viewport: {width: 10, height: 50},
      content: {width: 10, height: items.length * ITEM_HEIGHT},
    });

    performAllBatches();
  });

  // Initial render.
  expect(component).toMatchSnapshot();

  // Add new items at the start of the list to trigger the maintainVisibleContentPosition adjustment.
  const newItems = [...generateItems(10, items.length), ...items];
  await act(() => {
    component.update(
      <VirtualizedList
        initialNumToRender={1}
        windowSize={1}
        maintainVisibleContentPosition={{minIndexForVisible: 0}}
        {...baseItemProps(newItems)}
        {...fixedHeightItemLayoutProps(ITEM_HEIGHT)}
      />,
    );
  });

  // Previously rendered cells should be rendered still.
  expect(component).toMatchSnapshot();

  // Simulate scroll adjustment from native maintainVisibleContentPosition.
  await act(() => {
    simulateContentLayout(component, {
      width: 10,
      height: newItems.length * ITEM_HEIGHT,
    });
    simulateScroll(component, {x: 0, y: 10 * ITEM_HEIGHT});
    performAllBatches();
  });

  // Previously rendered cells should be rendered still + starting to render new cells ahead.
  expect(component).toMatchSnapshot();
});

// Trigger: Items prepended in the same render as a cells update that moves the
// render window, e.g. when the app updates its data from a scroll event.
// Expected: The prepend is handled as if it rendered on its own.
it('handles a maintainVisibleContentPosition prepend batched with a cells update that moves the window', async () => {
  const items = generateItems(20);
  const ITEM_HEIGHT = 10;
  const list = data => (
    <VirtualizedList
      initialNumToRender={1}
      windowSize={1}
      maintainVisibleContentPosition={{minIndexForVisible: 0}}
      {...baseItemProps(data)}
      {...fixedHeightItemLayoutProps(ITEM_HEIGHT)}
    />
  );

  let component;
  await act(() => {
    component = create(list(items));
  });
  await act(() => {
    simulateLayout(component, {
      viewport: {width: 10, height: 50},
      content: {width: 10, height: items.length * ITEM_HEIGHT},
    });
    performAllBatches();
  });
  const instance = component.getInstance();
  expect(instance.state.cellsAroundViewport).toEqual({first: 0, last: 4});

  // The cells update has to move the window, so it isn't skipped, and its
  // updater runs with the new props.
  await act(() => {
    simulateScroll(component, {x: 0, y: 50});
    component.update(list([...generateItems(10, items.length), ...items]));
  });

  // Rows 5..9, now in the viewport, are at 15..19 after the prepend.
  expect(instance.state.cellsAroundViewport).toEqual({first: 14, last: 19});
  expect(instance.state.pendingScrollUpdateCount).toBe(1);
  expect(instance.state.firstVisibleItemKey).toBe(20);
});

// Trigger: An equal-count change at the head (the key at minIndexForVisible
// changes), followed by a prepend.
// Expected: The prepend is handled, and the anchor key tracks the head.
it('handles a maintainVisibleContentPosition prepend after an equal-count change at the head', async () => {
  const items = generateItems(20);
  const ITEM_HEIGHT = 10;
  const list = data => (
    <VirtualizedList
      initialNumToRender={1}
      windowSize={1}
      maintainVisibleContentPosition={{minIndexForVisible: 0}}
      {...baseItemProps(data)}
      {...fixedHeightItemLayoutProps(ITEM_HEIGHT)}
    />
  );

  let component;
  await act(() => {
    component = create(list(items));
  });
  await act(() => {
    simulateLayout(component, {
      viewport: {width: 10, height: 50},
      content: {width: 10, height: items.length * ITEM_HEIGHT},
    });
    performAllBatches();
  });
  const instance = component.getInstance();

  const shiftedItems = [...generateItems(19, 1), {key: 20}];
  await act(() => {
    component.update(list(shiftedItems));
    performAllBatches();
  });
  await act(() => {
    component.update(list([...generateItems(10, 100), ...shiftedItems]));
  });

  expect(instance.state.cellsAroundViewport).toEqual({first: 10, last: 14});
  expect(instance.state.firstVisibleItemKey).toBe(100);
});

// Trigger: Item at anchor position removed from data array.
// Expected: Anchor shifts to next visible item. MVCP captures new anchor's frame, computes delta, adjusts scroll.
it('handles maintainVisibleContentPosition when anchor moves before minIndexForVisible', async () => {
  const items = generateItems(20);
  const ITEM_HEIGHT = 10;

  // Render a list with `minIndexForVisible: 1`
  let component;
  await act(() => {
    component = create(
      <VirtualizedList
        initialNumToRender={1}
        windowSize={1}
        maintainVisibleContentPosition={{minIndexForVisible: 1}}
        {...baseItemProps(items)}
        {...fixedHeightItemLayoutProps(ITEM_HEIGHT)}
      />,
    );
  });

  await act(() => {
    simulateLayout(component, {
      viewport: {width: 10, height: 50},
      content: {width: 10, height: items.length * ITEM_HEIGHT},
    });

    performAllBatches();
  });

  expect(component).toMatchSnapshot();

  // Remove the first item to shift the previous anchor to be before
  // `minIndexForVisible`.
  const [, ...restItems] = items;
  await act(() => {
    component.update(
      <VirtualizedList
        initialNumToRender={1}
        windowSize={1}
        maintainVisibleContentPosition={{minIndexForVisible: 1}}
        {...baseItemProps(restItems)}
        {...fixedHeightItemLayoutProps(ITEM_HEIGHT)}
      />,
    );
  });

  expect(component).toMatchSnapshot();
});

// Trigger: Multiple prepend operations in quick succession (no user interaction between batches).
// The `pendingScrollUpdateCount` mechanism prevents render window adjustment during MVCP corrections.
// Expected: Each prepend's delta applied sequentially. Anchor's final position after all prepends should be stable.
it('handles multiple rapid prepends with maintainVisibleContentPosition', async () => {
  const items = generateItems(20);
  const ITEM_HEIGHT = 10;

  let component;
  await act(() => {
    component = create(
      <VirtualizedList
        initialNumToRender={1}
        windowSize={1}
        maintainVisibleContentPosition={{minIndexForVisible: 0}}
        {...baseItemProps(items)}
        {...fixedHeightItemLayoutProps(ITEM_HEIGHT)}
      />,
    );
  });

  await act(() => {
    simulateLayout(component, {
      viewport: {width: 10, height: 50},
      content: {width: 10, height: items.length * ITEM_HEIGHT},
    });
    simulateScroll(component, {x: 0, y: 50});
    performAllBatches();
  });

  // First prepend: add 5 items at the start
  const afterFirstPrepend = [...generateItems(5, items.length), ...items];
  await act(() => {
    component.update(
      <VirtualizedList
        initialNumToRender={1}
        windowSize={1}
        maintainVisibleContentPosition={{minIndexForVisible: 0}}
        {...baseItemProps(afterFirstPrepend)}
        {...fixedHeightItemLayoutProps(ITEM_HEIGHT)}
      />,
    );
  });

  await act(() => {
    simulateContentLayout(component, {
      width: 10,
      height: afterFirstPrepend.length * ITEM_HEIGHT,
    });
    simulateScroll(component, {x: 0, y: 50 + 5 * ITEM_HEIGHT});
    performAllBatches();
  });

  expect(component).toMatchSnapshot();

  // Second prepend: add 3 more items at the start (rapid succession)
  const afterSecondPrepend = [
    ...generateItems(3, afterFirstPrepend.length),
    ...afterFirstPrepend,
  ];
  await act(() => {
    component.update(
      <VirtualizedList
        initialNumToRender={1}
        windowSize={1}
        maintainVisibleContentPosition={{minIndexForVisible: 0}}
        {...baseItemProps(afterSecondPrepend)}
        {...fixedHeightItemLayoutProps(ITEM_HEIGHT)}
      />,
    );
  });

  await act(() => {
    simulateContentLayout(component, {
      width: 10,
      height: afterSecondPrepend.length * ITEM_HEIGHT,
    });
    simulateScroll(component, {x: 0, y: 50 + 8 * ITEM_HEIGHT});
    performAllBatches();
  });

  expect(component).toMatchSnapshot();
});

// Trigger: Multiple prepends in quick succession.
// Expected: Delta computation stays bounded — anchor index should not drift beyond expected range.
it('maintainVisibleContentPosition delta stays bounded across consecutive updates', async () => {
  const ITEM_HEIGHT = 10;
  const VIEWPORT_HEIGHT = 50;

  let component;
  let currentItems = generateItems(20);

  await act(() => {
    component = create(
      <VirtualizedList
        initialNumToRender={1}
        windowSize={1}
        maintainVisibleContentPosition={{minIndexForVisible: 0}}
        {...baseItemProps(currentItems)}
        {...fixedHeightItemLayoutProps(ITEM_HEIGHT)}
      />,
    );
  });

  await act(() => {
    simulateLayout(component, {
      viewport: {width: 10, height: VIEWPORT_HEIGHT},
      content: {width: 10, height: currentItems.length * ITEM_HEIGHT},
    });
    simulateScroll(component, {x: 0, y: 50});
    performAllBatches();
  });

  const initialScrollY = 50;
  const numPrepends = 5;
  const itemsPerPrepend = 3;

  const anchorBeforePrepend =
    component.getInstance().state.cellsAroundViewport.first;

  for (let i = 0; i < numPrepends; i++) {
    currentItems = [
      ...generateItems(itemsPerPrepend, currentItems.length),
      ...currentItems,
    ];

    await act(() => {
      component.update(
        <VirtualizedList
          initialNumToRender={1}
          windowSize={1}
          maintainVisibleContentPosition={{minIndexForVisible: 0}}
          {...baseItemProps(currentItems)}
          {...fixedHeightItemLayoutProps(ITEM_HEIGHT)}
        />,
      );
    });

    await act(() => {
      simulateContentLayout(component, {
        width: 10,
        height: currentItems.length * ITEM_HEIGHT,
      });
      simulateScroll(component, {
        x: 0,
        y: initialScrollY + (i + 1) * itemsPerPrepend * ITEM_HEIGHT,
      });
      performAllBatches();
    });
  }

  const instance = component.getInstance();
  const anchorAfterPrepend = instance.state.cellsAroundViewport.first;
  expect(anchorAfterPrepend).toBeGreaterThanOrEqual(anchorBeforePrepend);
  expect(anchorAfterPrepend).toBeLessThanOrEqual(
    anchorBeforePrepend + numPrepends * itemsPerPrepend,
  );
});

// Trigger: Rapid prepends with minIndexForVisible > 0.
// Expected: Only items at or beyond minIndexForVisible are considered for anchor selection.
it('maintainVisibleContentPosition with minIndexForVisible > 0 handles rapid prepends', async () => {
  const items = generateItems(20);
  const ITEM_HEIGHT = 10;

  let component;
  await act(() => {
    component = create(
      <VirtualizedList
        initialNumToRender={1}
        windowSize={1}
        maintainVisibleContentPosition={{minIndexForVisible: 5}}
        {...baseItemProps(items)}
        {...fixedHeightItemLayoutProps(ITEM_HEIGHT)}
      />,
    );
  });

  await act(() => {
    simulateLayout(component, {
      viewport: {width: 10, height: 50},
      content: {width: 10, height: items.length * ITEM_HEIGHT},
    });
    simulateScroll(component, {x: 0, y: 50});
    performAllBatches();
  });

  const anchorBeforePrepend =
    component.getInstance().state.cellsAroundViewport.first;

  // Prepend 10 items — the anchor (item 5) should still be visible
  const afterPrepend = [...generateItems(10, items.length), ...items];
  await act(() => {
    component.update(
      <VirtualizedList
        initialNumToRender={1}
        windowSize={1}
        maintainVisibleContentPosition={{minIndexForVisible: 5}}
        {...baseItemProps(afterPrepend)}
        {...fixedHeightItemLayoutProps(ITEM_HEIGHT)}
      />,
    );
  });

  await act(() => {
    simulateContentLayout(component, {
      width: 10,
      height: afterPrepend.length * ITEM_HEIGHT,
    });
    simulateScroll(component, {x: 0, y: 50 + 10 * ITEM_HEIGHT});
    performAllBatches();
  });

  const anchorAfterPrepend =
    component.getInstance().state.cellsAroundViewport.first;
  expect(anchorAfterPrepend).toBeGreaterThanOrEqual(anchorBeforePrepend);
  expect(anchorAfterPrepend).toBeLessThanOrEqual(anchorBeforePrepend + 10);
});

// Trigger: Vertically inverted FlatList (inverted={true}). Items rendered in reverse order.
// Expected: Inverted mode uses CSS transforms (scaleY: -1) to flip visual order. Native subview order unchanged.
// MVCP finds first subview whose bottom edge is below scroll offset — the visually-topmost visible item.
it('maintainVisibleContentPosition with inverted VirtualizedList handles prepends', async () => {
  const items = generateItems(20);
  const ITEM_HEIGHT = 10;

  let component;
  await act(() => {
    component = create(
      <VirtualizedList
        initialNumToRender={1}
        windowSize={1}
        inverted
        maintainVisibleContentPosition={{minIndexForVisible: 0}}
        {...baseItemProps(items)}
        {...fixedHeightItemLayoutProps(ITEM_HEIGHT)}
      />,
    );
  });

  await act(() => {
    simulateLayout(component, {
      viewport: {width: 10, height: 50},
      content: {width: 10, height: items.length * ITEM_HEIGHT},
    });
    simulateScroll(component, {x: 0, y: 50});
    performAllBatches();
  });

  const anchorBeforePrepend =
    component.getInstance().state.cellsAroundViewport.first;

  // Prepend 10 items — in inverted mode, items are prepended to the visual top
  const afterPrepend = [...generateItems(10, items.length), ...items];
  await act(() => {
    component.update(
      <VirtualizedList
        initialNumToRender={1}
        windowSize={1}
        inverted
        maintainVisibleContentPosition={{minIndexForVisible: 0}}
        {...baseItemProps(afterPrepend)}
        {...fixedHeightItemLayoutProps(ITEM_HEIGHT)}
      />,
    );
  });

  await act(() => {
    simulateContentLayout(component, {
      width: 10,
      height: afterPrepend.length * ITEM_HEIGHT,
    });
    simulateScroll(component, {x: 0, y: 50 + 10 * ITEM_HEIGHT});
    performAllBatches();
  });

  const anchorAfterPrepend =
    component.getInstance().state.cellsAroundViewport.first;
  expect(anchorAfterPrepend).toBeGreaterThanOrEqual(anchorBeforePrepend);
  expect(anchorAfterPrepend).toBeLessThanOrEqual(anchorBeforePrepend + 10);
});

it('handles rapid prepends with coalesced scroll event (regression for #53542)', async () => {
  const items = generateItems(20);
  const ITEM_HEIGHT = 10;

  let component;
  await act(() => {
    component = create(
      <VirtualizedList
        initialNumToRender={1}
        windowSize={1}
        maintainVisibleContentPosition={{minIndexForVisible: 0}}
        {...baseItemProps(items)}
        {...fixedHeightItemLayoutProps(ITEM_HEIGHT)}
      />,
    );
  });

  await act(() => {
    simulateLayout(component, {
      viewport: {width: 10, height: 50},
      content: {width: 10, height: items.length * ITEM_HEIGHT},
    });
    simulateScroll(component, {x: 0, y: 50});
    performAllBatches();
  });

  const afterFirstPrepend = [...generateItems(5, items.length), ...items];
  const afterSecondPrepend = [
    ...generateItems(3, afterFirstPrepend.length),
    ...afterFirstPrepend,
  ];

  // Two rapid prepends WITHOUT intermediate scroll (coalesced native event)
  await act(() => {
    component.update(
      <VirtualizedList
        initialNumToRender={1}
        windowSize={1}
        maintainVisibleContentPosition={{minIndexForVisible: 0}}
        {...baseItemProps(afterFirstPrepend)}
        {...fixedHeightItemLayoutProps(ITEM_HEIGHT)}
      />,
    );
  });

  await act(() => {
    component.update(
      <VirtualizedList
        initialNumToRender={1}
        windowSize={1}
        maintainVisibleContentPosition={{minIndexForVisible: 0}}
        {...baseItemProps(afterSecondPrepend)}
        {...fixedHeightItemLayoutProps(ITEM_HEIGHT)}
      />,
    );
  });

  // Only ONE coalesced scroll event for both prepends (delta 8*ITEM_HEIGHT)
  // This simulates EventQueue coalescing: dispatchUniqueEvent replaces previous scroll
  // Previously: pending 0→1→2, scroll 2→1 (still blocked). Now: 0→1→1→0 (unblocked)
  await act(() => {
    simulateContentLayout(component, {
      width: 10,
      height: afterSecondPrepend.length * ITEM_HEIGHT,
    });
    simulateScroll(component, {x: 0, y: 50 + 8 * ITEM_HEIGHT});
    performAllBatches();
  });

  // Pending should be 0, not 1 – this fails on main before fix
  expect(component.getInstance().state.pendingScrollUpdateCount).toBe(0);
  expect(component.getInstance().state.firstVisibleItemKey).not.toBeNull();
  expect(
    component.getInstance().state.cellsAroundViewport.first,
  ).toBeGreaterThanOrEqual(0);
});

it('renders all cells after being hidden and revealed by Suspense with a pending batch update', async () => {
  const ITEM_HEIGHT = 40;
  const listRef = createRef();
  // The simulate* helpers only need `getInstance()`; the root here is a
  // Suspense boundary, so point them at the list instance via the ref.
  const list = {getInstance: () => listRef.current};

  // Mirrors react-freeze (react-native-screens `freezeOnBlur`): suspend on a
  // promise that never resolves so React hides the already-mounted subtree
  // (componentWillUnmount) and later reveals the same instance
  // (componentDidMount) instead of remounting it.
  const neverResolves = new Promise(() => {});
  function Freeze({freeze, children}) {
    if (freeze) {
      throw neverResolves;
    }
    return children;
  }

  const renderList = ({freeze, items}) => (
    <React.Suspense fallback={null}>
      <Freeze freeze={freeze}>
        <VirtualizedList
          ref={listRef}
          initialNumToRender={12}
          {...baseItemProps(items)}
          {...fixedHeightItemLayoutProps(ITEM_HEIGHT)}
        />
      </Freeze>
    </React.Suspense>
  );

  let component;
  await act(() => {
    component = create(renderList({freeze: false, items: []}), {
      unstable_isConcurrent: true,
    });
  });

  // Layout with no data schedules a low-priority batch update. Leave the
  // timer pending so it is still outstanding when the list is hidden.
  await act(() => {
    simulateLayout(list, {
      viewport: {width: 300, height: 600},
      content: {width: 300, height: 0},
    });
  });

  await act(() => {
    component.update(renderList({freeze: true, items: []}));
  });
  await act(() => {
    component.update(renderList({freeze: false, items: []}));
  });

  const items = generateItems(28);
  await act(() => {
    component.update(renderList({freeze: false, items}));
  });
  await act(() => {
    simulateContentLayout(list, {
      width: 300,
      height: items.length * ITEM_HEIGHT,
    });
    simulateScroll(list, {x: 0, y: 0});
  });

  // Each low-priority batch grows the render window by at most
  // `maxToRenderPerBatch` cells, so advance through several batching periods.
  for (let i = 0; i < 5; i++) {
    await act(() => {
      performAllBatches();
    });
  }

  expect(component.root.findAllByType('MockCellItem')).toHaveLength(
    items.length,
  );
});

function generateItems(count, startKey = 0) {
  return Array(count)
    .fill()
    .map((_, i) => ({key: i + startKey}));
}

function generateItemsStickyEveryN(count, n) {
  return Array(count)
    .fill()
    .map((_, i) => (i % n === 0 ? {key: i, sticky: true} : {key: i}));
}

function baseItemProps(items) {
  return {
    data: items,
    renderItem: ({item}) =>
      createElement('MockCellItem', {value: item.key, ...item}),
    getItem: (data, index) => data[index],
    getItemCount: data => data.length,
    stickyHeaderIndices: stickyHeaderIndices(items),
  };
}

function stickyHeaderIndices(items) {
  return items.filter(item => item.sticky).map(item => item.key);
}

function fixedHeightItemLayoutProps(height) {
  return {
    getItemLayout: (_, index) => ({
      length: height,
      offset: height * index,
      index,
    }),
  };
}

function createRenderMaskForStickyHeaderTest({
  ListHeaderComponent,
  stickyHeaderIndices: stickyHeaderIndicesForTest,
} = {}) {
  return VirtualizedList._createRenderMask(
    {
      data: {length: 20},
      getItem: (data, index) => index,
      getItemCount: data => data.length,
      initialScrollIndex: 1,
      ListHeaderComponent,
      stickyHeaderIndices: stickyHeaderIndicesForTest,
    },
    {
      first: 10,
      last: 12,
    },
  );
}

let lastViewportLayout;
let lastContentLayout;

function simulateLayout(component, args) {
  simulateViewportLayout(component, args.viewport);
  simulateContentLayout(component, args.content);
}

function simulateViewportLayout(component, dimensions) {
  lastViewportLayout = dimensions;
  component
    .getInstance()
    ._onLayout({nativeEvent: {layout: dimensions}, zoomScale: 1});
}

function simulateContentLayout(component, dimensions) {
  lastContentLayout = dimensions;
  component
    .getInstance()
    ._onContentSizeChange(dimensions.width, dimensions.height);
}

function simulateCellLayout(component, items, itemIndex, dimensions) {
  const instance = component.getInstance();
  const cellKey = VirtualizedList._keyExtractor(
    items[itemIndex],
    itemIndex,
    instance.props,
  );
  instance._onCellLayout(
    {nativeEvent: {layout: dimensions, zoomScale: 1}},
    cellKey,
    itemIndex,
  );
}

function findCellRenderer(component, items, itemIndex) {
  const cellKey = VirtualizedList._keyExtractor(
    items[itemIndex],
    itemIndex,
    component.getInstance().props,
  );
  return component.root.find(
    node => node.type === CellRenderer && node.props.cellKey === cellKey,
  );
}

// Mimics `ScrollViewStickyHeader`, which calls the cell element's `onLayout`
// with the layout of its wrapper.
function simulateStickyHeaderWrapperLayout(
  component,
  items,
  itemIndex,
  dimensions,
) {
  findCellRenderer(component, items, itemIndex).props.onLayout({
    nativeEvent: {layout: dimensions, zoomScale: 1},
  });
}

function getCellOffset(component, itemIndex) {
  const instance = component.getInstance();
  return instance.__getListMetrics().getCellMetrics(itemIndex, instance.props)
    .offset;
}

// Renders thirty 80dip items below a sticky 120dip list header in a 600dip
// viewport, scrolls to 400 and returns the indices reported as viewable.
async function viewableIndicesBelowStickyListHeader(props) {
  const items = generateItems(30);
  const onViewableItemsChanged = jest.fn();

  let component;
  await act(() => {
    component = create(
      <VirtualizedList
        {...baseItemProps(items)}
        ListHeaderComponent={() => createElement('Header')}
        stickyHeaderIndices={[0]}
        initialNumToRender={items.length}
        viewabilityConfig={{itemVisiblePercentThreshold: 100}}
        onViewableItemsChanged={onViewableItemsChanged}
        {...props}
      />,
    );
  });

  await act(() => {
    simulateLayout(component, {
      viewport: {width: 10, height: 600},
      content: {width: 10, height: 120 + items.length * 80},
    });
    component.getInstance()._onLayoutHeader({
      nativeEvent: {layout: {width: 10, height: 120, x: 0, y: 0}},
    });
    for (let i = 0; i < items.length; i++) {
      simulateCellLayout(component, items, i, {
        width: 10,
        height: 80,
        x: 0,
        y: 120 + i * 80,
      });
    }
    performAllBatches();
  });

  await act(() => {
    simulateScroll(component, {x: 0, y: 400});
    performAllBatches();
  });

  const lastCall = onViewableItemsChanged.mock.calls.at(-1)[0];
  return lastCall.viewableItems.map(token => token.index);
}

function simulateScroll(component, position) {
  component.getInstance()._onScroll({
    nativeEvent: {
      contentOffset: position,
      contentSize: lastContentLayout,
      layoutMeasurement: lastViewportLayout,
      zoomScale: 1,
    },
  });
}

async function advanceUntilRenderAreaChanged(component) {
  const instance = component.getInstance();
  const initialRenderArea = instance.state.cellsAroundViewport;
  const MAX_TIMER_STEPS = 20;

  for (let step = 0; step < MAX_TIMER_STEPS; step++) {
    const currentRenderArea = instance.state.cellsAroundViewport;
    const renderAreaChanged =
      currentRenderArea.first !== initialRenderArea.first ||
      currentRenderArea.last !== initialRenderArea.last;

    if (renderAreaChanged) {
      return;
    }

    await act(() => {
      performNextBatch();
    });
  }

  throw new Error(`Render area did not change`);
}

async function advanceUntilLastCellIndexRendered(component, targetLastIndex) {
  const instance = component.getInstance();
  const MAX_TIMER_STEPS = 20;

  for (let step = 0; step < MAX_TIMER_STEPS; step++) {
    if (instance.state.cellsAroundViewport.last === targetLastIndex) {
      return;
    }

    await act(() => {
      performNextBatch();
    });
  }

  throw new Error(`Target last index ${targetLastIndex} not rendered`);
}

function performAllBatches() {
  jest.runAllTimers();
}

function performNextBatch() {
  jest.advanceTimersToNextTimer(1);
}
