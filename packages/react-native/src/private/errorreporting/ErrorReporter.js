/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict
 * @format
 */

import type {ExtendedError} from '../../../Libraries/Core/ExtendedError';
import type {ExceptionData} from '../../../Libraries/Core/NativeExceptionsManager';

import {getExceptionData} from './ExceptionData';

// Forward a payload that the caller already prepared for display or handoff.
export function reportExceptionData(data: ExceptionData): void {
  const NativeExceptionsManager =
    require('../../../Libraries/Core/NativeExceptionsManager').default;
  NativeExceptionsManager?.reportException(data);
}

export default function reportNativeError(
  error: ExtendedError,
  isFatal: boolean,
): void {
  reportExceptionData(getExceptionData(error, isFatal));
}
