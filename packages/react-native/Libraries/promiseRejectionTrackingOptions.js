/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict
 * @format
 */

import typeof {enable} from 'promise/setimmediate/rejection-tracking';

import {
  reportUnhandledRejection,
  warnRejectionHandled,
} from '../src/private/errorreporting/LegacyPromiseRejectionDiagnostics';

const rejectionTrackingOptions: NonNullable<Parameters<enable>[0]> = {
  allRejections: true,
  onHandled: warnRejectionHandled,
  onUnhandled: reportUnhandledRejection,
};

export default rejectionTrackingOptions;
