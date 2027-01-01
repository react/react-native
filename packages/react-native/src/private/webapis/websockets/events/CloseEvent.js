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
 * This module implements the `CloseEvent` interface from `WebSocket`.
 * See https://websockets.spec.whatwg.org/#the-closeevent-interface.
 */

import type {EventInit} from '../../dom/events/Event';

import Event from '../../dom/events/Event';
import setWebInterfaceToStringTag from '../../webidl/setWebInterfaceToStringTag';

export interface CloseEventInit extends EventInit {
  readonly wasClean?: boolean;
  readonly code?: number;
  readonly reason?: string;
}

export default class CloseEvent extends Event {
  _wasClean: boolean;
  _code: number;
  _reason: string;

  constructor(type: string, options?: ?CloseEventInit) {
    super(type, options);

    this._wasClean = Boolean(options?.wasClean);
    this._code = Number(options?.code) || 0;
    this._reason = options?.reason != null ? String(options.reason) : '';
  }

  // $FlowFixMe[unsafe-getters-setters]
  get wasClean(): boolean {
    return this._wasClean;
  }

  // $FlowFixMe[unsafe-getters-setters]
  get code(): number {
    return this._code;
  }

  // $FlowFixMe[unsafe-getters-setters]
  get reason(): string {
    return this._reason;
  }
}

setWebInterfaceToStringTag(CloseEvent.prototype, 'CloseEvent');
