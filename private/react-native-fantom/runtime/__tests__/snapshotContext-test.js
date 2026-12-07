/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @format
 */

import {setupSnapshotConfig, snapshotContext} from '../snapshotContext';

describe('toMatchSnapshot keys', () => {
  it('counts calls per full name across the file, like Jest', () => {
    setupSnapshotConfig({updateSnapshot: 'new', data: {}});

    snapshotContext.setTargetTest('same');
    snapshotContext.toMatchSnapshot('1', null);
    expect(Object.keys(snapshotContext.getSnapshotResults())).toEqual([
      'same 1',
    ]);

    snapshotContext.setTargetTest('other');
    snapshotContext.toMatchSnapshot('a', null);
    expect(Object.keys(snapshotContext.getSnapshotResults())).toEqual([
      'other 1',
    ]);

    snapshotContext.setTargetTest('same');
    snapshotContext.toMatchSnapshot('2', null);
    expect(Object.keys(snapshotContext.getSnapshotResults())).toEqual([
      'same 2',
    ]);
  });

  it('checks each test with the same full name against its own snapshot', () => {
    setupSnapshotConfig({
      updateSnapshot: 'none',
      data: {'same 1': '1', 'same 2': '2'},
    });

    snapshotContext.setTargetTest('same');
    snapshotContext.toMatchSnapshot('1', null);
    snapshotContext.setTargetTest('same');
    expect(() => snapshotContext.toMatchSnapshot('2', null)).not.toThrow();
    expect(snapshotContext.getSnapshotResults()).toEqual({
      'same 2': {pass: true},
    });
  });

  it('starts counting again for a new test file', () => {
    setupSnapshotConfig({updateSnapshot: 'new', data: {}});
    snapshotContext.setTargetTest('same');
    snapshotContext.toMatchSnapshot('1', null);

    setupSnapshotConfig({updateSnapshot: 'new', data: {}});
    snapshotContext.setTargetTest('same');
    snapshotContext.toMatchSnapshot('1', null);
    expect(Object.keys(snapshotContext.getSnapshotResults())).toEqual([
      'same 1',
    ]);
  });
});
