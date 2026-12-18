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

import typeof DOMExceptionT from '../../../src/private/webapis/errors/DOMException';
import typeof BlobT from '../Blob';
import typeof FileReaderT from '../FileReader';

type NativePart =
  | {type: 'blob', data: {blobId: string, offset: number, size: number}}
  | {type: 'string', data: string}
  | {type: 'buffer', offset: number, size: number};

function createInMemoryBlobModule(store: Map<string, Uint8Array>) {
  function read(blobId: string, offset: number, size: number): ?Uint8Array {
    const stored = store.get(blobId);
    if (
      stored == null ||
      offset < 0 ||
      size < 0 ||
      offset + size > stored.byteLength
    ) {
      return null;
    }
    return stored.slice(offset, offset + size);
  }

  return {
    ...require('../__mocks__/BlobModule').default,
    createFromPartsWithBuffer(
      parts: Array<NativePart>,
      buffer: ArrayBuffer,
      blobId: string,
    ): number {
      const chunks = parts.map(part => {
        if (part.type === 'string') {
          return Uint8Array.from(global.Buffer.from(part.data, 'utf8'));
        }
        if (part.type === 'buffer') {
          return new Uint8Array(buffer, part.offset, part.size);
        }
        const {blobId: partBlobId, offset, size} = part.data;
        const bytes = read(partBlobId, offset, size);
        if (bytes == null) {
          throw new Error('Invalid blob part');
        }
        return bytes;
      });
      const combined = new Uint8Array(
        chunks.reduce((total, chunk) => total + chunk.byteLength, 0),
      );
      let cursor = 0;
      for (const chunk of chunks) {
        combined.set(chunk, cursor);
        cursor += chunk.byteLength;
      }
      store.set(blobId, combined);
      return combined.byteLength;
    },
    getArrayBuffer(blobId: string, offset: number, size: number): ?ArrayBuffer {
      const buffer = read(blobId, offset, size)?.buffer;
      return buffer instanceof ArrayBuffer ? buffer : null;
    },
  };
}

