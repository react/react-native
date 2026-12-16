/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @format
 */

import type {HostInstance} from '../../types/HostInstance';

import TextInputState from '../../../../Libraries/Components/TextInput/TextInputState';
import {useLayoutEffect, useMemo, useRef} from 'react';

export type TextInputFocusTracking = Readonly<{
  /**
   * Call with `true` when the native text input reports that it gained focus,
   * and with `false` when it reports that it lost focus. `node` is the host
   * instance of the native text input.
   */
  setIsFocused: (node: HostInstance | null, isFocused: boolean) => void,
}>;

/**
 * Makes a custom native text input take part in React Native's text input
 * focus handling, the same way the built-in `TextInput` does.
 *
 * Call `setIsFocused(node, true)` from the native component's focus event and
 * `setIsFocused(node, false)` from its blur event. From the first call until
 * the component that calls this hook unmounts, React Native treats `node` as a
 * text input:
 *
 * - `Keyboard.dismiss()` blurs it when it is focused.
 * - `ScrollView` handles it for `keyboardShouldPersistTaps` and
 *   `keyboardDismissMode`.
 * - `focus()` and `blur()` on `node` update the focus state.
 *
 * If a node is focused when the component unmounts, it is blurred.
 *
 * React Native sends the `focus` and `blur` view commands to the native
 * component, so it must implement both.
 *
 * Exported as `unstable_useTextInputFocusTracking` from
 * `react-native/unstable-internals-do-not-use`.
 *
 * Usage:
 * ```
 * import {unstable_useTextInputFocusTracking} from 'react-native/unstable-internals-do-not-use';
 *
 * function MyTextInput(props) {
 *   const nativeRef = useRef(null);
 *   const {setIsFocused} = unstable_useTextInputFocusTracking();
 *
 *   return (
 *     <MyTextInputNativeComponent
 *       ref={nativeRef}
 *       onFocus={event => {
 *         setIsFocused(nativeRef.current, true);
 *         props.onFocus?.(event);
 *       }}
 *       onBlur={event => {
 *         setIsFocused(nativeRef.current, false);
 *         props.onBlur?.(event);
 *       }}
 *     />
 *   );
 * }
 * ```
 */
export default function useTextInputFocusTracking(): TextInputFocusTracking {
  // The nodes passed to `setIsFocused`, so they can be cleaned up on unmount.
  const trackedNodesRef = useRef<Set<HostInstance>>(new Set());

  useLayoutEffect(() => {
    const trackedNodes = trackedNodesRef.current;
    return () => {
      for (const node of trackedNodes) {
        if (TextInputState.currentlyFocusedInput() === node) {
          TextInputState.blurTextInput(node);
        }
        TextInputState.unregisterInput(node);
      }
      trackedNodes.clear();
    };
  }, []);

  return useMemo(
    () => ({
      setIsFocused: (node: HostInstance | null, isFocused: boolean) => {
        if (node == null) {
          return;
        }

        trackedNodesRef.current.add(node);
        TextInputState.registerInput(node);

        if (isFocused) {
          TextInputState.focusInput(node);
        } else {
          TextInputState.blurInput(node);
        }
      },
    }),
    [],
  );
}
