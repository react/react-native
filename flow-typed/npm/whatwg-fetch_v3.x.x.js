/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict
 * @format
 */

declare module 'whatwg-fetch' {
  declare type CredentialsType = 'omit' | 'same-origin' | 'include';

  declare type ResponseType = 'default' | 'error';

  declare type BodyInit =
    string | URLSearchParams | FormData | Blob | ArrayBuffer | $ArrayBufferView;

  declare type RequestInfo = Request | URL | string;

  declare type RequestOptions = {
    body?: ?BodyInit,
    credentials?: CredentialsType,
    headers?: HeadersInit,
    method?: string,
    mode?: string,
    referrer?: string,
    signal?: ?AbortSignal,
  };

  declare type ResponseOptions = {
    status?: number,
    statusText?: string,
    headers?: HeadersInit,
  };

  declare type HeadersInit = Headers | {[key: string]: string};

  declare type ListenerOptions =
    | boolean
    | {
        capture?: boolean,
        once?: boolean,
        passive?: boolean,
      };

  declare class Headers {
    [Symbol.iterator](): Iterator<[string, string]>;
    constructor(init?: HeadersInit): void;
    append(name: string, value: string): void;
    delete(name: string): void;
    entries(): Iterator<[string, string]>;
    forEach(
      callback: (value: string, name: string, headers: Headers) => unknown,
      thisArg?: unknown,
    ): void;
    get(name: string): null | string;
    has(name: string): boolean;
    keys(): Iterator<string>;
    set(name: string, value: string): void;
    values(): Iterator<string>;
  }

  declare interface AbortSignal {
    aborted: boolean;
    addEventListener(
      type: string,
      listener: (event: Event) => unknown,
      options?: ListenerOptions,
    ): void;
    removeEventListener(
      type: string,
      listener: (event: Event) => unknown,
      options?: ListenerOptions,
    ): void;
  }

  declare class Request {
    constructor(input: RequestInfo, init?: RequestOptions): void;
    clone(): Request;

    url: string;

    credentials: CredentialsType;
    headers: Headers;
    method: string;
    mode: string;
    referrer: string;
    signal: ?AbortSignal;

    // Body methods and attributes
    bodyUsed: boolean;

    arrayBuffer(): Promise<ArrayBuffer>;
    blob(): Promise<Blob>;
    formData(): Promise<FormData>;
    json(): Promise<unknown>;
    text(): Promise<string>;
  }

  declare class Response {
    constructor(input?: ?BodyInit, init?: ResponseOptions): void;
    clone(): Response;
    static error(): Response;
    static redirect(url: string, status?: number): Response;

    type: ResponseType;
    url: string;
    ok: boolean;
    status: number;
    statusText: string;
    headers: Headers;

    // Body methods and attributes
    bodyUsed: boolean;

    arrayBuffer(): Promise<ArrayBuffer>;
    blob(): Promise<Blob>;
    formData(): Promise<FormData>;
    json(): Promise<unknown>;
    text(): Promise<string>;
  }

  declare class DOMException extends Error {
    constructor(message?: string, name?: string): void;
  }

  declare module.exports: {
    fetch(input: RequestInfo, init?: RequestOptions): Promise<Response>,
    Headers: typeof Headers,
    Request: typeof Request,
    Response: typeof Response,
    DOMException: typeof DOMException,
  };
}
