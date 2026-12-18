/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict
 * @format
 */

import * as React from 'react';

/**
 * Identifies the `Modal` a component renders in, or `undefined` outside any
 * `Modal`. Only its identity is meaningful.
 */
export opaque type ModalLayer = number | void;

/**
 * Carries the enclosing `Modal`'s layer. Only `Modal` provides it, with an
 * identity that stays constant while that `Modal` is mounted.
 */
export const ModalLayerContext: React.Context<number | void> =
  React.createContext<number | void>(undefined);

if (__DEV__) {
  ModalLayerContext.displayName = 'ModalLayerContext';
}

/**
 * Returns the layer of the nearest enclosing `Modal`, or `undefined` outside
 * any `Modal`. Two components receive the same value when the same `Modal` (or
 * none) encloses each, and reading it never causes a re-render because a
 * `Modal`'s layer does not change while it is mounted.
 *
 * Not a public API. `@react-native/virtualized-lists` imports it by this
 * module's path so a list inside a `Modal` ignores a parent list behind it
 * without `Modal` rendering anything from that package.
 */
export function useModalLayer(): ModalLayer {
  return React.useContext(ModalLayerContext);
}
