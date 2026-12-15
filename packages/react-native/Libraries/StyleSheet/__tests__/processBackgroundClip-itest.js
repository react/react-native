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
import processBackgroundClip from '../processBackgroundClip';

describe('processBackgroundClip', () => {
  it('preserves the layer order for CSS strings and arrays', () => {
    const boxes = ['content-box', 'padding-box', 'border-box'];
    expect(
      processBackgroundClip('CONTENT-box, padding-box ,border-box'),
    ).toEqual(boxes);
    expect(processBackgroundClip(boxes)).toEqual(boxes);
  });

  it('clears the whole list for invalid or missing values', () => {
    expect(processBackgroundClip('content-box, invalid')).toEqual([]);
    expect(processBackgroundClip('padding-box,')).toEqual([]);
    expect(processBackgroundClip(null)).toEqual([]);
  });
});
