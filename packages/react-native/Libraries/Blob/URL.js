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

function isValidPort(port: string): boolean {
  if (!/^\d+$/.test(port)) {
    return false;
  }
  const num = Number(port);
  return num >= 0 && num <= 65535;
}

function validateBaseUrl(url: string): boolean {
  const parsed = parseUrlComponents(url);
  if (parsed == null) {
    return false;
  }
  if (
    parsed.protocol !== 'http:' &&
    parsed.protocol !== 'https:' &&
    parsed.protocol !== 'ftp:'
  ) {
    return false;
  }
  return parsed.hostname.length > 0 && parsed.validPort;
}

type ParsedUrl = Readonly<{
  protocol: string,
  hasAuthority: boolean,
  username: string,
  password: string,
  hostname: string,
  port: string,
  validPort: boolean,
  pathname: string,
  search: string,
  hash: string,
}>;

function parseUrlComponents(rawUrl: string): ?ParsedUrl {
  const schemeMatch = rawUrl.match(/^([a-zA-Z][a-zA-Z\d+.-]*):/);
  if (!schemeMatch) {
    return null;
  }
  const protocol = schemeMatch[1].toLowerCase() + ':';
  let rest = rawUrl.slice(schemeMatch[0].length);

  let hash = '';
  const hashIndex = rest.indexOf('#');
  if (hashIndex !== -1) {
    hash = rest.slice(hashIndex);
    rest = rest.slice(0, hashIndex);
  }

  let search = '';
  const searchIndex = rest.indexOf('?');
  if (searchIndex !== -1) {
    search = rest.slice(searchIndex);
    rest = rest.slice(0, searchIndex);
  }

  const hasAuthority = rest.startsWith('//');
  let username = '';
  let password = '';
  let hostname = '';
  let port = '';
  let validPort = true;
  let pathname = rest;

  if (hasAuthority) {
    const afterSlashes = rest.slice(2);
    const slashIdx = afterSlashes.search(/[/\\]/);
    const authority =
      slashIdx === -1 ? afterSlashes : afterSlashes.slice(0, slashIdx);
    pathname = slashIdx === -1 ? '/' : afterSlashes.slice(slashIdx);

    const atIdx = authority.lastIndexOf('@');
    let hostPort = authority;
    if (atIdx !== -1) {
      const userinfo = authority.slice(0, atIdx);
      hostPort = authority.slice(atIdx + 1);
      const colonIdx = userinfo.indexOf(':');
      if (colonIdx !== -1) {
        username = userinfo.slice(0, colonIdx);
        password = userinfo.slice(colonIdx + 1);
      } else {
        username = userinfo;
      }
    }

    if (hostPort.startsWith('[')) {
      const closeBracket = hostPort.indexOf(']');
      if (closeBracket === -1) {
        return null;
      }
      hostname = hostPort.slice(0, closeBracket + 1).toLowerCase();
      const afterBracket = hostPort.slice(closeBracket + 1);
      if (afterBracket.startsWith(':')) {
        port = afterBracket.slice(1);
        validPort = port === '' || isValidPort(port);
      } else if (afterBracket.length > 0) {
        return null;
      }
    } else {
      const portColonIdx = hostPort.lastIndexOf(':');
      if (portColonIdx !== -1) {
        hostname = hostPort.slice(0, portColonIdx).toLowerCase();
        port = hostPort.slice(portColonIdx + 1);
        validPort = port === '' || isValidPort(port);
      } else {
        hostname = hostPort.toLowerCase();
      }
    }
  }

  return {
    protocol,
    hasAuthority,
    username,
    password,
    hostname,
    port,
    validPort,
    pathname,
    search,
    hash,
  };
}

function removeDotSegments(pathname: string): string {
  const isTrailingSlash = pathname.endsWith('/');
  const segments = pathname.split('/');
  const output: Array<string> = [];
  for (const seg of segments) {
    if (seg === '' || seg === '.') {
      continue;
    }
    if (seg === '..') {
      output.pop();
    } else {
      output.push(seg);
    }
  }
  const joined = '/' + output.join('/');
  return isTrailingSlash && !joined.endsWith('/') ? joined + '/' : joined;
}

