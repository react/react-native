/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @format
 */

import type {ViewConfig} from '../../../../../../Libraries/Renderer/shims/ReactNativeTypes';

// Tag names recorded by `NativeComponentRegistry.get` for the view configs it
// creates, keyed by the view config object each instance holds
const tagNames: WeakMap<ViewConfig, string> = new WeakMap();

export function setViewConfigTagName(
  viewConfig: ViewConfig,
  tagName: string,
): void {
  tagNames.set(viewConfig, tagName);
}

// The document element has no view config
export function getViewConfigTagName(viewConfig: ?ViewConfig): ?string {
  return viewConfig != null ? tagNames.get(viewConfig) : null;
}
