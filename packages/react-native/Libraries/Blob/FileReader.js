/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @format
 */

import type {EventCallback} from '../../src/private/webapis/dom/events/EventTarget';
import type Blob from './Blob';

import Event from '../../src/private/webapis/dom/events/Event';
import {
  getEventHandlerAttribute,
  setEventHandlerAttribute,
} from '../../src/private/webapis/dom/events/EventHandlerAttributes';
import EventTarget from '../../src/private/webapis/dom/events/EventTarget';
import DOMException from '../../src/private/webapis/errors/DOMException';
import setWebInterfaceToStringTag from '../../src/private/webapis/webidl/setWebInterfaceToStringTag';
import BlobManager from './BlobManager';
import NativeFileReaderModule from './NativeFileReaderModule';

type ReadyState =
  | 0 // EMPTY
  | 1 // LOADING
  | 2; // DONE

type ReaderResult = string | ArrayBuffer;

const EMPTY = 0;
const LOADING = 1;
const DONE = 2;

// `setTimeout` waits for the next frame, so the task goes to the runtime
// scheduler where it is installed.
function queueTask(task: () => void): void {
  const scheduler = global.nativeRuntimeScheduler;
  if (scheduler != null) {
    scheduler.unstable_scheduleCallback(
      scheduler.unstable_ImmediatePriority,
      task,
    );
  } else {
    setTimeout(task, 0);
  }
}

class FileReader extends EventTarget {
  static EMPTY: number = EMPTY;
  static LOADING: number = LOADING;
  static DONE: number = DONE;

  EMPTY: number = EMPTY;
  LOADING: number = LOADING;
  DONE: number = DONE;

  _readyState: ReadyState;
  _error: ?DOMException;
  _result: ?ReaderResult;
  _aborted: boolean = false;
  _readId: number = 0;
  // Keep the Blob strongly referenced until the native read settles. If the
  // caller drops its own reference the Blob can be GC'd mid-read. Its
  // BlobCollector finalizer then frees the native buffer and the read fails
  // with "The specified blob is invalid".
  _blob: ?Blob;

  constructor() {
    super();
    this._reset();
  }

  _reset(): void {
    this._readyState = EMPTY;
    this._error = null;
    this._result = null;
    this._blob = null;
  }

  _startRead(methodName: string): number {
    if (this._readyState === LOADING) {
      throw new DOMException(
        `Failed to execute '${methodName}' on 'FileReader': The object is already busy reading Blobs.`,
        'InvalidStateError',
      );
    }
    this._aborted = false;
    this._error = null;
    this._result = null;
    const readId = ++this._readId;
    this._setReadyState(LOADING);
    return readId;
  }

  _setReadyState(newState: ReadyState) {
    this._readyState = newState;
    this.dispatchEvent(new Event('readystatechange'));
    if (newState === LOADING) {
      this.dispatchEvent(new Event('loadstart'));
    } else if (newState === DONE) {
      if (this._aborted) {
        this.dispatchEvent(new Event('abort'));
      } else if (this._error) {
        this.dispatchEvent(new Event('error'));
      } else {
        this.dispatchEvent(new Event('load'));
      }
      if (this._readyState !== LOADING) {
        this.dispatchEvent(new Event('loadend'));
      }
    }
  }

  _toDOMException(error: unknown): DOMException {
    if (error instanceof DOMException) {
      return error;
    }
    if (error instanceof Error) {
      return new DOMException(error.message, 'NotReadableError');
    }
    return new DOMException(String(error), 'NotReadableError');
  }

  readAsArrayBuffer(blob: ?Blob): void {
    if (blob == null) {
      throw new TypeError(
        "Failed to execute 'readAsArrayBuffer' on 'FileReader': parameter 1 is not of type 'Blob'",
      );
    }

    const readId = this._startRead('readAsArrayBuffer');
    // Skip if this read is no longer current: a synchronous loadstart or
    // readystatechange handler may have aborted or started another read during
    // _startRead, so setting _blob here would leak or clobber the newer read's.
    if (readId === this._readId) {
      this._blob = blob;
    }

    const settle = (setOutcome: () => void) => {
      const dispatchOutcome = () => {
        if (readId !== this._readId) {
          return;
        }
        this._blob = null;
        setOutcome();
        this._setReadyState(DONE);
      };
      if (BlobManager.readsArrayBufferSynchronously) {
        // Events fire from a later task, as they do after an asynchronous
        // native read: a handler attached once the read starts still runs.
        queueTask(dispatchOutcome);
      } else {
        dispatchOutcome();
      }
    };

    BlobManager.readAsArrayBuffer(blob.data).then(
      (buffer: ArrayBuffer) =>
        settle(() => {
          this._result = buffer;
        }),
      error =>
        settle(() => {
          this._error = this._toDOMException(error);
        }),
    );
  }

