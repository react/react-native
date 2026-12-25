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

import NativeBase64 from '../../src/private/specs_DEPRECATED/modules/NativeBase64';

const base64 = require('base64-js');

function base64ToArrayBuffer(text: string): ArrayBuffer {
  if (NativeBase64 == null || text.length % 4 !== 0) {
    // $FlowFixMe[incompatible-type] base64-js allocates an `ArrayBuffer`, never a `SharedArrayBuffer`.
    return base64.toByteArray(text).buffer;
  }
  const paddingLength = text.endsWith('==') ? 2 : text.endsWith('=') ? 1 : 0;
  const output = new ArrayBuffer((text.length / 4) * 3 - paddingLength);
  NativeBase64.decode(text, output);
  return output;
}

export default base64ToArrayBuffer;