describe('Blob', function () {
  let Blob: BlobT;
  let DOMException: DOMExceptionT;

  function loadWithBlobModule(BlobModule: {...}) {
    jest.resetModules();
    jest.doMock('../../BatchedBridge/NativeModules', () => ({
      __esModule: true,
      default: {
        BlobModule,
        FileReaderModule: require('../__mocks__/FileReaderModule').default,
      },
    }));
    Blob = require('../Blob').default;
    DOMException =
      require('../../../src/private/webapis/errors/DOMException').default;
  }

  beforeEach(() => {
    loadWithBlobModule(require('../__mocks__/BlobModule').default);
  });

  it('should create empty blob', () => {
    const blob = new Blob();
    expect(blob).toBeInstanceOf(Blob);
    expect(blob.data.offset).toBe(0);
    expect(blob.data.size).toBe(0);
    expect(blob.size).toBe(0);
    expect(blob.type).toBe('');
  });

  it('should create blob from other blobs and strings', () => {
    const blobA = new Blob();
    const blobB = new Blob();
    const textA = 'i \u2665 dogs';
    const textB = '\uD800\uDC00';
    const textC =
      'Z\u0351\u036B\u0343\u036A\u0302\u036B\u033D\u034F\u0334\u0319\u0324' +
      '\u031E\u0349\u035A\u032F\u031E\u0320\u034DA\u036B\u0357\u0334\u0362' +
      '\u0335\u031C\u0330\u0354L\u0368\u0367\u0369\u0358\u0320G\u0311\u0357' +
      '\u030E\u0305\u035B\u0341\u0334\u033B\u0348\u034D\u0354\u0339O\u0342' +
      '\u030C\u030C\u0358\u0328\u0335\u0339\u033B\u031D\u0333!\u033F\u030B' +
      '\u0365\u0365\u0302\u0363\u0310\u0301\u0301\u035E\u035C\u0356\u032C' +
      '\u0330\u0319\u0317';

    blobA.data.size = 34540;
    blobB.data.size = 65452;

    const blob = new Blob([blobA, blobB, textA, textB, textC]);

    expect(blob.size).toBe(
      blobA.size +
        blobB.size +
        global.Buffer.byteLength(textA, 'UTF-8') +
        global.Buffer.byteLength(textB, 'UTF-8') +
        global.Buffer.byteLength(textC, 'UTF-8'),
    );
    expect(blob.type).toBe('');
  });

  it('should slice a blob', () => {
    const blob = new Blob();

    blob.data.size = 34546;

    const sliceA = blob.slice(0, 2354);

    expect(sliceA.data.offset).toBe(0);
    expect(sliceA.size).toBe(2354);
    expect(sliceA.type).toBe('');

    const sliceB = blob.slice(2384, 7621);

    expect(sliceB.data.offset).toBe(2384);
    expect(sliceB.size).toBe(7621 - 2384);
    expect(sliceB.type).toBe('');

    const sliceC = blob.slice(34543, 34569);

    expect(sliceC.data.offset).toBe(34543);
    expect(sliceC.size).toBe(Math.min(blob.data.size, 34569) - 34543);
  });

  it('should slice a blob with a negative start', () => {
    const blob = new Blob();
    blob.data.size = 34546;

    // A negative start is relative to the end of the blob.
    const slice = blob.slice(-100);

    expect(slice.data.offset).toBe(34446);
    expect(slice.size).toBe(100);
  });

  it.each([
    [3, 3],
    [0, 0],
    [-2, 4],
    [-10, 0],
    [10, 6],
    [undefined, 6],
  ])('should use an end of %s when start is omitted', (end, expectedSize) => {
    const blob = new Blob(['abcdef']);
    const slice = blob.slice(undefined, end, 'text/plain');

    expect(slice.data.offset).toBe(0);
    expect(slice.size).toBe(expectedSize);
    expect(slice.type).toBe('text/plain');
    expect(slice.data.blobId).toBe(blob.data.blobId);
  });

  it('should preserve the source offset when start is omitted', () => {
    const blob = new Blob(['abcdefgh']).slice(2, 7);
    const slice = blob.slice(undefined, 2);

    expect(slice.data.offset).toBe(2);
    expect(slice.size).toBe(2);
    expect(blob.size).toBe(5);
  });

  it('should slice a blob with a negative end', () => {
    const blob = new Blob();
    blob.data.size = 34546;

    // A negative end is relative to the end of the blob.
    const slice = blob.slice(0, -100);

    expect(slice.data.offset).toBe(0);
    expect(slice.size).toBe(34446);
  });

  it('should return an empty slice when end precedes start', () => {
    const blob = new Blob();
    blob.data.size = 34546;

    const slice = blob.slice(200, 100);

    expect(slice.data.offset).toBe(200);
    expect(slice.size).toBe(0);
  });

  it('should slice a blob and sets a contentType', () => {
    const blob = new Blob();

    blob.data.size = 34546;

    const slice = blob.slice(0, 2354, 'text/plain');

    expect(slice.data.offset).toBe(0);
    expect(slice.size).toBe(2354);
    expect(slice.type).toBe('text/plain');
  });

  it('should close a blob', () => {
    const blob = new Blob();

    blob.close();

    expect(() => blob.size).toThrow();
  });

  describe('binary parts and read methods', () => {
    let store: Map<string, Uint8Array>;

    beforeEach(() => {
      store = new Map();
      loadWithBlobModule(createInMemoryBlobModule(store));
    });

    test('passes binary parts to the native module as ranges of one buffer', () => {
      const blobModule = createInMemoryBlobModule(store);
      const createFromPartsWithBuffer = jest.spyOn(
        blobModule,
        'createFromPartsWithBuffer',
      );
      loadWithBlobModule(blobModule);

      const bytes = new Uint8Array([1, 2, 3]);
      const single = new Blob([bytes]);
      const [singleParts, singleBuffer] =
        createFromPartsWithBuffer.mock.calls[0];
      expect(singleParts).toEqual([{type: 'buffer', offset: 0, size: 3}]);
      expect(singleBuffer).toBe(bytes.buffer);
      expect(single.size).toBe(3);

      const source = new Blob(['xyz']);
      const mixed = new Blob([bytes.subarray(1), 'a\u0000', source, bytes]);
      const [mixedParts, mixedBuffer] = createFromPartsWithBuffer.mock.calls[2];
      expect(mixedParts).toEqual([
        {type: 'buffer', offset: 0, size: 4},
        {type: 'blob', data: source.data},
        {type: 'buffer', offset: 4, size: 3},
      ]);
      expect(Array.from(new Uint8Array(mixedBuffer))).toEqual([
        2, 3, 0x61, 0, 1, 2, 3,
      ]);
      expect(mixed.size).toBe(10);
    });

    test('passes strings to the native module when TextEncoder is unavailable', async () => {
      const blobModule = createInMemoryBlobModule(store);
      const createFromPartsWithBuffer = jest.spyOn(
        blobModule,
        'createFromPartsWithBuffer',
      );
      loadWithBlobModule(blobModule);
      const {TextEncoder} = global;
      delete global.TextEncoder;

      try {
        const blob = new Blob(['a', new Uint8Array([1])]);
        expect(createFromPartsWithBuffer.mock.calls[0][0]).toEqual([
          {type: 'string', data: 'a'},
          {type: 'buffer', offset: 0, size: 1},
        ]);
        expect(blob.size).toBe(2);
      } finally {
        global.TextEncoder = TextEncoder;
      }
    });

    test('reads text through FileReaderModule when TextDecoder is unavailable', async () => {
      const blobModule = createInMemoryBlobModule(store);
      loadWithBlobModule(blobModule);
      const readAsText = jest
        .spyOn(require('../__mocks__/FileReaderModule').default, 'readAsText')
        .mockResolvedValue('decoded natively');
      const {TextDecoder} = global;
      delete global.TextDecoder;

      try {
        const blob = new Blob(['abcdef']).slice(1, 3);
        expect(await blob.text()).toBe('decoded natively');
        expect(readAsText).toHaveBeenCalledWith(blob.data, 'UTF-8');

        blob.close();
        await expect(blob.text()).rejects.toThrow(
          'Blob has been closed and is no longer available',
        );
      } finally {
        global.TextDecoder = TextDecoder;
        readAsText.mockRestore();
      }
    });

    test('registers no blob when the native module rejects the parts', () => {
      const blobModule = createInMemoryBlobModule(store);
      loadWithBlobModule(blobModule);
      const source = new Blob(['abc']);
      store.delete(source.data.blobId);
      const register = jest.spyOn(require('../BlobRegistry'), 'register');

      expect(() => new Blob([source, 'd'])).toThrow('Invalid blob part');
      expect(register).not.toHaveBeenCalled();
      expect(store.size).toBe(0);

      register.mockRestore();
    });

    test('rejects read methods on closed or unresolvable blobs', async () => {
      const closed = new Blob([new Uint8Array([1, 2])]);
      closed.close();

      await expect(closed.arrayBuffer()).rejects.toThrow(
        'Blob has been closed and is no longer available',
      );
      await expect(closed.bytes()).rejects.toThrow(
        'Blob has been closed and is no longer available',
      );
      await expect(closed.text()).rejects.toThrow(
        'Blob has been closed and is no longer available',
      );

      const evicted = new Blob([new Uint8Array([1, 2])]);
      store.delete(evicted.data.blobId);

      await expect(evicted.arrayBuffer()).rejects.toBeInstanceOf(DOMException);
      await expect(evicted.bytes()).rejects.toBeInstanceOf(DOMException);
      await expect(evicted.text()).rejects.toBeInstanceOf(DOMException);
    });

    describe('FileReader.readAsArrayBuffer', () => {
      let FileReader: FileReaderT;
      let tasks: Array<() => void>;

      const flushMicrotasks = async () => {
        for (let turn = 0; turn < 10; turn++) {
          await null;
        }
      };
      const runTasks = async () => {
        await flushMicrotasks();
        for (const task of tasks.splice(0)) {
          task();
        }
      };
      const bytesOf = (result: unknown) =>
        result instanceof ArrayBuffer
          ? Array.from(new Uint8Array(result))
          : null;

      beforeEach(() => {
        tasks = [];
        global.nativeRuntimeScheduler = {
          unstable_ImmediatePriority: 1,
          unstable_scheduleCallback: (priority: number, task: () => void) => {
            tasks.push(task);
          },
        };
        FileReader = require('../FileReader').default;
      });

      afterEach(() => {
        delete global.nativeRuntimeScheduler;
      });

      test('reads from the native module without base64', async () => {
        const readAsDataURL = jest.spyOn(
          require('../__mocks__/FileReaderModule').default,
          'readAsDataURL',
        );
        const read = (blob: InstanceType<BlobT>) =>
          new Promise<unknown>((resolve, reject) => {
            const reader = new FileReader();
            reader.onload = () => resolve(reader.result);
            reader.onerror = () => reject(reader.error);
            reader.readAsArrayBuffer(blob);
            expect(reader.readyState).toBe(FileReader.LOADING);
          });

        const result = read(
          new Blob([new Uint8Array([1, 2, 3, 4])]).slice(1, 3),
        );
        await runTasks();
        expect(bytesOf(await result)).toEqual([2, 3]);

        const evicted = new Blob([new Uint8Array([1, 2])]);
        store.delete(evicted.data.blobId);
        const failure = read(evicted);
        await runTasks();
        await expect(failure).rejects.toMatchObject({
          name: 'NotReadableError',
        });

        expect(readAsDataURL).not.toHaveBeenCalled();
        readAsDataURL.mockRestore();
      });

      test('fires events in a task after the read starts', async () => {
        const reader = new FileReader();
        reader.readAsArrayBuffer(new Blob([new Uint8Array([7, 8])]));
        await flushMicrotasks();
        expect(reader.readyState).toBe(FileReader.LOADING);
        expect(reader.result).toBe(null);
        expect(tasks).toHaveLength(1);

        const events: Array<string> = [];
        reader.onload = () => events.push('load');
        reader.onloadend = () => events.push('loadend');
        await runTasks();
        expect(events).toEqual(['load', 'loadend']);
        expect(reader.readyState).toBe(FileReader.DONE);
        expect(bytesOf(reader.result)).toEqual([7, 8]);

        const evicted = new Blob([new Uint8Array([1])]);
        store.delete(evicted.data.blobId);
        const failing = new FileReader();
        failing.readAsArrayBuffer(evicted);
        await flushMicrotasks();
        expect(failing.readyState).toBe(FileReader.LOADING);

        const failureEvents: Array<string> = [];
        failing.onload = () => failureEvents.push('load');
        failing.onerror = () => failureEvents.push('error');
        failing.onloadend = () => failureEvents.push('loadend');
        await runTasks();
        expect(failureEvents).toEqual(['error', 'loadend']);
        expect(failing.error?.name).toBe('NotReadableError');
        expect(failing.result).toBe(null);
      });

      test('drops the result of an aborted or superseded read', async () => {
        const aborted = new FileReader();
        const abortedEvents: Array<string> = [];
        aborted.onload = () => abortedEvents.push('load');
        aborted.onabort = () => abortedEvents.push('abort');
        aborted.onloadend = () => abortedEvents.push('loadend');
        aborted.readAsArrayBuffer(new Blob([new Uint8Array([1])]));
        aborted.abort();
        await runTasks();
        expect(abortedEvents).toEqual(['abort', 'loadend']);
        expect(aborted.result).toBe(null);

        const reused = new FileReader();
        reused.readAsArrayBuffer(new Blob([new Uint8Array([1])]));
        reused.abort();
        reused.readAsArrayBuffer(new Blob([new Uint8Array([2, 3])]));
        const loads: Array<unknown> = [];
        reused.onload = () => loads.push(reused.result);
        await runTasks();
        expect(loads.map(bytesOf)).toEqual([[2, 3]]);
      });

      test('fires events from a timer without the runtime scheduler', async () => {
        delete global.nativeRuntimeScheduler;

        const reader = new FileReader();
        reader.readAsArrayBuffer(new Blob([new Uint8Array([5])]));
        await flushMicrotasks();
        expect(reader.readyState).toBe(FileReader.LOADING);

        jest.runOnlyPendingTimers();
        expect(reader.readyState).toBe(FileReader.DONE);
        expect(bytesOf(reader.result)).toEqual([5]);
      });
    });
  });

  describe('without native support for binary parts', () => {
    test('reads through FileReaderModule', async () => {
      const blob = new Blob(['42']);
      expect(await blob.text()).toBe('42');
      expect(Array.from(await blob.bytes())).toEqual([52, 50]);
    });

    test.each([
      ['a\uD800b', 5],
      ['\uD800', 3],
      ['\uDC00a', 4],
      ['\uDC00\uD800', 6],
      ['\uD83D\uDE3A', 4],
      ['\u007F\u0080\u07FF\u0800\uFFFF', 11],
    ])('sizes the string %j as %i UTF-8 bytes', (text, expectedSize) => {
      expect(new Blob([text]).size).toBe(expectedSize);
      expect(global.Buffer.byteLength(text, 'utf8')).toBe(expectedSize);
    });

    test('rejects reads of a closed blob', async () => {
      const blob = new Blob(['42']);
      blob.close();
      await expect(blob.arrayBuffer()).rejects.toThrow(
        'Blob has been closed and is no longer available',
      );
    });

    test('rejects with NotReadableError when the native read fails', async () => {
      const readAsDataURL = jest
        .spyOn(
          require('../__mocks__/FileReaderModule').default,
          'readAsDataURL',
        )
        .mockRejectedValueOnce(new Error('The specified blob is invalid'));

      const failure = new Blob(['42']).arrayBuffer();
      await expect(failure).rejects.toBeInstanceOf(DOMException);
      await expect(failure).rejects.toMatchObject({
        name: 'NotReadableError',
        message: 'The specified blob is invalid',
      });

      readAsDataURL.mockRestore();
    });

    test('decodes the data after the last comma of the data URL', async () => {
      const readAsDataURL = jest
        .spyOn(
          require('../__mocks__/FileReaderModule').default,
          'readAsDataURL',
        )
        .mockResolvedValueOnce('data:text/plain,a=b;base64,AQID');

      expect(Array.from(await new Blob(['42']).bytes())).toEqual([1, 2, 3]);

      readAsDataURL.mockRestore();
    });

    test('throws for binary parts without passing them to the native module', () => {
      const createFromParts = jest.fn();
      loadWithBlobModule({
        ...require('../__mocks__/BlobModule').default,
        createFromParts,
      });

      expect(() => new Blob([new ArrayBuffer(4)])).toThrow(
        "Creating blobs from 'ArrayBuffer' and 'ArrayBufferView' are not supported",
      );
      expect(() => new Blob(['a', new Uint8Array(4)])).toThrow(
        "Creating blobs from 'ArrayBuffer' and 'ArrayBufferView' are not supported",
      );
      expect(createFromParts).not.toHaveBeenCalled();

      expect(new Blob(['a']).size).toBe(1);
      expect(createFromParts).toHaveBeenCalledTimes(1);
    });

    test('passes each hole in a sparse parts array to the native module as the string "undefined"', () => {
      const createFromParts = jest.fn();
      loadWithBlobModule({
        ...require('../__mocks__/BlobModule').default,
        createFromParts,
      });

      const blob = new Blob(new Array<string>(2));
      expect(createFromParts.mock.calls[0][0]).toEqual([
        {type: 'string', data: 'undefined'},
        {type: 'string', data: 'undefined'},
      ]);
      expect(blob.size).toBe(18);
    });
  });

  describe('with one of the two optional native methods', () => {
    test('creates binary blobs and reads them through FileReaderModule without getArrayBuffer', async () => {
      const store = new Map<string, Uint8Array>();
      const {getArrayBuffer: _, ...blobModule} =
        createInMemoryBlobModule(store);
      loadWithBlobModule(blobModule);

      const blob = new Blob([new Uint8Array([1, 2, 3]), 'a']);
      expect(blob.size).toBe(4);
      expect(Array.from(store.get(blob.data.blobId) ?? [])).toEqual([
        1, 2, 3, 0x61,
      ]);
      expect(Array.from(await blob.bytes())).toEqual([52, 50]);
    });

    test('reads natively and rejects binary parts without createFromPartsWithBuffer', async () => {
      const store = new Map<string, Uint8Array>();
      const {createFromPartsWithBuffer: _, ...blobModule} =
        createInMemoryBlobModule(store);
      loadWithBlobModule(blobModule);

      expect(() => new Blob([new Uint8Array(4)])).toThrow(
        "Creating blobs from 'ArrayBuffer' and 'ArrayBufferView' are not supported",
      );

      const blob = new Blob(['hé']);
      expect(blob.size).toBe(3);
      store.set(blob.data.blobId, new Uint8Array([0x68, 0xc3, 0xa9]));
      expect(await blob.text()).toBe('hé');
    });
  });
});
