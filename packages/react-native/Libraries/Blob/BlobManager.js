/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @format
 */

import type {BlobPart} from './Blob';
import typeof BlobT from './Blob';
import type {BlobCollector, BlobData, BlobOptions} from './BlobTypes';

import DOMException from '../../src/private/webapis/errors/DOMException';
import NativeBlobModule from './NativeBlobModule';
import {toByteArray} from 'base64-js';
import invariant from 'invariant';

const Blob: BlobT = require('./Blob').default;
const BlobRegistry = require('./BlobRegistry');

/*eslint-disable no-bitwise */
/*eslint-disable eqeqeq */

declare function isArrayBufferView(
  value: unknown,
): implies value is $ArrayBufferView;
function isArrayBufferView(value: unknown) {
  return ArrayBuffer.isView(value);
}

/**
 * Based on the rfc4122-compliant solution posted at
 * http://stackoverflow.com/questions/105034
 */
function uuidv4(): string {
  return 'xxxxxxxx-xxxx-4xxx-yxxx-xxxxxxxxxxxx'.replace(/[xy]/g, c => {
    const r = (Math.random() * 16) | 0,
      v = c == 'x' ? r : (r & 0x3) | 0x8;
    return v.toString(16);
  });
}

function normalizeType(type: ?string): string {
  if (type == null || type === '') {
    return '';
  }
  const str = String(type);
  for (let i = 0; i < str.length; i++) {
    const code = str.charCodeAt(i);
    if (code < 0x20 || code > 0x7e) {
      return '';
    }
  }
  return str.toLowerCase();
}

function utf8ByteLength(str: string): number {
  let length = 0;
  for (let i = 0; i < str.length; i++) {
    const code = str.charCodeAt(i);
    if (code < 0x80) {
      length += 1;
    } else if (code < 0x800) {
      length += 2;
    } else if (
      code >= 0xd800 &&
      code <= 0xdbff &&
      i + 1 < str.length &&
      str.charCodeAt(i + 1) >= 0xdc00 &&
      str.charCodeAt(i + 1) <= 0xdfff
    ) {
      length += 4;
      i++;
    } else {
      length += 3;
    }
  }
  return length;
}

// **Temporary workaround**
// TODO(#24654): Use turbomodules for the Blob module.
// Blob collector is a jsi::HostObject that is used by native to know
// when the a Blob instance is deallocated. This allows to free the
// underlying native resources. This is a hack to workaround the fact
// that the current bridge infra doesn't allow to track js objects
// deallocation. Ideally the whole Blob object should be a jsi::HostObject.
function createBlobCollector(blobId: string): BlobCollector | null {
  if (global.__blobCollectorProvider == null) {
    return null;
  } else {
    return global.__blobCollectorProvider(blobId);
  }
}

async function readAsArrayBufferThroughBase64(
  data: BlobData,
): Promise<ArrayBuffer> {
  const NativeFileReaderModule = require('./NativeFileReaderModule').default;
  let dataURL;
  try {
    dataURL = await NativeFileReaderModule.readAsDataURL(data);
  } catch (error) {
    throw new DOMException(
      error instanceof Error ? error.message : String(error),
      'NotReadableError',
    );
  }
  const {buffer} = toByteArray(dataURL.slice(dataURL.lastIndexOf(',') + 1));
  invariant(
    buffer instanceof ArrayBuffer,
    'toByteArray allocates an ArrayBuffer.',
  );
  return buffer;
}

type NativeBlobPart =
  | {type: 'blob', data: BlobData}
  | {type: 'string', data: string}
  | {type: 'buffer', offset: number, size: number};

function concatBytes(chunks: Array<Uint8Array>, size: number): ArrayBuffer {
  if (chunks.length === 1) {
    const {buffer, byteLength} = chunks[0];
    if (buffer instanceof ArrayBuffer && byteLength === buffer.byteLength) {
      return buffer;
    }
  }
  const bytes = new Uint8Array(size);
  let offset = 0;
  for (const chunk of chunks) {
    bytes.set(chunk, offset);
    offset += chunk.byteLength;
  }
  return bytes.buffer;
}

/**
 * Module to manage blobs. Wrapper around the native blob module.
 */
class BlobManager {
  /**
   * If the native blob module is available.
   */
  static isAvailable: boolean = !!NativeBlobModule;

  static normalizeType: (type: ?string) => string = normalizeType;

