/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @format
 */

import {setPlatformObject} from '../webidl/PlatformObjects';
import setWebInterfaceToStringTag from '../webidl/setWebInterfaceToStringTag';
import withIllegalConstructor from '../webidl/withIllegalConstructor';

/**
 * The [`ResizeObserverSize`](https://developer.mozilla.org/en-US/docs/Web/API/ResizeObserverSize)
 * interface of the Resize Observer API is used to store the block and inline
 * sizes of a box as separate properties.
 *
 * It is returned by the `borderBoxSize`, `contentBoxSize` and
 * `devicePixelContentBoxSize` properties of `ResizeObserverEntry`.
 */
class ResizeObserverSize {
  _inlineSize: number;
  _blockSize: number;

  constructor(inlineSize: number, blockSize: number) {
    this._inlineSize = inlineSize;
    this._blockSize = blockSize;
  }

  /**
   * The length of the observed box in the inline dimension. For boxes with a
   * horizontal writing-mode, this is the horizontal dimension, or width; if
   * the writing-mode is vertical, this is the vertical dimension, or height.
   *
   * React Native assumes a horizontal writing-mode, so this is the width.
   */
  // $FlowFixMe[unsafe-getters-setters]
  get inlineSize(): number {
    return this._inlineSize;
  }

  /**
   * The length of the observed box in the block dimension. For boxes with a
   * horizontal writing-mode, this is the vertical dimension, or height; if the
   * writing-mode is vertical, this is the horizontal dimension, or width.
   *
   * React Native assumes a horizontal writing-mode, so this is the height.
   */
  // $FlowFixMe[unsafe-getters-setters]
  get blockSize(): number {
    return this._blockSize;
  }
}

setPlatformObject(ResizeObserverSize);

export function createResizeObserverSize(
  inlineSize: number,
  blockSize: number,
): ResizeObserverSize {
  return new ResizeObserverSize(inlineSize, blockSize);
}

export default withIllegalConstructor(
  ResizeObserverSize,
) as typeof ResizeObserverSize;

setWebInterfaceToStringTag(ResizeObserverSize.prototype, 'ResizeObserverSize');
