/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @format
 */

import type Blob from './Blob';

import setWebInterfaceToStringTag from '../../src/private/webapis/webidl/setWebInterfaceToStringTag';
import NativeBlobModule from './NativeBlobModule';

let BLOB_URL_PREFIX = null;

if (
  NativeBlobModule &&
  typeof NativeBlobModule.getConstants().BLOB_URI_SCHEME === 'string'
) {
  const constants = NativeBlobModule.getConstants();
  // $FlowFixMe[unsafe-addition]
  BLOB_URL_PREFIX = constants.BLOB_URI_SCHEME + ':';
  if (typeof constants.BLOB_URI_HOST === 'string') {
    BLOB_URL_PREFIX += `//${constants.BLOB_URI_HOST}/`;
  }
}

/*
 * To allow Blobs be accessed via `content://` URIs,
 * you need to register `BlobProvider` as a ContentProvider in your app's `AndroidManifest.xml`:
 *
 * ```xml
 * <manifest>
 *   <application>
 *     <provider
 *       android:name="com.facebook.react.modules.blob.BlobProvider"
 *       android:authorities="@string/blob_provider_authority"
 *       android:exported="false"
 *     />
 *   </application>
 * </manifest>
 * ```
 * And then define the `blob_provider_authority` string in `res/values/strings.xml`.
 * Use a dotted name that's entirely unique to your app:
 *
 * ```xml
 * <resources>
 *   <string name="blob_provider_authority">your.app.package.blobs</string>
 * </resources>
 * ```
 */

export {URLSearchParams} from './URLSearchParams';

