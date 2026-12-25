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

import NativeBase64 from '../../../src/private/specs_DEPRECATED/modules/NativeBase64';
import base64ToArrayBuffer from '../base64ToArrayBuffer';
import binaryToBase64 from '../binaryToBase64';
import base64 from 'base64-js';

const LENGTHS = [0, 1, 2, 3, 4, 5, 6, 255, 256, 257, 258, 16383, 100001];

function createBytes(length: number): Uint8Array {
  return new Uint8Array(length).map((_, i) => i * 31 + Math.floor(i / 256));
}

describe('base64ToArrayBuffer', () => {
  it('runs against the native module', () => {
    expect(NativeBase64 != null).toBe(true);
  });

  it('matches base64-js for every padding length', () => {
    for (const length of LENGTHS) {
      const bytes = createBytes(length);
      const text = base64.fromByteArray(bytes);

      expect(binaryToBase64(bytes)).toBe(text);
      const decoded = new Uint8Array(base64ToArrayBuffer(text));
      expect(decoded.length).toBe(length);
      expect(decoded.every((byte, i) => byte === bytes[i])).toBe(true);
    }
  });

  it('decodes concatenated and two-byte strings', () => {
    const bytes = createBytes(1000);
    const text = base64.fromByteArray(bytes);
    let concatenated = '';
    for (const character of text.split('')) {
      concatenated += character;
    }
    const twoByte = ('\u4e2d' + text).slice(1);

    for (const input of [concatenated, twoByte]) {
      expect(
        base64.fromByteArray(new Uint8Array(base64ToArrayBuffer(input))),
      ).toBe(text);
    }
  });

  it('accepts the URL-safe alphabet', () => {
    expect(Array.from(new Uint8Array(base64ToArrayBuffer('-_-_')))).toEqual(
      Array.from(base64.toByteArray('+/+/')),
    );
  });

  it('throws on a truncated string', () => {
    expect(() => base64ToArrayBuffer('abc')).toThrow();
  });

  it('encodes only the range a view covers', () => {
    const bytes = createBytes(100);

    expect(binaryToBase64(bytes.subarray(10, 21))).toBe(
      base64.fromByteArray(bytes.slice(10, 21)),
    );
    expect(binaryToBase64(new DataView(bytes.buffer, 7, 5))).toBe(
      base64.fromByteArray(bytes.slice(7, 12)),
    );
  });
});