  /**
   * Create blob from existing array of blobs, strings, or binary buffers.
   */
  static createFromParts(
    parts: ReadonlyArray<BlobPart>,
    options?: BlobOptions,
  ): Blob {
    invariant(NativeBlobModule, 'NativeBlobModule is available.');

    if (parts == null || typeof parts !== 'object') {
      throw new TypeError(
        "Failed to construct 'Blob': The provided value cannot be converted to a sequence.",
      );
    }

    if (
      options != null &&
      typeof options !== 'object' &&
      typeof options !== 'function'
    ) {
      throw new TypeError(
        "Failed to construct 'Blob': The provided value is not of type 'BlobPropertyBag'.",
      );
    }

    const endingsOption = options?.endings;
    const endings =
      endingsOption === undefined ? 'transparent' : String(endingsOption);
    if (endings !== 'transparent' && endings !== 'native') {
      throw new TypeError(
        `Failed to construct 'Blob': Failed to read the 'endings' property from 'BlobPropertyBag': The provided value '${endings}' is not a valid enum value of type EndingType.`,
      );
    }

    const {createFromPartsWithBuffer} = NativeBlobModule;
    const encoder =
      createFromPartsWithBuffer != null &&
      typeof global.TextEncoder === 'function'
        ? new TextEncoder()
        : null;

    const blobId = uuidv4();
    const items: Array<NativeBlobPart> = [];
    const binaryParts: Array<Uint8Array> = [];
    let binarySize = 0;

    const addBinaryPart = (bytes: Uint8Array) => {
      const lastItem = items[items.length - 1];
      if (lastItem?.type === 'buffer') {
        lastItem.size += bytes.byteLength;
      } else {
        items.push({
          type: 'buffer',
          offset: binarySize,
          size: bytes.byteLength,
        });
      }
      binaryParts.push(bytes);
      binarySize += bytes.byteLength;
    };

    for (const part of parts) {
      if (part instanceof ArrayBuffer) {
        addBinaryPart(new Uint8Array(part));
      } else if (isArrayBufferView(part)) {
        addBinaryPart(
          new Uint8Array(part.buffer, part.byteOffset, part.byteLength),
        );
      } else if (part instanceof Blob) {
        items.push({type: 'blob', data: part.data});
      } else {
        let str = String(part);
        if (endings === 'native') {
          str = str.replace(/\r\n|\r/g, '\n');
        }
        if (encoder != null) {
          addBinaryPart(encoder.encode(str));
        } else {
          items.push({type: 'string', data: str});
        }
      }
    }

    let size = 0;
    if (createFromPartsWithBuffer != null) {
      size = createFromPartsWithBuffer(
        items,
        concatBytes(binaryParts, binarySize),
        blobId,
      );
    } else {
      for (const item of items) {
        if (item.type === 'buffer') {
          throw new Error(
            "Creating blobs from 'ArrayBuffer' and 'ArrayBufferView' are not supported",
          );
        }
        size +=
          item.type === 'string' ? utf8ByteLength(item.data) : item.data.size;
      }
      NativeBlobModule.createFromParts(items, blobId);
    }

    return BlobManager.createFromOptions({
      blobId,
      offset: 0,
      size,
      type: normalizeType(options?.type),
      lastModified:
        options?.lastModified != null ? options.lastModified : Date.now(),
    });
  }

  static readsArrayBufferSynchronously: boolean =
    NativeBlobModule?.getArrayBuffer != null;

  static async readAsArrayBuffer(data: BlobData): Promise<ArrayBuffer> {
    const getArrayBuffer = NativeBlobModule?.getArrayBuffer;
    if (getArrayBuffer == null) {
      return readAsArrayBufferThroughBase64(data);
    }
    const {blobId, offset, size} = data;
    const buffer = getArrayBuffer(blobId, offset, size);
    if (buffer == null) {
      throw new DOMException(
        `Unable to resolve data for blob: ${blobId}`,
        'NotReadableError',
      );
    }
    return buffer;
  }

  /**
   * Create blob instance from blob data from native.
   * Used internally by modules like XHR, WebSocket, etc.
   */
  static createFromOptions(options: BlobData): Blob {
    BlobRegistry.register(options.blobId);
    // $FlowFixMe[prop-missing]
    // $FlowFixMe[unsafe-object-assign]
    return Object.assign(Object.create(Blob.prototype), {
      data:
        // Reuse the collector instance when creating from an existing blob.
        // This will make sure that the underlying resource is only deallocated
        // when all blobs that refer to it are deallocated.
        options.__collector == null
          ? {
              ...options,
              __collector: createBlobCollector(options.blobId),
            }
          : options,
    });
  }

  /**
   * Deallocate resources for a blob.
   */
  static release(blobId: string): void {
    invariant(NativeBlobModule, 'NativeBlobModule is available.');

    BlobRegistry.unregister(blobId);
    if (BlobRegistry.has(blobId)) {
      return;
    }
    NativeBlobModule.release(blobId);
  }

  /**
   * Inject the blob content handler in the networking module to support blob
   * requests and responses.
   */
  static addNetworkingHandler(): void {
    invariant(NativeBlobModule, 'NativeBlobModule is available.');

    NativeBlobModule.addNetworkingHandler();
  }

  /**
   * Indicate the websocket should return a blob for incoming binary
   * messages.
   */
  static addWebSocketHandler(socketId: number): void {
    invariant(NativeBlobModule, 'NativeBlobModule is available.');

    NativeBlobModule.addWebSocketHandler(socketId);
  }

  /**
   * Indicate the websocket should no longer return a blob for incoming
   * binary messages.
   */
  static removeWebSocketHandler(socketId: number): void {
    invariant(NativeBlobModule, 'NativeBlobModule is available.');

    NativeBlobModule.removeWebSocketHandler(socketId);
  }

  /**
   * Send a blob message to a websocket.
   */
  static sendOverSocket(blob: Blob, socketId: number): void {
    invariant(NativeBlobModule, 'NativeBlobModule is available.');

    NativeBlobModule.sendOverSocket(blob.data, socketId);
  }
}

export default BlobManager;
