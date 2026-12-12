/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict
 * @format
 */

export type ExtendedError = Error &
  interface {
    jsEngine?: string,
    preventSymbolication?: boolean,
    componentStack?: ?string,
    isComponentError?: boolean,
    type?: string,
    // Keyed by ExceptionsManager.decoratedExtraDataKey.
    RN$ErrorExtraDataKey?: {[key: string]: unknown},

    // Included for native errors
    cause?: {
      name: string,
      message: string,
      stackElements?: ReadonlyArray<Object>,
      stackSymbols?: ReadonlyArray<Object>,
      stackReturnAddresses?: ReadonlyArray<Object>,
    },
  };
