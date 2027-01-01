/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @format
 */

import SectionList from '../SectionList';
import * as React from 'react';
import ReactTestRenderer from 'react-test-renderer';

describe('SectionList', () => {
  it('defaults accessibilityRole to list on the underlying scroll view', async () => {
    let capturedProps;
    await ReactTestRenderer.act(() => {
      ReactTestRenderer.create(
        <SectionList
          sections={[{key: 's1', data: [{key: 'i1'}]}]}
          renderItem={({item}) => <item value={item.key} />}
          renderScrollComponent={props => {
            capturedProps = props;
            return <scroll {...props} />;
          }}
        />,
      );
    });

    expect(capturedProps?.accessibilityRole).toBe('list');
  });

  it('preserves explicit accessibilityRole, role, accessibilityLabel, and accessibilityCollection', async () => {
    let capturedProps;
    const accessibilityCollection = {
      rowCount: 1,
      columnCount: 1,
      hierarchical: false,
    };

    await ReactTestRenderer.act(() => {
      ReactTestRenderer.create(
        <SectionList
          sections={[{key: 's1', data: [{key: 'i1'}]}]}
          renderItem={({item}) => <item value={item.key} />}
          accessibilityRole="grid"
          accessibilityLabel="Shopping list"
          accessibilityCollection={accessibilityCollection}
          renderScrollComponent={props => {
            capturedProps = props;
            return <scroll {...props} />;
          }}
        />,
      );
    });

    expect(capturedProps?.accessibilityRole).toBe('grid');
    expect(capturedProps?.accessibilityLabel).toBe('Shopping list');
    expect(capturedProps?.accessibilityCollection).toEqual(
      accessibilityCollection,
    );
  });

  it('does not set default accessibilityRole when role prop is provided', async () => {
    let capturedProps;
    await ReactTestRenderer.act(() => {
      ReactTestRenderer.create(
        <SectionList
          sections={[{key: 's1', data: [{key: 'i1'}]}]}
          renderItem={({item}) => <item value={item.key} />}
          role="grid"
          accessibilityLabel="Shopping grid"
          renderScrollComponent={props => {
            capturedProps = props;
            return <scroll {...props} />;
          }}
        />,
      );
    });

    expect(capturedProps?.role).toBe('grid');
    expect(capturedProps?.accessibilityRole).toBeUndefined();
    expect(capturedProps?.accessibilityLabel).toBe('Shopping grid');
  });
});
