/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict
 * @format
 */

/**
 * This module implements the `DOMException` interface from WebIDL.
 * See https://webidl.spec.whatwg.org/#idl-DOMException.
 */

import {setPlatformObject} from '../webidl/PlatformObjects';
import setWebInterfaceToStringTag from '../webidl/setWebInterfaceToStringTag';

const ERROR_NAME_TO_ERROR_CODE_MAP: {[key: string]: number} = {
  IndexSizeError: 1,
  HierarchyRequestError: 3,
  WrongDocumentError: 4,
  InvalidCharacterError: 5,
  NoModificationAllowedError: 7,
  NotFoundError: 8,
  NotSupportedError: 9,
  InUseAttributeError: 10,
  InvalidStateError: 11,
  SyntaxError: 12,
  InvalidModificationError: 13,
  NamespaceError: 14,
  InvalidAccessError: 15,
  TypeMismatchError: 17,
  SecurityError: 18,
  NetworkError: 19,
  AbortError: 20,
  URLMismatchError: 21,
  QuotaExceededError: 22,
  TimeoutError: 23,
  InvalidNodeTypeError: 24,
  DataCloneError: 25,
};

const ERROR_CODES: {[key: string]: number} = {
  INDEX_SIZE_ERR: 1,
  DOMSTRING_SIZE_ERR: 2,
  HIERARCHY_REQUEST_ERR: 3,
  WRONG_DOCUMENT_ERR: 4,
  INVALID_CHARACTER_ERR: 5,
  NO_DATA_ALLOWED_ERR: 6,
  NO_MODIFICATION_ALLOWED_ERR: 7,
  NOT_FOUND_ERR: 8,
  NOT_SUPPORTED_ERR: 9,
  INUSE_ATTRIBUTE_ERR: 10,
  INVALID_STATE_ERR: 11,
  SYNTAX_ERR: 12,
  INVALID_MODIFICATION_ERR: 13,
  NAMESPACE_ERR: 14,
  INVALID_ACCESS_ERR: 15,
  VALIDATION_ERR: 16,
  TYPE_MISMATCH_ERR: 17,
  SECURITY_ERR: 18,
  NETWORK_ERR: 19,
  ABORT_ERR: 20,
  URL_MISMATCH_ERR: 21,
  QUOTA_EXCEEDED_ERR: 22,
  TIMEOUT_ERR: 23,
  INVALID_NODE_TYPE_ERR: 24,
  DATA_CLONE_ERR: 25,
};

/* eslint-disable @react-native/monorepo/require-extends-error */
// $FlowExpectedError[incompatible-variance] name is writable in Error but not in DOMException, but this is how it works on Web.
export default class DOMException extends Error {
  static readonly INDEX_SIZE_ERR: 1;
  static readonly DOMSTRING_SIZE_ERR: 2;
  static readonly HIERARCHY_REQUEST_ERR: 3;
  static readonly WRONG_DOCUMENT_ERR: 4;
  static readonly INVALID_CHARACTER_ERR: 5;
  static readonly NO_DATA_ALLOWED_ERR: 6;
  static readonly NO_MODIFICATION_ALLOWED_ERR: 7;
  static readonly NOT_FOUND_ERR: 8;
  static readonly NOT_SUPPORTED_ERR: 9;
  static readonly INUSE_ATTRIBUTE_ERR: 10;
  static readonly INVALID_STATE_ERR: 11;
  static readonly SYNTAX_ERR: 12;
  static readonly INVALID_MODIFICATION_ERR: 13;
  static readonly NAMESPACE_ERR: 14;
  static readonly INVALID_ACCESS_ERR: 15;
  static readonly VALIDATION_ERR: 16;
  static readonly TYPE_MISMATCH_ERR: 17;
  static readonly SECURITY_ERR: 18;
  static readonly NETWORK_ERR: 19;
  static readonly ABORT_ERR: 20;
  static readonly URL_MISMATCH_ERR: 21;
  static readonly QUOTA_EXCEEDED_ERR: 22;
  static readonly TIMEOUT_ERR: 23;
  static readonly INVALID_NODE_TYPE_ERR: 24;
  static readonly DATA_CLONE_ERR: 25;

