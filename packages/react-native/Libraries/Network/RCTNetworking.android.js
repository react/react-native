/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @format
 */

import type {EventSubscription} from '../vendor/emitter/EventEmitter';
import type {RequestBody} from './convertRequestBody';
import type {RCTNetworkingEventDefinitions} from './RCTNetworkingEventDefinitions.flow';
import type {NativeResponseType} from './XMLHttpRequest';

// Do not require the native RCTNetworking module directly! Use this wrapper module instead.
// It will add the necessary requestId, so that you don't have to generate it yourself.
import NativeEventEmitter from '../EventEmitter/NativeEventEmitter';
import Platform from '../Utilities/Platform';
import convertRequestBody from './convertRequestBody';
import NativeNetworkingAndroid from './NativeNetworkingAndroid';

type Header = [string, string];
type HeadersMap = {[key: string]: string};

// Convert FormData headers to arrays, which are easier to consume in
// native on Android.
function convertHeadersMapToArray(headers: HeadersMap): Array<Header> {
  const headerArray: Array<Header> = [];
  for (const name in headers) {
    headerArray.push([name, headers[name]]);
  }
  return headerArray;
}

// Maximum positive signed 32-bit integer (matches Java `int` in NetworkingModule
// and fits in `uint32_t` in ReactCxxPlatform).
const MAX_REQUEST_ID = 0x7fffffff;

// Start at a random offset in [1, MAX_REQUEST_ID] instead of 1 so a newly
// created JS runtime (e.g. after reload) does not immediately reuse request IDs
// that may still be in flight from a previous runtime.
let _requestId: number =
  (Math.floor(Math.random() * MAX_REQUEST_ID) % MAX_REQUEST_ID) + 1;

function generateRequestId(): number {
  const requestId = _requestId;
  _requestId = _requestId >= MAX_REQUEST_ID ? 1 : _requestId + 1;
  return requestId;
}

const emitter = new NativeEventEmitter<RCTNetworkingEventDefinitions>(
  // T88715063: NativeEventEmitter only used this parameter on iOS. Now it uses it on all platforms, so this code was modified automatically to preserve its behavior
  // If you want to use the native module on other platforms, please remove this condition and test its behavior
  Platform.OS !== 'ios' ? null : NativeNetworkingAndroid,
);

/**
 * This object is a wrapper around the native RCTNetworking module. It adds a necessary unique
 * requestId to each network request that can be used to abort that request later on.
 */
const RCTNetworking = {
  addListener<K extends keyof RCTNetworkingEventDefinitions>(
    eventType: K,
    listener: (...rest: RCTNetworkingEventDefinitions[K]) => unknown,
    context?: unknown,
  ): EventSubscription {
    return emitter.addListener(eventType, listener, context);
  },

  sendRequest(
    method: string,
    trackingName: string | void,
    url: string,
    headers: HeadersMap,
    data: ?RequestBody,
    responseType: NativeResponseType,
    incrementalUpdates: boolean,
    timeout: number,
    callback: (requestId: number) => unknown,
    withCredentials: boolean,
  ) {
    const body = convertRequestBody(data);
    const formData = body?.formData;
    const nativeRequestBody =
      formData != null
        ? {
            ...body,
            formData: formData.map(part => ({
              ...part,
              headers: convertHeadersMapToArray(part.headers),
            })),
          }
        : body;
    const requestId = generateRequestId();
    const devToolsRequestId =
      global.__NETWORK_REPORTER__?.createDevToolsRequestId();
    NativeNetworkingAndroid.sendRequest(
      method,
      url,
      requestId,
      convertHeadersMapToArray(headers),
      {...nativeRequestBody, trackingName, devToolsRequestId},
      responseType,
      incrementalUpdates,
      timeout,
      withCredentials,
    );
    callback(requestId);
  },

  abortRequest(requestId: number) {
    NativeNetworkingAndroid.abortRequest(requestId);
  },

  clearCookies(callback: (result: boolean) => void) {
    NativeNetworkingAndroid.clearCookies(callback);
  },
};

export default RCTNetworking;
