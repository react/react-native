/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @format
 */

export default class NumericFenwickTree {
  _capacity: number = 0;
  _tree: Float64Array = new Float64Array(1);

  add(index: number, delta: number): void {
    if (delta === 0 || index < 0) {
      return;
    }
    if (index >= this._capacity) {
      this._grow(index + 1);
    }
    for (
      let i = index + 1;
      i <= this._capacity;
      // eslint-disable-next-line no-bitwise
      i += i & -i
    ) {
      this._tree[i] += delta;
    }
  }

  prefixSum(index: number): number {
    if (index < 0 || this._capacity === 0) {
      return 0;
    }
    let sum = 0;
    let i = Math.min(index + 1, this._capacity);
    while (i > 0) {
      sum += this._tree[i];
      // eslint-disable-next-line no-bitwise
      i -= i & -i;
    }
    return sum;
  }

  rangeSum(first: number, last: number): number {
    if (last < first || this._capacity === 0) {
      return 0;
    }
    return this.prefixSum(last) - (first > 0 ? this.prefixSum(first - 1) : 0);
  }

  findNth(target: number): number {
    if (target <= 0 || this._capacity === 0) {
      return -1;
    }
    let pos = 0;
    let acc = 0;
    for (let step = this._capacity; step > 0; step = Math.floor(step / 2)) {
      const next = pos + step;
      if (next <= this._capacity && acc + this._tree[next] < target) {
        acc += this._tree[next];
        pos = next;
      }
    }
    return pos < this._capacity ? pos : -1;
  }

  clear(): void {
    this._capacity = 0;
    this._tree = new Float64Array(1);
  }

  _grow(minSize: number): void {
    const oldCap = this._capacity;
    let newCap = oldCap > 0 ? oldCap : 16;
    while (newCap < minSize) {
      newCap *= 2;
    }
    const nextTree = new Float64Array(newCap + 1);
    if (oldCap > 0) {
      nextTree.set(this._tree);
      const total = this._tree[oldCap];
      for (let p = oldCap * 2; p <= newCap; p *= 2) {
        nextTree[p] = total;
      }
    }
    this._capacity = newCap;
    this._tree = nextTree;
  }
}
