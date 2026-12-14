/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @format
 */

import type {TextInputPasteEvent} from './TextInput.flow';

let didWarnAboutPastePreventDefault = false;

export default function warnThatPreventDefaultCannotCancelPaste(
  event: TextInputPasteEvent,
): void {
  const preventDefault = event.preventDefault;
  // $FlowFixMe[cannot-write] Wrap the method to add a warning.
  event.preventDefault = () => {
    if (!didWarnAboutPastePreventDefault) {
      didWarnAboutPastePreventDefault = true;
      console.warn(
        'TextInput: calling preventDefault() in onPaste does not cancel the ' +
          'paste on iOS and Android, because the event is delivered ' +
          'asynchronously. The pasted text is still inserted.',
      );
    }
    preventDefault.call(event);
  };
}

export function resetPreventDefaultWarningForTesting(): void {
  didWarnAboutPastePreventDefault = false;
}
