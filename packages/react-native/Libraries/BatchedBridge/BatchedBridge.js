/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict
 * @format
 * @deprecated
 */

'use strict';

import typeof MessageQueueT from './MessageQueue';

const MessageQueue: MessageQueueT = require('./MessageQueue').default;

const BatchedBridge: MessageQueue = new MessageQueue();

export default BatchedBridge;
