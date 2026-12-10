/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow
 * @format
 */

import type {RNTesterModule} from '../../types/RNTesterTypes';

// $FlowFixMe[untyped-import]
import BlueskyFeedRepro from './BlueskyFeedRepro';
import * as React from 'react';

export default {
  title: 'BlueskyFeed',
  category: 'ListView',
  description: 'Bluesky home feed benchmark list (1,000 items, variable heights).',
  examples: [
    {
      title: 'BlueskyFeed',
      scrollable: false,
      render: (): React.Node => <BlueskyFeedRepro />,
    },
  ],
} as RNTesterModule;