  // $FlowFixMe[uninitialized-property] See https://fburl.com/flow-strict-property-init
  readonly INDEX_SIZE_ERR: 1;
  // $FlowFixMe[uninitialized-property] See https://fburl.com/flow-strict-property-init
  readonly DOMSTRING_SIZE_ERR: 2;
  // $FlowFixMe[uninitialized-property] See https://fburl.com/flow-strict-property-init
  readonly HIERARCHY_REQUEST_ERR: 3;
  // $FlowFixMe[uninitialized-property] See https://fburl.com/flow-strict-property-init
  readonly WRONG_DOCUMENT_ERR: 4;
  // $FlowFixMe[uninitialized-property] See https://fburl.com/flow-strict-property-init
  readonly INVALID_CHARACTER_ERR: 5;
  // $FlowFixMe[uninitialized-property] See https://fburl.com/flow-strict-property-init
  readonly NO_DATA_ALLOWED_ERR: 6;
  // $FlowFixMe[uninitialized-property] See https://fburl.com/flow-strict-property-init
  readonly NO_MODIFICATION_ALLOWED_ERR: 7;
  // $FlowFixMe[uninitialized-property] See https://fburl.com/flow-strict-property-init
  readonly NOT_FOUND_ERR: 8;
  // $FlowFixMe[uninitialized-property] See https://fburl.com/flow-strict-property-init
  readonly NOT_SUPPORTED_ERR: 9;
  // $FlowFixMe[uninitialized-property] See https://fburl.com/flow-strict-property-init
  readonly INUSE_ATTRIBUTE_ERR: 10;
  // $FlowFixMe[uninitialized-property] See https://fburl.com/flow-strict-property-init
  readonly INVALID_STATE_ERR: 11;
  // $FlowFixMe[uninitialized-property] See https://fburl.com/flow-strict-property-init
  readonly SYNTAX_ERR: 12;
  // $FlowFixMe[uninitialized-property] See https://fburl.com/flow-strict-property-init
  readonly INVALID_MODIFICATION_ERR: 13;
  // $FlowFixMe[uninitialized-property] See https://fburl.com/flow-strict-property-init
  readonly NAMESPACE_ERR: 14;
  // $FlowFixMe[uninitialized-property] See https://fburl.com/flow-strict-property-init
  readonly INVALID_ACCESS_ERR: 15;
  // $FlowFixMe[uninitialized-property] See https://fburl.com/flow-strict-property-init
  readonly VALIDATION_ERR: 16;
  // $FlowFixMe[uninitialized-property] See https://fburl.com/flow-strict-property-init
  readonly TYPE_MISMATCH_ERR: 17;
  // $FlowFixMe[uninitialized-property] See https://fburl.com/flow-strict-property-init
  readonly SECURITY_ERR: 18;
  // $FlowFixMe[uninitialized-property] See https://fburl.com/flow-strict-property-init
  readonly NETWORK_ERR: 19;
  // $FlowFixMe[uninitialized-property] See https://fburl.com/flow-strict-property-init
  readonly ABORT_ERR: 20;
  // $FlowFixMe[uninitialized-property] See https://fburl.com/flow-strict-property-init
  readonly URL_MISMATCH_ERR: 21;
  // $FlowFixMe[uninitialized-property] See https://fburl.com/flow-strict-property-init
  readonly QUOTA_EXCEEDED_ERR: 22;
  // $FlowFixMe[uninitialized-property] See https://fburl.com/flow-strict-property-init
  readonly TIMEOUT_ERR: 23;
  // $FlowFixMe[uninitialized-property] See https://fburl.com/flow-strict-property-init
  readonly INVALID_NODE_TYPE_ERR: 24;
  // $FlowFixMe[uninitialized-property] See https://fburl.com/flow-strict-property-init
  readonly DATA_CLONE_ERR: 25;

  #name: string;
  #code: number;

  constructor(message?: string, name?: string) {
    super(message);

    if (typeof name === 'undefined') {
      this.#name = 'Error';
      this.#code = 0;
    } else {
      this.#name = String(name);
      this.#code = Object.hasOwn(ERROR_NAME_TO_ERROR_CODE_MAP, this.name)
        ? ERROR_NAME_TO_ERROR_CODE_MAP[this.name]
        : 0;
    }
  }

  // $FlowFixMe[unsafe-getters-setters]
  get name(): string {
    return this.#name;
  }

  // $FlowFixMe[unsafe-getters-setters]
  get code(): number {
    return this.#code;
  }
}

for (const code in ERROR_CODES) {
  Object.defineProperty(DOMException, code, {
    enumerable: true,
    value: ERROR_CODES[code],
  });

  Object.defineProperty(DOMException.prototype, code, {
    enumerable: true,
    value: ERROR_CODES[code],
  });
}

setPlatformObject(DOMException, {
  clone: exception => new DOMException(exception.message, exception.name),
});

setWebInterfaceToStringTag(DOMException.prototype, 'DOMException');
