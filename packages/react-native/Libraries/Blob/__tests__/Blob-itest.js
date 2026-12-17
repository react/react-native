/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @format
 * @oncall react_native
 */

import '@react-native/fantom/src/setUpDefaultReactNativeEnvironment';

import * as Fantom from '@react-native/fantom';
import nullthrows from 'nullthrows';

function resolve<T>(read: () => Promise<T>): T {
  let result: ?{value: T};
  Fantom.runTask(async () => {
    result = {value: await read()};
  });
  return nullthrows(result).value;
}

function reject(read: () => Promise<unknown>): unknown {
  let result: ?{error: unknown};
  Fantom.runTask(async () => {
    try {
      await read();
    } catch (error) {
      result = {error};
    }
  });
  return nullthrows(result).error;
}

function readBytes(blob: Blob): Array<number> {
  return Array.from(resolve(() => blob.bytes()));
}

function readText(blob: Blob): string {
  return resolve(() => blob.text());
}

describe('Blob', () => {
  describe('constructor', () => {
    it('copies the bytes of ArrayBuffer, typed array and DataView parts', () => {
      const buffer = new Uint8Array([10, 20, 30, 40, 50, 60, 70, 80]).buffer;

      const blob = new Blob([
        buffer.slice(0, 1),
        new Uint8Array(buffer, 2, 3),
        new DataView(buffer, 5, 2),
        new Int16Array(buffer, 0, 1),
      ]);

      expect(blob.size).toBe(8);
      expect(readBytes(blob)).toEqual([10, 30, 40, 50, 60, 70, 10, 20]);
    });

    it('combines binary, string and blob parts', () => {
      const source = new Blob(['hello world']);

      const blob = new Blob([
        new Uint8Array([0x5b]),
        'hi ',
        source.slice(6, 11),
        new Uint8Array([0x5d]).buffer,
      ]);

      expect(blob.size).toBe(10);
      expect(readText(blob)).toBe('[hi world]');
    });

    it('encodes string parts as UTF-8', () => {
      const text = 'café 日本語 😺';

      const blob = new Blob([text]);

      expect(blob.size).toBe(20);
      expect(readText(blob)).toBe(text);
    });

    it('encodes an unpaired surrogate as U+FFFD', () => {
      const blob = new Blob(['a\uD800b']);

      expect(blob.size).toBe(5);
      expect(readText(blob)).toBe('a\uFFFDb');
    });

    it('reads each hole in a sparse parts array as the string "undefined"', () => {
      const blob = new Blob(new Array<string>(2));

      expect(blob.size).toBe(18);
      expect(readText(blob)).toBe('undefinedundefined');
    });

    it('creates an empty blob from empty binary parts', () => {
      const blob = new Blob([new ArrayBuffer(0), new Uint8Array(0)]);

      expect(blob.size).toBe(0);
      expect(resolve(() => blob.arrayBuffer()).byteLength).toBe(0);
      expect(readBytes(blob)).toEqual([]);
      expect(readText(blob)).toBe('');
    });

    it('copies binary parts, so later writes to them do not change the blob', () => {
      const input = new Uint8Array([1, 2, 3, 4]);

      const blob = new Blob([input]);
      input[0] = 99;
      input[3] = 88;

      expect(readBytes(blob)).toEqual([1, 2, 3, 4]);
    });

    it('throws a TypeError for parts that are not a sequence', () => {
      const message =
        "Failed to construct 'Blob': The provided value cannot be converted to a sequence.";

      // $FlowExpectedError[incompatible-type] testing invalid runtime value
      expect(() => new Blob('abc')).toThrow(message);
      // $FlowExpectedError[incompatible-type] testing invalid runtime value
      expect(() => new Blob(null)).toThrow(message);
    });

    describe('options', () => {
      it('lowercases type', () => {
        const blob = new Blob(['a'], {type: 'TEXT/Plain; Charset=UTF-8'});

        expect(blob.type).toBe('text/plain; charset=utf-8');
      });

      it('empties a type with a character outside printable ASCII', () => {
        const blob = new Blob(['a'], {type: 'text/plain\u0080'});

        expect(blob.type).toBe('');
      });

      it('converts line endings in string parts when endings is native', () => {
        const blob = new Blob(['a\r\nb\rc', new Uint8Array([0x0d, 0x0a])], {
          endings: 'native',
        });

        expect(readBytes(blob)).toEqual([
          0x61, 0x0a, 0x62, 0x0a, 0x63, 0x0d, 0x0a,
        ]);
      });

      it('reads endings before type and converts both to strings', () => {
        const accessed: Array<string> = [];

        const blob = new Blob(['a\r\nb'], {
          // $FlowExpectedError[unsafe-getters-setters] observing access order
          get type() {
            accessed.push('type');
            return 'Text/Plain';
          },
          // $FlowExpectedError[unsafe-getters-setters] observing access order
          get endings() {
            accessed.push('endings');
            // $FlowExpectedError[incompatible-type] testing string conversion
            return {toString: () => 'native'};
          },
        });

        expect(accessed).toEqual(['endings', 'type']);
        expect(blob.type).toBe('text/plain');
        expect(readText(blob)).toBe('a\nb');
      });

      it('uses defaults for a callable options argument', () => {
        // $FlowExpectedError[incompatible-type] testing invalid runtime value
        const blob = new Blob(['a\r\n'], function () {});

        expect(blob.type).toBe('');
        expect(readText(blob)).toBe('a\r\n');
      });

      it('throws a TypeError for options that are not an object', () => {
        // $FlowExpectedError[incompatible-type] testing invalid runtime value
        expect(() => new Blob([], 'text/plain')).toThrow(
          "Failed to construct 'Blob': The provided value is not of type 'BlobPropertyBag'.",
        );
      });

      it('throws a TypeError for an unknown endings value', () => {
        // $FlowExpectedError[incompatible-type] testing invalid runtime value
        expect(() => new Blob(['a'], {endings: 'invalid'})).toThrow(
          "Failed to construct 'Blob': Failed to read the 'endings' property from 'BlobPropertyBag': The provided value 'invalid' is not a valid enum value of type EndingType.",
        );
      });
    });
  });

  describe('slice', () => {
    it('reads the bytes of nested slices', () => {
      const blob = new Blob([new Uint8Array([0, 1, 2, 3, 4, 5, 6, 7, 8, 9])]);
      const outer = blob.slice(2, 8);

      expect(readBytes(outer)).toEqual([2, 3, 4, 5, 6, 7]);
      expect(readBytes(outer.slice(1, 4))).toEqual([3, 4, 5]);
      expect(readBytes(outer.slice(4, 2))).toEqual([]);
    });

    it('rounds fractional bounds to integers', () => {
      const blob = new Blob(['abcdef']);

      expect(readText(blob.slice(0.5, 2.5))).toBe('ab');
      expect(readText(blob.slice(1.4, 3.6))).toBe('bcd');
      expect(readText(blob.slice(-2.5))).toBe('ef');
      expect(readText(new Blob([blob.slice(0.5, 2.5), 'Z']))).toBe('abZ');
    });

    it('reads NaN bounds as 0', () => {
      const blob = new Blob(['abcdef']);

      expect(readText(blob.slice(NaN, NaN))).toBe('');
      expect(readText(blob.slice(NaN))).toBe('abcdef');
    });

    it('clamps infinite bounds to the blob', () => {
      const blob = new Blob(['abcdef']);

      expect(readText(blob.slice(-Infinity, Infinity))).toBe('abcdef');
    });

    it('lowercases its content type', () => {
      const blob = new Blob(['a']);

      expect(blob.slice(0, 1, 'Application/JSON').type).toBe(
        'application/json',
      );
    });
  });

  describe('arrayBuffer', () => {
    it('resolves with the bytes of the blob', () => {
      const blob = new Blob([new Uint8Array([0x00, 0x01, 0x7f, 0x80, 0xff])]);

      const buffer = resolve(() => blob.arrayBuffer());

      expect(buffer).toBeInstanceOf(ArrayBuffer);
      expect(Array.from(new Uint8Array(buffer))).toEqual([
        0x00, 0x01, 0x7f, 0x80, 0xff,
      ]);
    });

    it('resolves with a new copy on each call', () => {
      const blob = new Blob([new Uint8Array([5, 6, 7])]);

      const first = resolve(() => blob.arrayBuffer());
      new Uint8Array(first)[0] = 42;
      const second = resolve(() => blob.arrayBuffer());

      expect(second).not.toBe(first);
      expect(Array.from(new Uint8Array(second))).toEqual([5, 6, 7]);
    });

    it('rejects for a closed blob', () => {
      const blob = new Blob([new Uint8Array([1, 2])]);
      blob.close();

      const error = reject(() => blob.arrayBuffer());

      expect(error).toBeInstanceOf(Error);
      expect(error instanceof Error ? error.message : null).toBe(
        'Blob has been closed and is no longer available',
      );
    });
  });

  describe('bytes', () => {
    it('resolves with a Uint8Array of the bytes of the blob', () => {
      const blob = new Blob([new Uint8Array([0x00, 0x7f, 0xff])]);

      const bytes = resolve(() => blob.bytes());

      expect(bytes).toBeInstanceOf(Uint8Array);
      expect(Array.from(bytes)).toEqual([0x00, 0x7f, 0xff]);
    });

    it('resolves with a new copy on each call', () => {
      const blob = new Blob([new Uint8Array([5, 6, 7])]);

      resolve(() => blob.bytes())[1] = 99;

      expect(readBytes(blob)).toEqual([5, 6, 7]);
    });

    it('rejects for a closed blob', () => {
      const blob = new Blob([new Uint8Array([1, 2])]);
      blob.close();

      expect(reject(() => blob.bytes())).toBeInstanceOf(Error);
    });
  });

  describe('text', () => {
    it('drops a leading UTF-8 byte order mark', () => {
      const blob = new Blob([new Uint8Array([0xef, 0xbb, 0xbf, 0x7b, 0x7d])]);

      expect(readText(blob)).toBe('{}');
    });

    it('replaces each invalid UTF-8 byte with U+FFFD', () => {
      const blob = new Blob([new Uint8Array([0x61, 0xff, 0x62, 0xe2])]);

      expect(readText(blob)).toBe('a\uFFFDb\uFFFD');
    });

    it('replaces each part of a character split by a slice with U+FFFD', () => {
      const blob = new Blob(['é😺']).slice(1, 3);

      expect(readText(blob)).toBe('\uFFFD\uFFFD');
    });

    it('rejects for a closed blob', () => {
      const blob = new Blob(['a']);
      blob.close();

      expect(reject(() => blob.text())).toBeInstanceOf(Error);
    });
  });
});

describe('File', () => {
  it('supports binary parts and read methods', () => {
    const file = new File([new Uint8Array([72, 105])], 'greeting.txt', {
      type: 'text/plain',
    });

    expect(file.name).toBe('greeting.txt');
    expect(file.type).toBe('text/plain');
    expect(file.size).toBe(2);
    expect(readText(file)).toBe('Hi');
    expect(readBytes(file)).toEqual([72, 105]);
  });
});
