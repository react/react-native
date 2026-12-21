/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @format
 * @oncall react_native
 */

import '@react-native/fantom/src/setUpDefaultReactNativeEnvironment';

import {ReactNativeVersion} from 'react-native';

declare var PerformanceObserverEntryList: unknown;
declare var EventCounts: unknown;

function expectGlobalDescriptorToMatch(
  name: string,
  expected: {
    enumerable: boolean,
    configurable: boolean,
    writable: boolean,
  },
) {
  const descriptor = Object.getOwnPropertyDescriptor(globalThis, name);
  if (descriptor == null) {
    throw new Error(`Expected globalThis.${name} to be defined`);
  }
  expect({
    enumerable: descriptor.enumerable,
    configurable: descriptor.configurable,
    writable: descriptor.writable,
  }).toEqual(expected);
}

describe('setUpDefaultReactNativeEnvironment (globals)', () => {
  describe('global object', () => {
    it('should be exposed as globalThis, global, window and self', () => {
      expect(globalThis).toBe(global);
      expect(globalThis).toBe(window);
      expect(globalThis).toBe(self);
    });
  });

  describe('property descriptors', () => {
    it('should define window as enumerable but not configurable or writable', () => {
      expectGlobalDescriptorToMatch('window', {
        enumerable: true,
        configurable: false,
        writable: false,
      });
    });

    it('should define self as configurable, enumerable and writable', () => {
      expectGlobalDescriptorToMatch('self', {
        enumerable: true,
        configurable: true,
        writable: true,
      });
    });

    it('should define navigator as configurable and enumerable but not writable', () => {
      const instance = globalThis.navigator;
      expect(Object.getOwnPropertyDescriptor(globalThis, 'navigator')).toEqual({
        value: instance,
        enumerable: true,
        configurable: true,
        writable: false,
      });
    });

    it('should define Infinity as not configurable, writable or enumerable', () => {
      expectGlobalDescriptorToMatch('Infinity', {
        enumerable: false,
        configurable: false,
        writable: false,
      });
    });

    it('should define NaN as not configurable, writable or enumerable', () => {
      expectGlobalDescriptorToMatch('NaN', {
        enumerable: false,
        configurable: false,
        writable: false,
      });
    });

    it('should define undefined as not configurable, writable or enumerable', () => {
      expectGlobalDescriptorToMatch('undefined', {
        enumerable: false,
        configurable: false,
        writable: false,
      });
    });
  });

  describe('environment', () => {
    it('should provide process.env.NODE_ENV', () => {
      expect(process.env.NODE_ENV).toBe('development');
    });

    it('should provide the __DEV__ constant', () => {
      expect(__DEV__).toBe(true);
    });
  });

  describe('JavaScript language features', () => {
    it('should provide Promise', () => {
      expect(typeof Promise).toBe('function');
    });
  });

  describe('Web APIs', () => {
    it('should define Web interface brands on their prototypes', () => {
      for (const [name, constructor] of Object.entries({
        AbortController,
        AbortSignal,
        Blob,
        CharacterData,
        CustomEvent,
        Document,
        DOMException,
        DOMRect,
        DOMRectList,
        DOMRectReadOnly,
        Element,
        Event,
        EventCounts,
        EventTarget,
        File,
        FormData,
        Headers,
        HTMLCollection,
        HTMLElement,
        Node,
        NodeList,
        Performance,
        PerformanceEntry,
        PerformanceEventTiming,
        PerformanceLongTaskTiming,
        PerformanceMark,
        PerformanceMeasure,
        PerformanceObserver,
        PerformanceObserverEntryList,
        PerformanceResourceTiming,
        Request,
        Response,
        TaskAttributionTiming,
        Text,
        URL,
        URLSearchParams,
        WebSocket,
        XMLHttpRequest,
      })) {
        const prototype = Object.getOwnPropertyDescriptor(
          constructor,
          'prototype',
        )?.value;
        expect(
          Object.getOwnPropertyDescriptor(prototype, Symbol.toStringTag),
        ).toEqual({
          configurable: true,
          enumerable: false,
          value: name,
          writable: false,
        });
      }
    });

    it('should brand the XMLHttpRequest upload object', () => {
      expect(String(new XMLHttpRequest().upload)).toBe(
        '[object XMLHttpRequestUpload]',
      );
    });

    it('should expose the public constructors on Web API prototypes', () => {
      for (const constructor of [
        AbortSignal,
        CharacterData,
        Document,
        DOMRectList,
        Element,
        EventCounts,
        HTMLCollection,
        HTMLElement,
        Node,
        NodeList,
        Performance,
        PerformanceEntry,
        PerformanceEventTiming,
        PerformanceLongTaskTiming,
        PerformanceMeasure,
        PerformanceObserverEntryList,
        PerformanceResourceTiming,
        TaskAttributionTiming,
        Text,
      ]) {
        const prototype = Object.getOwnPropertyDescriptor(
          constructor,
          'prototype',
        )?.value;
        expect(
          Object.getOwnPropertyDescriptor(prototype, 'constructor'),
        ).toEqual({
          configurable: true,
          enumerable: false,
          writable: true,
          value: constructor,
        });
      }
    });

    describe('navigator', () => {
      it('should expose navigator as an instance of the global Navigator', () => {
        expect(globalThis.navigator).toBeInstanceOf(globalThis.Navigator);
        expect(navigator.constructor).toBe(globalThis.Navigator);
        expect(String(navigator)).toBe('[object Navigator]');
        expect(
          Object.getOwnPropertyDescriptor(
            globalThis.Navigator.prototype,
            Symbol.toStringTag,
          ),
        ).toEqual({
          configurable: true,
          enumerable: false,
          value: 'Navigator',
          writable: false,
        });
      });

      it('should not allow constructing a Navigator directly', () => {
        expect(() => new globalThis.Navigator()).toThrow(
          "Failed to construct 'Navigator': Illegal constructor",
        );
      });

      it('should expose the full React Native version as the user agent', () => {
        expect(globalThis.navigator.userAgent).toBe(
          `ReactNative/${ReactNativeVersion.getVersionString()}`,
        );
        expect(Object.getOwnPropertyDescriptor(navigator, 'userAgent')).toBe(
          undefined,
        );
        const descriptor = Object.getOwnPropertyDescriptor(
          globalThis.Navigator.prototype,
          'userAgent',
        );
        expect(descriptor?.configurable).toBe(true);
        expect(descriptor?.enumerable).toBe(true);
        expect(typeof descriptor?.get).toBe('function');
      });

      describe('userAgent overrides', () => {
        const originalWarn = console.warn;
        let target: {userAgent?: string};

        beforeEach(() => {
          // Use a separate receiver so the global navigator is not modified.
          target = {};
          Object.setPrototypeOf(target, navigator);
          Object.defineProperty(console, 'warn', {value: jest.fn()});
        });

        afterEach(() => {
          Object.defineProperty(console, 'warn', {value: originalWarn});
        });

        it('should keep assignments working and warn once in development', () => {
          target.userAgent = 'Example/1.0';
          expect(target.userAgent).toBe('Example/1.0');
          target.userAgent = 'Example/2.0';
          expect(target.userAgent).toBe('Example/2.0');
          const otherTarget: {userAgent?: string} = {};
          Object.setPrototypeOf(otherTarget, navigator);
          otherTarget.userAgent = 'Example/3.0';
          expect(otherTarget.userAgent).toBe('Example/3.0');
          expect(console.warn).toHaveBeenCalledTimes(1);
          expect(console.warn).toHaveBeenCalledWith(
            'Direct assignment to navigator.userAgent is deprecated and will stop working in a future React Native release. ' +
              "To override it, use Object.defineProperty(navigator, 'userAgent', {configurable: true, value: customValue}) instead.",
          );
        });

        it('should allow an explicit override without warning', () => {
          Object.defineProperty(target, 'userAgent', {
            configurable: true,
            value: 'Example/1.0',
          });
          expect(target.userAgent).toBe('Example/1.0');
          expect(console.warn).not.toHaveBeenCalled();
        });
      });

      it('should keep product as a writable own property', () => {
        expect(Object.getOwnPropertyDescriptor(navigator, 'product')).toEqual({
          configurable: true,
          enumerable: true,
          writable: true,
          value: 'ReactNative',
        });
      });
    });

    describe('Structured data', () => {
      it('should provide DOMException', () => {
        const exception = new DOMException('message', 'DataCloneError');
        expect(exception).toBeInstanceOf(Error);
        expect(exception.name).toBe('DataCloneError');
        expect(exception.code).toBe(DOMException.DATA_CLONE_ERR);
      });

      it('should provide structuredClone', () => {
        const value = {nested: {value: 1}};
        const clone = structuredClone(value);

        expect(clone).toEqual(value);
        expect(clone).not.toBe(value);
        expect(clone.nested).not.toBe(value.nested);

        let error: unknown;
        try {
          structuredClone(Symbol());
        } catch (thrownError: unknown) {
          error = thrownError;
        }
        expect(error).toBeInstanceOf(DOMException);
      });
    });

    describe('DOM', () => {
      it('should provide Node', () => {
        expect(typeof Node).toBe('function');
      });

      it('should provide Document', () => {
        expect(typeof Document).toBe('function');
      });

      it('should provide CharacterData', () => {
        expect(typeof CharacterData).toBe('function');
      });

      it('should provide Text', () => {
        expect(typeof Text).toBe('function');
      });

      it('should provide Element', () => {
        expect(typeof Element).toBe('function');
      });

      it('should provide HTMLElement', () => {
        expect(typeof HTMLElement).toBe('function');
      });

      it('should provide HTMLCollection', () => {
        expect(typeof HTMLCollection).toBe('function');
      });

      it('should provide NodeList', () => {
        expect(typeof NodeList).toBe('function');
      });
    });

    describe('Geometry', () => {
      it('should provide DOMRect', () => {
        expect(typeof DOMRect).toBe('function');
      });

      it('should provide DOMRectReadOnly', () => {
        expect(typeof DOMRectReadOnly).toBe('function');
      });

      it('should provide DOMRectList', () => {
        expect(typeof DOMRectList).toBe('function');
      });
    });

    describe('Events', () => {
      it('should provide Event', () => {
        expect(typeof Event).toBe('function');
      });

      it('should provide EventTarget', () => {
        expect(typeof EventTarget).toBe('function');
      });

      it('should provide CustomEvent', () => {
        expect(typeof CustomEvent).toBe('function');
      });
    });

    describe('Performance', () => {
      it('should provide performance', () => {
        expect(typeof performance).toBe('object');
        expect(performance).not.toBeNull();
      });

      it('should provide Performance', () => {
        expect(typeof Performance).toBe('function');
      });

      it('should provide PerformanceEntry', () => {
        expect(typeof PerformanceEntry).toBe('function');
      });

      it('should provide PerformanceMark', () => {
        expect(typeof PerformanceMark).toBe('function');
      });

      it('should provide PerformanceMeasure', () => {
        expect(typeof PerformanceMeasure).toBe('function');
      });

      it('should provide PerformanceObserver', () => {
        expect(typeof PerformanceObserver).toBe('function');
      });

      it('should provide PerformanceObserverEntryList', () => {
        expect(typeof PerformanceObserverEntryList).toBe('function');
      });

      it('should provide PerformanceEventTiming', () => {
        expect(typeof PerformanceEventTiming).toBe('function');
      });

      it('should provide PerformanceLongTaskTiming', () => {
        expect(typeof PerformanceLongTaskTiming).toBe('function');
      });

      it('should provide PerformanceResourceTiming', () => {
        expect(typeof PerformanceResourceTiming).toBe('function');
      });

      it('should provide EventCounts', () => {
        expect(typeof EventCounts).toBe('function');
      });

      it('should provide TaskAttributionTiming', () => {
        expect(typeof TaskAttributionTiming).toBe('function');
      });
    });

    describe('Timers and microtasks', () => {
      it('should provide setTimeout', () => {
        expect(typeof setTimeout).toBe('function');
      });

      it('should provide clearTimeout', () => {
        expect(typeof clearTimeout).toBe('function');
      });

      it('should provide setInterval', () => {
        expect(typeof setInterval).toBe('function');
      });

      it('should provide clearInterval', () => {
        expect(typeof clearInterval).toBe('function');
      });

      it('should provide setImmediate', () => {
        expect(typeof setImmediate).toBe('function');
      });

      it('should provide clearImmediate', () => {
        expect(typeof clearImmediate).toBe('function');
      });

      it('should provide requestAnimationFrame', () => {
        expect(typeof requestAnimationFrame).toBe('function');
      });

      it('should provide cancelAnimationFrame', () => {
        expect(typeof cancelAnimationFrame).toBe('function');
      });

      it('should provide requestIdleCallback', () => {
        expect(typeof requestIdleCallback).toBe('function');
      });

      it('should provide cancelIdleCallback', () => {
        expect(typeof cancelIdleCallback).toBe('function');
      });

      it('should provide queueMicrotask', () => {
        expect(typeof queueMicrotask).toBe('function');
      });
    });

    describe('Networking', () => {
      it('should provide XMLHttpRequest', () => {
        expect(typeof XMLHttpRequest).toBe('function');
      });

      it('should provide FormData', () => {
        expect(typeof FormData).toBe('function');
      });

      it('should provide fetch', () => {
        expect(typeof fetch).toBe('function');
      });

      it('should provide Headers', () => {
        expect(typeof Headers).toBe('function');
      });

      it('should provide Request', () => {
        expect(typeof Request).toBe('function');
      });

      it('should provide Response', () => {
        expect(typeof Response).toBe('function');
      });

      it('should provide WebSocket', () => {
        expect(typeof WebSocket).toBe('function');
      });

      it('should provide AbortController', () => {
        expect(typeof AbortController).toBe('function');
      });

      it('should provide AbortSignal', () => {
        expect(typeof AbortSignal).toBe('function');
      });

      it('should provide URL', () => {
        expect(typeof URL).toBe('function');
      });

      it('should provide URLSearchParams', () => {
        expect(typeof URLSearchParams).toBe('function');
      });
    });

    describe('File', () => {
      it('should provide Blob', () => {
        expect(typeof Blob).toBe('function');
      });

      it('should provide File', () => {
        expect(typeof File).toBe('function');
      });

      it('should provide FileReader', () => {
        // Note: accessing `FileReader` directly triggers a lazy require that
        // depends on a native module not available in the Fantom test
        // environment. Verify the global property is registered without
        // triggering the lazy getter.
        expect('FileReader' in globalThis).toBe(true);
      });
    });

    describe('Other', () => {
      it('should provide alert', () => {
        expect(typeof alert).toBe('function');
      });

      it('should provide navigator', () => {
        expect(typeof navigator).toBe('object');
        expect(navigator).not.toBeNull();
      });
    });
  });

  describe('window as EventTarget', () => {
    const onEvent = jest.fn((event: Event) => {
      event.preventDefault();
    });

    afterEach(() => {
      window.removeEventListener('window-test', onEvent);
    });

    it('makes window an instance of EventTarget', () => {
      class DerivedEventTarget extends EventTarget {}

      expect(window instanceof EventTarget).toBe(true);
      expect(globalThis instanceof EventTarget).toBe(true);
      expect(window instanceof DerivedEventTarget).toBe(false);
      expect(new DerivedEventTarget() instanceof EventTarget).toBe(true);
      expect(new EventTarget() instanceof DerivedEventTarget).toBe(false);
      expect({} instanceof EventTarget).toBe(false);
      expect(typeof window.addEventListener).toBe('function');
      expect(typeof window.removeEventListener).toBe('function');
      expect(typeof window.dispatchEvent).toBe('function');
    });

    it('dispatches events to window listeners and honors cancellation', () => {
      window.addEventListener('window-test', onEvent);
      const event = new Event('window-test', {cancelable: true});
      expect(window.dispatchEvent(event)).toBe(false);
      expect(onEvent.mock.calls).toEqual([[event]]);
      expect(event.defaultPrevented).toBe(true);

      window.removeEventListener('window-test', onEvent);
      expect(window.dispatchEvent(new Event('window-test'))).toBe(true);
      expect(onEvent).toHaveBeenCalledTimes(1);
    });
  });
});
