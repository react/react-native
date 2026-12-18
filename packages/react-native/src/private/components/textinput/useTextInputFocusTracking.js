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
 * If a node is focused when the component unmounts, it is blurred. While an
 * `<Activity>` hides the component, its nodes are blurred and not treated as
 * text inputs; when it is shown again, they are treated as text inputs again,
 * without being focused, unless their native view was replaced while hidden.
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
  const {setIsFocused} = useInternalTextInputFocusTracking();
  return useMemo(() => ({setIsFocused}), [setIsFocused]);
}

export type InternalTextInputFocusTracking = Readonly<{
  ...TextInputFocusTracking,
  /**
   * Call with the host instance of the native text input as soon as it is
   * attached (from the non-null branch of its ref callback), so it counts as a
   * text input before its first focus or blur event. When the native view is
   * replaced (for example, when `multiline` changes on iOS), the previous one
   * is blurred, if focused, and unregistered.
   */
  trackAttachedInput: (node: HostInstance) => void,
}>;

/**
 * Blurs `node` if it is focused, and unregisters it as a text input.
 */
function releaseInput(node: HostInstance): void {
  // No-op unless `node` is focused.
  TextInputState.blurTextInput(node);
  TextInputState.unregisterInput(node);
}

/**
 * The implementation of `useTextInputFocusTracking`, which also lets the
 * built-in `TextInput` track the host instance it renders from the moment it
 * is attached. Not exported from `react-native/unstable-internals-do-not-use`.
 */
export function useInternalTextInputFocusTracking(): InternalTextInputFocusTracking {
  // The nodes passed to `setIsFocused` or `trackAttachedInput`, so they can be
  // released when the component unmounts or is hidden by `<Activity>`, and
  // registered again when it is shown.
  const knownInputsRef = useRef<Set<HostInstance>>(new Set());
  // The last node passed to `trackAttachedInput`.
  const attachedInputRef = useRef<HostInstance | null>(null);

  useLayoutEffect(() => {
    const knownInputs = knownInputsRef.current;
    // When `<Activity>` shows the component again, this restores the
    // registration (not the focus) of the nodes it already knows, without
    // waiting for another native focus or blur event. On mount, any node here
    // came from `trackAttachedInput` and is already registered.
    for (const node of knownInputs) {
      if (node.isConnected) {
        TextInputState.registerInput(node);
      } else {
        // The native view was replaced while hidden, so `node` is no longer
        // in the tree and must not be treated as a text input again.
        knownInputs.delete(node);
        if (attachedInputRef.current === node) {
          attachedInputRef.current = null;
        }
      }
    }
    return () => {
      for (const node of knownInputs) {
        releaseInput(node);
      }
      // Keep the nodes, so they can be registered again if `<Activity>` shows
      // the component again.
    };
  }, []);

  return useMemo(() => {
    function track(node: HostInstance): void {
      knownInputsRef.current.add(node);
      TextInputState.registerInput(node);
    }

    return {
      trackAttachedInput(node: HostInstance): void {
        const previous = attachedInputRef.current;
        // A new ref callback for the same native view (which can happen on any
        // update) must not blur it, or typing could lose focus.
        if (previous != null && previous !== node) {
          releaseInput(previous);
          knownInputsRef.current.delete(previous);
        }
        attachedInputRef.current = node;
        track(node);
      },
      setIsFocused(node: HostInstance | null, isFocused: boolean): void {
        if (node == null) {
          return;
        }

        track(node);

        if (isFocused) {
          TextInputState.focusInput(node);
        } else {
          TextInputState.blurInput(node);
        }
      },
    };
  }, []);
}
