/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @format
 */

import NumericFenwickTree from '../NumericFenwickTree';

describe('NumericFenwickTree', () => {
  it('computes prefix and range sums across dynamic capacity growth', () => {
    const tree = new NumericFenwickTree();
    expect(tree.prefixSum(0)).toBe(0);
    expect(tree.rangeSum(0, 10)).toBe(0);

    tree.add(0, 100);
    tree.add(5, 250);
    tree.add(40, 500);
    tree.add(100, 75);

    expect(tree.prefixSum(-1)).toBe(0);
    expect(tree.prefixSum(0)).toBe(100);
    expect(tree.prefixSum(5)).toBe(350);
    expect(tree.prefixSum(40)).toBe(850);
    expect(tree.prefixSum(1000)).toBe(925);

    expect(tree.rangeSum(5, 40)).toBe(750);
    expect(tree.rangeSum(6, 39)).toBe(0);
    expect(tree.rangeSum(10, 5)).toBe(0);

    tree.add(5, -50);
    expect(tree.rangeSum(0, 40)).toBe(800);
  });

  it('finds the lowest index whose prefix sum reaches target via findNth', () => {
    const tree = new NumericFenwickTree();
    expect(tree.findNth(1)).toBe(-1);

    tree.add(3, 1);
    tree.add(17, 1);
    tree.add(64, 1);

    expect(tree.findNth(0)).toBe(-1);
    expect(tree.findNth(1)).toBe(3);
    expect(tree.findNth(2)).toBe(17);
    expect(tree.findNth(3)).toBe(64);
    expect(tree.findNth(4)).toBe(-1);

    tree.add(17, -1);
    expect(tree.findNth(1)).toBe(3);
    expect(tree.findNth(2)).toBe(64);
    expect(tree.findNth(3)).toBe(-1);
  });

  it('resets state on clear', () => {
    const tree = new NumericFenwickTree();
    tree.add(20, 42);
    expect(tree.prefixSum(20)).toBe(42);

    tree.clear();
    expect(tree.prefixSum(20)).toBe(0);
    expect(tree.findNth(1)).toBe(-1);

    tree.add(2, 15);
    expect(tree.prefixSum(2)).toBe(15);
  });
});
