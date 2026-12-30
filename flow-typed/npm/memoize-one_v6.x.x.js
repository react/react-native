/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow
 * @format
 */

declare module 'memoize-one' {
  declare export type EqualityFn = (
    newArgs: Array<unknown>,
    lastArgs: Array<unknown>,
  ) => boolean;

  declare export default function memoizeOne<
    ResultFn extends (...args: Array<any>) => unknown,
  >(
    fn: ResultFn,
    isEqual?: EqualityFn,
  ): ResultFn & {clear: () => void};
}
