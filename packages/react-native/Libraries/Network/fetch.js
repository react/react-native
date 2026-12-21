/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict
 * @format
 */

'use strict';

import setWebInterfaceToStringTag from '../../src/private/webapis/webidl/setWebInterfaceToStringTag';

// This also installs the Fetch API globals if the runtime lacks fetch.
const {
  Headers: PolyfillHeaders,
  Request: PolyfillRequest,
  Response: PolyfillResponse,
} = require('whatwg-fetch');

// Brand the polyfills without changing any host-provided constructors.
setWebInterfaceToStringTag(PolyfillHeaders.prototype, 'Headers');
setWebInterfaceToStringTag(PolyfillRequest.prototype, 'Request');
setWebInterfaceToStringTag(PolyfillResponse.prototype, 'Response');

export const fetch = global.fetch;
export const Headers = global.Headers;
export const Request = global.Request;
export const Response = global.Response;
