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
import {useLayoutEffect, useMemo} from 'react';

export type TextInputFocusTracking = Readonly<{
  /**
   * Call when the native text input reports that it gained focus.
   */
  onFocus: () => void,
  /**
   * Call when the native text input reports that it lost focus.
   */
  onBlur: () => void,
}>;

/**
 * Makes a custom native text input take part in React Native's text input
 * focus handling, the same way the built-in `TextInput` does.
 *
 * While the component is mounted, React Native treats the host component
 * held by `ref` as a text input:
 *
 * - `Keyboard.dismiss()` blurs it when it is focused.
 * - `ScrollView` handles it for `keyboardShouldPersistTaps` and
 *   `keyboardDismissMode`.
 * - `focus()` and `blur()` on its host instance update the focus state.
 *
 * Call `onFocus` and `onBlur` from the native component's focus and blur
 * events. If the input is focused when the component unmounts, it is blurred.
 *
 * React Native sends the `focus` and `blur` view commands to the native
 * component, so it must implement both.
 *
 * `ref` must point to the same host component for as long as the component
 * that calls this hook is mounted.
 *
 * This API is unstable. Its shape may change, for example to track focus per
 * root view or window.
 *
 * Usage:
 * ```
 * function MyTextInput(props) {
 *   const nativeRef = useRef(null);
 *   const focusTracking = unstable_useTextInputFocusTracking(nativeRef);
 *
 *   return (
 *     <MyTextInputNativeComponent
 *       ref={nativeRef}
 *       onFocus={event => {
 *         focusTracking.onFocus();
 *         props.onFocus?.(event);
 *       }}
 *       onBlur={event => {
 *         focusTracking.onBlur();
 *         props.onBlur?.(event);
 *       }}
 *     />
 *   );
 * }
 * ```
 */
export default function useTextInputFocusTracking(
  ref: Readonly<{current: HostInstance | null, ...}>,
): TextInputFocusTracking {
  useLayoutEffect(() => {
    const instance = ref.current;
    if (instance == null) {
      return;
    }

    TextInputState.registerInput(instance);

    return () => {
      if (TextInputState.currentlyFocusedInput() === instance) {
        TextInputState.blurTextInput(instance);
      }
      TextInputState.unregisterInput(instance);
    };
  }, [ref]);

  return useMemo(
    () => ({
      onFocus: () => {
        TextInputState.focusInput(ref.current);
      },
      onBlur: () => {
        TextInputState.blurInput(ref.current);
      },
    }),
    [ref],
  );
}
