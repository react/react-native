/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @fantom_flags fixMappingOfEventPrioritiesBetweenFabricAndReact:true
 * @flow strict-local
 * @format
 */

import '@react-native/fantom/src/setUpDefaultReactNativeEnvironment';

import type {HostInstance} from 'react-native';

import * as Fantom from '@react-native/fantom';
import nullthrows from 'nullthrows';
import * as React from 'react';
import {
  createRef,
  startTransition,
  useDeferredValue,
  useEffect,
  useState,
} from 'react';
import {Text, TextInput} from 'react-native';

describe('discrete event category', () => {
  it('interrupts React rendering and higher priority update is committed first', () => {
    const root = Fantom.createRoot();
    const textInputRef = createRef<HostInstance>();
    const importantTextNodeRef = createRef<HostInstance>();
    const deferredTextNodeRef = createRef<HostInstance>();
    let interruptRendering = false;
    let effectMock = jest.fn();
    let afterUpdate;

    function App(props: {text: string}) {
      const [text, setText] = useState('initial text');

      let deferredText = useDeferredValue(props.text);

      if (interruptRendering) {
        interruptRendering = false;
        const element = nullthrows(textInputRef.current);
        Fantom.dispatchNativeEvent(
          element,
          'change',
          {
            text: 'update from native',
          },
          {
            category: Fantom.NativeEventCategory.Discrete,
          },
        );
        // We must schedule a task that is run right after the above native event is
        // processed to be able to observe the results of rendering.
        Fantom.scheduleTask(afterUpdate);
      }

      useEffect(() => {
        effectMock({text, deferredText});
      }, [text, deferredText]);

      return (
        <>
          <TextInput onChangeText={setText} ref={textInputRef} />
          <Text ref={importantTextNodeRef}>Important text: {text}</Text>
          <Text ref={deferredTextNodeRef}>Deferred text: {deferredText}</Text>
        </>
      );
    }

    Fantom.runTask(() => {
      root.render(<App text={'first render'} />);
    });

    const importantTextNativeElement = nullthrows(importantTextNodeRef.current);
    const deferredTextNativeElement = nullthrows(deferredTextNodeRef.current);

    expect(importantTextNativeElement.textContent).toBe(
      'Important text: initial text',
    );
    expect(deferredTextNativeElement.textContent).toBe(
      'Deferred text: first render',
    );

    interruptRendering = true;

    let isImportantTextUpdatedBeforeDeferred = false;

    afterUpdate = () => {
      isImportantTextUpdatedBeforeDeferred =
        importantTextNativeElement.textContent ===
          'Important text: update from native' &&
        deferredTextNativeElement.textContent === 'Deferred text: first render';
    };

    Fantom.runTask(() => {
      startTransition(() => {
        root.render(<App text={'transition'} />);
      });
    });

    expect(isImportantTextUpdatedBeforeDeferred).toBe(true);

    expect(effectMock).toHaveBeenCalledTimes(3);
    expect(effectMock.mock.calls[0][0]).toEqual({
      text: 'initial text',
      deferredText: 'first render',
    });
    expect(effectMock.mock.calls[1][0]).toEqual({
      text: 'update from native',
      deferredText: 'first render',
    });
    expect(effectMock.mock.calls[2][0]).toEqual({
      text: 'update from native',
      deferredText: 'transition',
    });
    expect(importantTextNativeElement.textContent).toBe(
      'Important text: update from native',
    );
    expect(deferredTextNativeElement.textContent).toBe(
      'Deferred text: transition',
    );
  });
});

describe('continuous event category', () => {
  it('interrupts React rendering but update from continous event is delayed', () => {
    const root = Fantom.createRoot();
    const textInputRef = createRef<HostInstance>();
    const importantTextNodeRef = createRef<HostInstance>();
    const deferredTextNodeRef = createRef<HostInstance>();
    let interruptRendering = false;
    let effectMock = jest.fn();

    function App(props: {text: string}) {
      const [text, setText] = useState('initial text');

      let deferredText = useDeferredValue(props.text);

      if (interruptRendering) {
        interruptRendering = false;
        const element = nullthrows(textInputRef.current);
        Fantom.dispatchNativeEvent(
          element,
          'selectionChange',
          {
            selection: {
              start: 1,
              end: 5,
            },
          },
          {
            category: Fantom.NativeEventCategory.Continuous,
          },
        );
      }
      useEffect(() => {
        effectMock({text, deferredText});
      }, [text, deferredText]);

      return (
        <>
          <TextInput
            onSelectionChange={event => {
              setText(
                `start: ${event.nativeEvent.selection.start}, end: ${event.nativeEvent.selection.end}`,
              );
            }}
            ref={textInputRef}
          />
          <Text ref={importantTextNodeRef}>Important text: {text}</Text>
          <Text ref={deferredTextNodeRef}>Deferred text: {deferredText}</Text>
        </>
      );
    }

    Fantom.runTask(() => {
      root.render(<App text={'first render'} />);
    });

    const importantTextNativeElement = nullthrows(importantTextNodeRef.current);
    const deferredTextNativeElement = nullthrows(deferredTextNodeRef.current);

    expect(importantTextNativeElement.textContent).toBe(
      'Important text: initial text',
    );
    expect(deferredTextNativeElement.textContent).toBe(
      'Deferred text: first render',
    );

    interruptRendering = true;

    Fantom.runTask(() => {
      startTransition(() => {
        root.render(<App text={'transition'} />);
      });
    });

    expect(effectMock).toHaveBeenCalledTimes(3);
    expect(effectMock.mock.calls[0][0]).toEqual({
      text: 'initial text',
      deferredText: 'first render',
    });
    expect(effectMock.mock.calls[1][0]).toEqual({
      text: 'start: 1, end: 5',
      deferredText: 'first render',
    });
    expect(effectMock.mock.calls[2][0]).toEqual({
      text: 'start: 1, end: 5',
      deferredText: 'transition',
    });
    expect(importantTextNativeElement.textContent).toBe(
      'Important text: start: 1, end: 5',
    );
    expect(deferredTextNativeElement.textContent).toBe(
      'Deferred text: transition',
    );
  });
});