function isSpecialScheme(protocol: string): boolean {
  return (
    protocol === 'http:' ||
    protocol === 'https:' ||
    protocol === 'ws:' ||
    protocol === 'wss:'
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
    if (base == null || base === '' || /^[a-zA-Z][a-zA-Z\d+.-]*:/.test(url)) {
      this._url = url;
      const parsed = parseUrlComponents(this._url);
      if (parsed != null && parsed.hasAuthority) {
        const afterProtocol = this._url.slice(parsed.protocol.length + 2);
        const firstSep = afterProtocol.search(/[/\\?#]/);
        if (firstSep === -1) {
          this._url += '/';
        } else if (
          afterProtocol[firstSep] === '?' ||
          afterProtocol[firstSep] === '#'
        ) {
          const insertPos = parsed.protocol.length + 2 + firstSep;
          this._url =
            this._url.slice(0, insertPos) + '/' + this._url.slice(insertPos);
        }
      }
      return;
    }

    const baseStr = typeof base === 'string' ? base : base.toString();
    const parsedBase = parseUrlComponents(baseStr);
    if (!validateBaseUrl(baseStr) || parsedBase == null) {
      throw new TypeError(`Invalid base URL: ${baseStr}`);
    }

    if (url.startsWith('//')) {
      this._url = `${parsedBase.protocol}${url}`;
      return;
    }

    const baseOrigin =
      parsedBase.protocol +
      '//' +
      (parsedBase.username
        ? parsedBase.username +
          (parsedBase.password ? ':' + parsedBase.password : '') +
          '@'
        : '') +
      parsedBase.hostname +
      (parsedBase.port ? ':' + parsedBase.port : '');

    if (url.startsWith('#')) {
      this._url = `${baseOrigin}${parsedBase.pathname || '/'}${parsedBase.search}${url}`;
      return;
    }
    if (url.startsWith('?')) {
      this._url = `${baseOrigin}${parsedBase.pathname || '/'}${url}`;
      return;
    }

    let relHash = '';
    let relRest = url;
    const hashIdx = relRest.indexOf('#');
    if (hashIdx !== -1) {
      relHash = relRest.slice(hashIdx);
      relRest = relRest.slice(0, hashIdx);
    }
    let relSearch = '';
    const searchIdx = relRest.indexOf('?');
    if (searchIdx !== -1) {
      relSearch = relRest.slice(searchIdx);
      relRest = relRest.slice(0, searchIdx);
    }

    let resolvedPath: string;
    if (relRest.startsWith('/')) {
      resolvedPath = removeDotSegments(relRest);
    } else if (relRest === '') {
      resolvedPath = parsedBase.pathname || '/';
    } else {
      const basePath = parsedBase.pathname || '/';
      const baseDir = basePath.slice(0, basePath.lastIndexOf('/') + 1) || '/';
      resolvedPath = removeDotSegments(baseDir + relRest);
    }
    this._url = `${baseOrigin}${resolvedPath}${relSearch}${relHash}`;
  }

  _parsed(): ?ParsedUrl {
    return parseUrlComponents(this._url);
  }

  // $FlowFixMe[unsafe-getters-setters]
  get hash(): string {
    const hashIdx = this._url.indexOf('#');
    return hashIdx === -1 ? '' : this._url.slice(hashIdx);
  }

  // $FlowFixMe[unsafe-getters-setters]
  get host(): string {
    const parsed = this._parsed();
    if (parsed == null || !isSpecialScheme(parsed.protocol)) {
      return '';
    }
    return parsed.hostname + (parsed.port ? `:${parsed.port}` : '');
  }

  // $FlowFixMe[unsafe-getters-setters]
  get hostname(): string {
    const parsed = this._parsed();
    if (parsed == null || !isSpecialScheme(parsed.protocol)) {
      return '';
    }
    return parsed.hostname;
  }

  // $FlowFixMe[unsafe-getters-setters]
  get href(): string {
    return this.toString();
  }

  // $FlowFixMe[unsafe-getters-setters]
  get origin(): string {
    const parsed = this._parsed();
    if (parsed == null || !isSpecialScheme(parsed.protocol)) {
      return '';
    }
    return `${parsed.protocol}//${parsed.hostname}${parsed.port ? `:${parsed.port}` : ''}`;
  }

  // $FlowFixMe[unsafe-getters-setters]
  get password(): string {
    const parsed = this._parsed();
    if (parsed == null || !isSpecialScheme(parsed.protocol)) {
      return '';
    }
    return parsed.password;
  }

  // $FlowFixMe[unsafe-getters-setters]
  get pathname(): string {
    const parsed = this._parsed();
    if (parsed == null || !isSpecialScheme(parsed.protocol)) {
      return '/';
    }
    return parsed.pathname || '/';
  }

  // $FlowFixMe[unsafe-getters-setters]
  get port(): string {
    const parsed = this._parsed();
    if (parsed == null || !isSpecialScheme(parsed.protocol)) {
      return '';
    }
    return parsed.port;
  }

  // $FlowFixMe[unsafe-getters-setters]
  get protocol(): string {
    const parsed = this._parsed();
    return parsed != null ? parsed.protocol : '';
  }

  // $FlowFixMe[unsafe-getters-setters]
  get search(): string {
    const hashIdx = this._url.indexOf('#');
    const beforeHash = hashIdx === -1 ? this._url : this._url.slice(0, hashIdx);
    const searchIdx = beforeHash.indexOf('?');
    return searchIdx === -1 ? '' : beforeHash.slice(searchIdx);
  }

  // $FlowFixMe[unsafe-getters-setters]
  set search(value: string) {
    // Remove leading '?' if present
    const searchString = value.startsWith('?') ? value.slice(1) : value;

    // Update the internal URL
    const hash = this.hash;
    const hashIdx = this._url.indexOf('#');
    const beforeHash = hashIdx === -1 ? this._url : this._url.slice(0, hashIdx);
    const searchIdx = beforeHash.indexOf('?');
    const baseUrl =
      searchIdx === -1 ? beforeHash : beforeHash.slice(0, searchIdx);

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
    const hash = this.hash;
    const hashIdx = this._url.indexOf('#');
    const beforeHash = hashIdx === -1 ? this._url : this._url.slice(0, hashIdx);
    const searchIdx = beforeHash.indexOf('?');
    const baseUrl =
      searchIdx === -1 ? beforeHash : beforeHash.slice(0, searchIdx);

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
    const parsed = this._parsed();
    if (parsed == null || !isSpecialScheme(parsed.protocol)) {
      return '';
    }
    return parsed.username;
  }
}

setWebInterfaceToStringTag(URL.prototype, 'URL');
