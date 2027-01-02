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

function binaryToBase64(data: ArrayBuffer | $ArrayBufferView): string {
  if (!(data instanceof ArrayBuffer) && !ArrayBuffer.isView(data)) {
    throw new Error('data must be ArrayBuffer or typed array');
  }
  const bytes =
    data instanceof ArrayBuffer
      ? new Uint8Array(data)
      : new Uint8Array(data.buffer, data.byteOffset, data.byteLength);
  const {buffer, byteOffset, byteLength} = bytes;
  if (NativeBase64 != null && buffer instanceof ArrayBuffer) {
    return NativeBase64.encode(buffer, byteOffset, byteLength);
  }
  return base64.fromByteArray(bytes);
}

export default binaryToBase64;
