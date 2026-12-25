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

import {useInternalTextInputFocusTracking} from '../useTextInputFocusTracking';
import * as Fantom from '@react-native/fantom';
import nullthrows from 'nullthrows';
import * as React from 'react';
import {Activity, createRef, useImperativeHandle, useRef} from 'react';
import {Keyboard, View} from 'react-native';
import TextInputState from 'react-native/Libraries/Components/TextInput/TextInputState';
import {unstable_useTextInputFocusTracking} from 'react-native/unstable-internals-do-not-use';

type Handle = Readonly<{
  setIsFocused: TextInputFocusTracking['setIsFocused'],
  instance: () => ?HostInstance,
}>;

function CustomTextInput({
  handleRef,
  variant = 'a',
}: {
  handleRef: React.RefSetter<Handle>,
  // Changing it replaces the native view while this component stays mounted.
  variant?: string,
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

  return (
    <View
      collapsable={false}
      key={variant}
      nativeID="custom-input"
      ref={nativeRef}
    />
  );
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

// Attaches its host instance through `trackAttachedInput`, like `TextInput`.
// Changing `variant` replaces the native view, like changing `multiline` on
// iOS, while this component stays mounted.
function AttachedTextInput({
  variant,
  instanceRef,
}: {
  variant: string,
  instanceRef: {current: HostInstance | null},
}): React.Node {
  const {trackAttachedInput} = useInternalTextInputFocusTracking();

  return (
    <View
      collapsable={false}
      key={variant}
      nativeID={variant}
      // A new ref callback on every render, like `TextInput` after an edit.
      ref={node => {
        instanceRef.current = node;
        if (node != null) {
          trackAttachedInput(node);
        }
      }}
    />
  );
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

  describe('<Activity>', () => {
    function renderInActivity(): {
      root: Fantom.Root,
      handle: Handle,
      instance: HostInstance,
      render: (mode: 'visible' | 'hidden', variant?: string) => void,
    } {
      const root = Fantom.createRoot();
      const handleRef = createRef<Handle>();
      const render = (mode: 'visible' | 'hidden', variant?: string) => {
        Fantom.runTask(() => {
          root.render(
            <Activity mode={mode}>
              <CustomTextInput handleRef={handleRef} variant={variant} />
            </Activity>,
          );
        });
      };

      render('visible');

      const handle = nullthrows(handleRef.current);
      const instance = nullthrows(handle.instance());

      root.takeMountingManagerLogs();

      return {root, handle, instance, render};
    }

    it('blurs and unregisters the node while hidden', () => {
      const {root, handle, instance, render} = renderInActivity();

      handle.setIsFocused(instance, true);

      render('hidden');

      expect(root.takeMountingManagerLogs()).toContain(
        'Command {type: "View", nativeID: "custom-input", name: "blur"}',
      );
      expect(TextInputState.currentlyFocusedInput()).toBe(null);
      expect(TextInputState.isTextInput(instance)).toBe(false);
    });

    it('registers the node again, without focusing it, when shown', () => {
      const {root, handle, instance, render} = renderInActivity();

      handle.setIsFocused(instance, true);

      render('hidden');
      render('visible');

      expect(TextInputState.isTextInput(instance)).toBe(true);
      expect(TextInputState.currentlyFocusedInput()).toBe(null);

      root.takeMountingManagerLogs();

      // No native focus or blur event since it was shown again.
      Fantom.runTask(() => {
        instance.focus();
      });

      expect(root.takeMountingManagerLogs()).toEqual([
        'Command {type: "View", nativeID: "custom-input", name: "focus"}',
      ]);
      expect(TextInputState.currentlyFocusedInput()).toBe(instance);
    });

    it('does not register a node again when its native view was replaced while hidden', () => {
      const {handle, instance, render} = renderInActivity();

      handle.setIsFocused(instance, true);

      render('hidden');
      // Replace the native view while hidden.
      render('hidden', 'b');
      render('visible', 'b');

      expect(instance.isConnected).toBe(false);
      expect(TextInputState.isTextInput(instance)).toBe(false);

      Fantom.runTask(() => {
        instance.focus();
      });

      expect(TextInputState.currentlyFocusedInput()).toBe(null);
    });
  });

  describe('trackAttachedInput (internal)', () => {
    function renderAttachedTextInput(): {
      root: Fantom.Root,
      instanceRef: {current: HostInstance | null},
      render: (variant: string) => void,
    } {
      const root = Fantom.createRoot();
      const instanceRef: {current: HostInstance | null} = {current: null};
      const render = (variant: string) => {
        Fantom.runTask(() => {
          root.render(
            <AttachedTextInput variant={variant} instanceRef={instanceRef} />,
          );
        });
      };
      return {root, instanceRef, render};
    }

    it('registers the node as soon as it is attached', () => {
      const {instanceRef, render} = renderAttachedTextInput();

      render('a');

      expect(TextInputState.isTextInput(nullthrows(instanceRef.current))).toBe(
        true,
      );
    });

    it('does not blur the node when the ref callback changes', () => {
      const {root, instanceRef, render} = renderAttachedTextInput();

      render('a');
      const instance = nullthrows(instanceRef.current);

      Fantom.runTask(() => {
        instance.focus();
      });
      root.takeMountingManagerLogs();

      // Re-rendering creates a new ref callback for the same native view.
      render('a');

      expect(nullthrows(instanceRef.current)).toBe(instance);
      expect(root.takeMountingManagerLogs()).toEqual([]);
      expect(TextInputState.currentlyFocusedInput()).toBe(instance);
      expect(TextInputState.isTextInput(instance)).toBe(true);
    });

    it('releases the previous node when the native view is replaced', () => {
      const {instanceRef, render} = renderAttachedTextInput();

      render('a');
      const previous = nullthrows(instanceRef.current);

      Fantom.runTask(() => {
        previous.focus();
      });

      render('b');
      const replacement = nullthrows(instanceRef.current);

      expect(replacement).not.toBe(previous);
      expect(TextInputState.isTextInput(previous)).toBe(false);
      expect(TextInputState.isTextInput(replacement)).toBe(true);
      expect(TextInputState.currentlyFocusedInput()).toBe(null);
    });

    it('blurs a replacement focused imperatively when unmounted before its native focus event', () => {
      const {root, instanceRef, render} = renderAttachedTextInput();

      render('a');
      render('b');
      const replacement = nullthrows(instanceRef.current);

      Fantom.runTask(() => {
        replacement.focus();
      });

      expect(TextInputState.currentlyFocusedInput()).toBe(replacement);
      root.takeMountingManagerLogs();

      Fantom.runTask(() => {
        root.render(<></>);
      });

      expect(root.takeMountingManagerLogs()).toContain(
        'Command {type: "View", nativeID: "b", name: "blur"}',
      );
      expect(TextInputState.currentlyFocusedInput()).toBe(null);
      expect(TextInputState.isTextInput(replacement)).toBe(false);
    });
  });
});
