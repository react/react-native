/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @format
 */

import '@react-native/fantom/src/setUpDefaultReactNativeEnvironment';

import type {HostInstance} from 'react-native';
import type {TextInputFocusTracking} from 'react-native/unstable-internals-do-not-use';

import * as Fantom from '@react-native/fantom';
import nullthrows from 'nullthrows';
import * as React from 'react';
import {createRef, useImperativeHandle, useRef} from 'react';
import {Keyboard, View} from 'react-native';
import TextInputState from 'react-native/Libraries/Components/TextInput/TextInputState';
import {unstable_useTextInputFocusTracking} from 'react-native/unstable-internals-do-not-use';

type Handle = Readonly<{
  setIsFocused: TextInputFocusTracking['setIsFocused'],
  instance: () => ?HostInstance,
}>;

function CustomTextInput({
  handleRef,
}: {
  handleRef: React.RefSetter<Handle>,
}): React.Node {
  const nativeRef = useRef<HostInstance | null>(null);
  const {setIsFocused} = unstable_useTextInputFocusTracking();

  useImperativeHandle(
    handleRef,
    () => ({
      setIsFocused,
      instance: () => nativeRef.current,
    }),
    [setIsFocused],
  );

  return <View collapsable={false} nativeID="custom-input" ref={nativeRef} />;
}

function renderCustomTextInput(): {
  root: Fantom.Root,
  handle: Handle,
  instance: HostInstance,
} {
  const root = Fantom.createRoot();
  const handleRef = createRef<Handle>();

  Fantom.runTask(() => {
    root.render(<CustomTextInput handleRef={handleRef} />);
  });

  const handle = nullthrows(handleRef.current);
  const instance = nullthrows(handle.instance());

  root.takeMountingManagerLogs();

  return {root, handle, instance};
}

describe('unstable_useTextInputFocusTracking', () => {
  afterEach(() => {
    // Keep focus state from leaking between tests.
    const focusedInput = TextInputState.currentlyFocusedInput();
    if (focusedInput != null) {
      TextInputState.blurInput(focusedInput);
    }
  });

  it('registers the node as a text input from the first call until unmount', () => {
    const {root, handle, instance} = renderCustomTextInput();

    expect(TextInputState.isTextInput(instance)).toBe(false);

    handle.setIsFocused(instance, false);

    expect(TextInputState.isTextInput(instance)).toBe(true);

    Fantom.runTask(() => {
      root.render(<></>);
    });

    expect(TextInputState.isTextInput(instance)).toBe(false);
  });

  it('ignores a null node', () => {
    const {handle} = renderCustomTextInput();

    handle.setIsFocused(null, true);

    expect(TextInputState.currentlyFocusedInput()).toBe(null);
  });

  it('routes focus() on the node through the text input focus handling', () => {
    const {root, handle, instance} = renderCustomTextInput();

    handle.setIsFocused(instance, false);

    Fantom.runTask(() => {
      instance.focus();
    });

    expect(root.takeMountingManagerLogs()).toEqual([
      'Command {type: "View", nativeID: "custom-input", name: "focus"}',
    ]);
    expect(TextInputState.currentlyFocusedInput()).toBe(instance);
  });

  describe('setIsFocused(node, true)', () => {
    it('marks the input as focused', () => {
      const {handle, instance} = renderCustomTextInput();

      expect(TextInputState.currentlyFocusedInput()).toBe(null);

      handle.setIsFocused(instance, true);

      expect(TextInputState.currentlyFocusedInput()).toBe(instance);
    });

    it('makes Keyboard.dismiss() blur the input', () => {
      const {root, handle, instance} = renderCustomTextInput();

      handle.setIsFocused(instance, true);

      Fantom.runTask(() => {
        Keyboard.dismiss();
      });

      expect(root.takeMountingManagerLogs()).toEqual([
        'Command {type: "View", nativeID: "custom-input", name: "blur"}',
      ]);
      expect(TextInputState.currentlyFocusedInput()).toBe(null);
    });
  });

  describe('setIsFocused(node, false)', () => {
    it('marks the input as no longer focused', () => {
      const {root, handle, instance} = renderCustomTextInput();

      handle.setIsFocused(instance, true);
      handle.setIsFocused(instance, false);

      expect(TextInputState.currentlyFocusedInput()).toBe(null);

      Fantom.runTask(() => {
        Keyboard.dismiss();
      });

      expect(root.takeMountingManagerLogs()).toEqual([]);
    });

    it('does not blur another focused input', () => {
      const {handle, instance} = renderCustomTextInput();
      const {handle: otherHandle, instance: otherInstance} =
        renderCustomTextInput();

      otherHandle.setIsFocused(otherInstance, true);
      handle.setIsFocused(instance, false);

      expect(TextInputState.currentlyFocusedInput()).toBe(otherInstance);
    });
  });

  describe('unmount', () => {
    it('blurs the input if it is focused', () => {
      const {root, handle, instance} = renderCustomTextInput();

      handle.setIsFocused(instance, true);

      Fantom.runTask(() => {
        root.render(<></>);
      });

      expect(root.takeMountingManagerLogs()).toContain(
        'Command {type: "View", nativeID: "custom-input", name: "blur"}',
      );
      expect(TextInputState.currentlyFocusedInput()).toBe(null);
    });

    it('does not blur the input if it is not focused', () => {
      const {root, handle, instance} = renderCustomTextInput();

      handle.setIsFocused(instance, true);
      handle.setIsFocused(instance, false);

      Fantom.runTask(() => {
        root.render(<></>);
      });

      expect(root.takeMountingManagerLogs()).not.toContain(
        'Command {type: "View", nativeID: "custom-input", name: "blur"}',
      );
    });
  });
});