  readAsDataURL(blob: ?Blob): void {
    if (blob == null) {
      throw new TypeError(
        "Failed to execute 'readAsDataURL' on 'FileReader': parameter 1 is not of type 'Blob'",
      );
    }

    const readId = this._startRead('readAsDataURL');
    if (readId === this._readId) {
      this._blob = blob;
    }

    NativeFileReaderModule.readAsDataURL(blob.data).then(
      (text: string) => {
        if (readId !== this._readId) {
          return;
        }
        this._blob = null;
        this._result = text;
        this._setReadyState(DONE);
      },
      error => {
        if (readId !== this._readId) {
          return;
        }
        this._blob = null;
        this._error = this._toDOMException(error);
        this._setReadyState(DONE);
      },
    );
  }

  readAsText(blob: ?Blob, encoding: string = 'UTF-8'): void {
    if (blob == null) {
      throw new TypeError(
        "Failed to execute 'readAsText' on 'FileReader': parameter 1 is not of type 'Blob'",
      );
    }

    const readId = this._startRead('readAsText');
    if (readId === this._readId) {
      this._blob = blob;
    }

    NativeFileReaderModule.readAsText(blob.data, encoding).then(
      (text: string) => {
        if (readId !== this._readId) {
          return;
        }
        this._blob = null;
        this._result = text;
        this._setReadyState(DONE);
      },
      error => {
        if (readId !== this._readId) {
          return;
        }
        this._blob = null;
        this._error = this._toDOMException(error);
        this._setReadyState(DONE);
      },
    );
  }

  abort() {
    this._result = null;
    if (this._readyState === LOADING) {
      this._aborted = true;
      this._readId++;
      // The abandoned read's callbacks bail out on the readId check without
      // clearing _blob, so release it here, before dispatching the abort event
      // whose handler may start a new read that sets _blob again.
      this._blob = null;
      this._setReadyState(DONE);
    }
  }

  // $FlowFixMe[unsafe-getters-setters]
  get readyState(): ReadyState {
    return this._readyState;
  }

  // $FlowFixMe[unsafe-getters-setters]
  get error(): ?DOMException {
    return this._error;
  }

  // $FlowFixMe[unsafe-getters-setters]
  get result(): ?ReaderResult {
    return this._result;
  }

  // $FlowFixMe[unsafe-getters-setters]
  get onabort(): EventCallback | null {
    return getEventHandlerAttribute(this, 'abort');
  }

  // $FlowFixMe[unsafe-getters-setters]
  set onabort(listener: ?EventCallback) {
    setEventHandlerAttribute(this, 'abort', listener);
  }

  // $FlowFixMe[unsafe-getters-setters]
  get onerror(): EventCallback | null {
    return getEventHandlerAttribute(this, 'error');
  }

  // $FlowFixMe[unsafe-getters-setters]
  set onerror(listener: ?EventCallback) {
    setEventHandlerAttribute(this, 'error', listener);
  }

  // $FlowFixMe[unsafe-getters-setters]
  get onload(): EventCallback | null {
    return getEventHandlerAttribute(this, 'load');
  }

  // $FlowFixMe[unsafe-getters-setters]
  set onload(listener: ?EventCallback) {
    setEventHandlerAttribute(this, 'load', listener);
  }

  // $FlowFixMe[unsafe-getters-setters]
  get onloadstart(): EventCallback | null {
    return getEventHandlerAttribute(this, 'loadstart');
  }

  // $FlowFixMe[unsafe-getters-setters]
  set onloadstart(listener: ?EventCallback) {
    setEventHandlerAttribute(this, 'loadstart', listener);
  }

  // $FlowFixMe[unsafe-getters-setters]
  get onloadend(): EventCallback | null {
    return getEventHandlerAttribute(this, 'loadend');
  }

  // $FlowFixMe[unsafe-getters-setters]
  set onloadend(listener: ?EventCallback) {
    setEventHandlerAttribute(this, 'loadend', listener);
  }

  // $FlowFixMe[unsafe-getters-setters]
  get onprogress(): EventCallback | null {
    return getEventHandlerAttribute(this, 'progress');
  }

  // $FlowFixMe[unsafe-getters-setters]
  set onprogress(listener: ?EventCallback) {
    setEventHandlerAttribute(this, 'progress', listener);
  }
}

setWebInterfaceToStringTag(FileReader.prototype, 'FileReader');

export default FileReader;
