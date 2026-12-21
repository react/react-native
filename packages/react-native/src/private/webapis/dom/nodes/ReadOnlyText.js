/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @format
 */

import type {InstanceHandle} from './internals/NodeInternals';
import type ReactNativeDocument from './ReactNativeDocument';

import * as ReactNativeFeatureFlags from '../../../featureflags/ReactNativeFeatureFlags';
import setWebInterfaceToStringTag from '../../webidl/setWebInterfaceToStringTag';
import withIllegalConstructor, {
  getInternalConstructor,
} from '../../webidl/withIllegalConstructor';
import ReadOnlyCharacterData from './ReadOnlyCharacterData';
import ReadOnlyNode from './ReadOnlyNode';

const ReadOnlyCharacterDataBase: typeof ReadOnlyCharacterData =
  getInternalConstructor(ReadOnlyCharacterData);

class ReadOnlyText extends ReadOnlyCharacterDataBase {
  /**
   * @override
   */
  // $FlowFixMe[unsafe-getters-setters]
  get nodeName(): string {
    return '#text';
  }

  /**
   * @override
   */
  // $FlowFixMe[unsafe-getters-setters]
  get nodeType(): number {
    return ReadOnlyNode.TEXT_NODE;
  }
}

export function createReadOnlyText(
  instanceHandle: InstanceHandle,
  ownerDocument: ReactNativeDocument | null,
): ReadOnlyText {
  return new ReadOnlyText(instanceHandle, ownerDocument);
}

export default withIllegalConstructor(
  ReadOnlyText,
  'Text',
  'Nodes cannot be imperatively created in React Native',
) as typeof ReadOnlyText;

// The public imperative EventTarget API (`addEventListener`,
// `removeEventListener`, `dispatchEvent`) is gated behind
// `enableImperativeEvents` until it is finalized. Native/internal event
// dispatch does not rely on these public methods.
if (!ReactNativeFeatureFlags.enableImperativeEvents()) {
  for (const method of [
    'addEventListener',
    'removeEventListener',
    'dispatchEvent',
  ]) {
    Object.defineProperty(ReadOnlyText.prototype, method, {
      value: undefined,
      writable: true,
      enumerable: true,
      configurable: true,
    });
  }
}

setWebInterfaceToStringTag(ReadOnlyText.prototype, 'Text');
