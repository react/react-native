/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @format
 */

'use strict';

// Keep layer indices intact. One invalid keyword invalidates the entire list.
export default function processBackgroundClip(
  value: ?(string | ReadonlyArray<string>),
): ReadonlyArray<string> {
  if (value == null) {
    return [];
  }
  const layers = typeof value === 'string' ? value.split(',') : value;
  const result = [];
  for (const layer of layers) {
    const box = typeof layer === 'string' ? layer.trim().toLowerCase() : '';
    if (
      box !== 'border-box' &&
      box !== 'padding-box' &&
      box !== 'content-box'
    ) {
      return [];
    }
    result.push(box);
  }
  return result;
}