function validateBaseUrl(url: string) {
  // from this MIT-licensed gist: https://gist.github.com/dperini/729294
  return /^(?:(?:(?:https?|ftp):)?\/\/)(?:(?:[1-9]\d?|1\d\d|2[01]\d|22[0-3])(?:\.(?:1?\d{1,2}|2[0-4]\d|25[0-5])){2}(?:\.(?:[1-9]\d?|1\d\d|2[0-4]\d|25[0-4]))|(?:(?:[a-z0-9\u00a1-\uffff][a-z0-9\u00a1-\uffff_-]{0,62})?[a-z0-9\u00a1-\uffff]\.)*(?:[a-z\u00a1-\uffff]{2,}\.?))(?::\d{2,5})?(?:[/?#]\S*)?$/.test(
    url,
  );
}

// In http(s) and ws(s) URLs a '\' before the query or fragment means '/'.
// https://url.spec.whatwg.org/#authority-state
// Keep in sync with `+[RCTConvert NSURL:]`, so that the host reported here is
// the host that iOS connects to. OkHttp already does this on Android.
function normalizeBackslashes(url: string): string {
  return url.replace(/^(?:https?|wss?):[^?#]*/i, match =>
    match.replace(/\\/g, '/'),
  );
}

export class URL {
  _url: string;
  _searchParamsInstance: ?URLSearchParams = null;

  static createObjectURL(blob: Blob): string {
    if (BLOB_URL_PREFIX === null) {
      throw new Error('Cannot create URL for blob!');
    }
    return `${BLOB_URL_PREFIX}${blob.data.blobId}?offset=${blob.data.offset}&size=${blob.size}`;
  }

  static revokeObjectURL(url: string) {
    // Do nothing.
  }

  constructor(url: string, base?: string | URL) {
    const input = normalizeBackslashes(url);
    let baseUrl = null;
    if (base == null || base === '' || validateBaseUrl(input)) {
      this._url = input;
      if (this._url.includes('#')) {
        const split = this._url.split('#');
        const beforeHash = split[0];
        const website = beforeHash.split('://')[1];
        if (!website.includes('/')) {
          this._url = split.join('/#');
        }
      }

      // Only add trailing slash if URL has no path (just domain)
      if (
        !this._url.endsWith('/') &&
        !(this._url.includes('?') || this._url.includes('#'))
      ) {
        const afterProtocol = this._url.split('://')[1];
        if (afterProtocol && !afterProtocol.includes('/')) {
          this._url += '/';
        }
      }
    } else {
      if (typeof base === 'string') {
        baseUrl = base;
        if (!validateBaseUrl(baseUrl)) {
          throw new TypeError(`Invalid base URL: ${baseUrl}`);
        }
      } else {
        baseUrl = base.toString();
      }
      if (baseUrl.endsWith('/')) {
        baseUrl = baseUrl.slice(0, baseUrl.length - 1);
      }
      let path = input;
      if (!path.startsWith('/')) {
        path = `/${path}`;
      }
      if (baseUrl.endsWith(path)) {
        path = '';
      }
      this._url = normalizeBackslashes(`${baseUrl}${path}`);
    }
  }

  // Splits the authority into userinfo, hostname and port. It ends at the
  // first '/', '?' or '#', so an '@' or ':' after that is never read as part of
  // the host.
  _getAuthority(): {userinfo: string, hostname: string, port: string} {
    const match = this._url.match(/^[a-zA-Z][a-zA-Z\d+\-.]*:\/\/([^/?#]*)/);
    const authority = match ? match[1] : '';
    const atIndex = authority.lastIndexOf('@');
    const hostAndPort = authority.slice(atIndex + 1);
    // An IPv6 address is in brackets and has colons of its own.
    const hostMatch = hostAndPort.match(/^(?:\[[^\]]*\]|[^:]*)/);
    const hostname = hostMatch ? hostMatch[0] : '';
    const portMatch = hostAndPort.slice(hostname.length).match(/^:(\d+)$/);
    return {
      userinfo: authority.slice(0, Math.max(atIndex, 0)),
      hostname,
      port: portMatch ? portMatch[1] : '',
    };
  }

  _isHttp(): boolean {
    return /^https?:\/\//.test(this._url);
  }

  // $FlowFixMe[unsafe-getters-setters]
  get hash(): string {
    const hashMatch = this._url.match(/#([^/]*)/);
    return hashMatch ? `#${hashMatch[1]}` : '';
  }

  // $FlowFixMe[unsafe-getters-setters]
  get host(): string {
    if (!this._isHttp()) {
      return '';
    }
    const {hostname, port} = this._getAuthority();
    return port !== '' ? `${hostname}:${port}` : hostname;
  }

  // $FlowFixMe[unsafe-getters-setters]
  get hostname(): string {
    return this._isHttp() ? this._getAuthority().hostname : '';
  }

  // $FlowFixMe[unsafe-getters-setters]
  get href(): string {
    return this.toString();
  }

  // $FlowFixMe[unsafe-getters-setters]
  get origin(): string {
    const host = this.host;
    return host !== '' ? `${this.protocol}//${host}` : '';
  }

  // $FlowFixMe[unsafe-getters-setters]
  get password(): string {
    if (!this._isHttp()) {
      return '';
    }
    const {userinfo} = this._getAuthority();
    const colonIndex = userinfo.indexOf(':');
    return colonIndex === -1 ? '' : userinfo.slice(colonIndex + 1);
  }

  // $FlowFixMe[unsafe-getters-setters]
  get pathname(): string {
    const pathMatch = this._url.match(/https?:\/\/[^/]+(\/[^?#]*)?/);
    return pathMatch ? pathMatch[1] || '/' : '/';
  }

  // $FlowFixMe[unsafe-getters-setters]
  get port(): string {
    return this._getAuthority().port;
  }

  // $FlowFixMe[unsafe-getters-setters]
  get protocol(): string {
    const protocolMatch = this._url.match(/^([a-zA-Z][a-zA-Z\d+\-.]*):/);
    return protocolMatch ? protocolMatch[1] + ':' : '';
  }

  // $FlowFixMe[unsafe-getters-setters]
  get search(): string {
    const searchMatch = this._url.match(/\?([^#]*)/);
    return searchMatch ? `?${searchMatch[1]}` : '';
  }

  // $FlowFixMe[unsafe-getters-setters]
  set search(value: string) {
    // Remove leading '?' if present
    const searchString = value.startsWith('?') ? value.slice(1) : value;

    // Update the internal URL
    const baseUrl = this._url.split('?')[0].split('#')[0];
    const hash = this.hash;

    if (searchString) {
      this._url = baseUrl + '?' + searchString + hash;
    } else {
      this._url = baseUrl + hash;
    }

    // Reset the searchParams instance so it gets recreated with new values
    this._searchParamsInstance = null;
  }

  // $FlowFixMe[unsafe-getters-setters]
  get searchParams(): URLSearchParams {
    if (this._searchParamsInstance == null) {
      this._searchParamsInstance = new URLSearchParams(this.search);
    }
    return this._searchParamsInstance;
  }

  toJSON(): string {
    return this.toString();
  }

  toString(): string {
    if (this._searchParamsInstance === null) {
      return this._url;
    }

    // Remove existing search params and hash from the URL
    const baseUrl = this._url.split('?')[0].split('#')[0];
    const hash = this.hash;

    // $FlowFixMe[incompatible-use]
    const instanceString = this._searchParamsInstance.toString();

    if (instanceString) {
      return baseUrl + '?' + instanceString + hash;
    } else {
      return baseUrl + hash;
    }
  }

  // $FlowFixMe[unsafe-getters-setters]
  get username(): string {
    return this._isHttp() ? this._getAuthority().userinfo.split(':')[0] : '';
  }
}

setWebInterfaceToStringTag(URL.prototype, 'URL');
