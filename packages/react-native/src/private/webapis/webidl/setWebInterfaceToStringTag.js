/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict
 * @format
 */

/** Defines the Web IDL interface prototype's @@toStringTag property. */
export default function setWebInterfaceToStringTag(
  prototype: interface {},
  name: string,
): void {
  Object.defineProperty(prototype, Symbol.toStringTag, {
    configurable: true,
    enumerable: false,
    value: name,
    writable: false,
  });
}
