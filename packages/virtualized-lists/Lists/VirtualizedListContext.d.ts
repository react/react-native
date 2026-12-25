/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @format
 */

import type * as React from 'react';

/**
 * Resets the list context, so a list rendered inside it does not nest in a
 * list outside it. Intended for portal-like components.
 */
export function VirtualizedListContextResetter(props: {
  children: React.ReactNode;
}): React.ReactNode;
