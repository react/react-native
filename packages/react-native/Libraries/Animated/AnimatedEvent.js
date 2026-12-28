/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @format
 */

'use strict';

import type {NativeSyntheticEvent} from '../Types/CoreEventTypes';
import type {PlatformConfig} from './AnimatedPlatformConfig';
import type {EventMapping} from './NativeAnimatedModule';

import NativeAnimatedHelper from '../../src/private/animated/NativeAnimatedHelper';
import {findNodeHandle} from '../ReactNative/RendererProxy';
import AnimatedValue from './nodes/AnimatedValue';
import AnimatedValueXY from './nodes/AnimatedValueXY';
import invariant from 'invariant';

export type Mapping =
  {[key: string]: Mapping, ...} | AnimatedValue | AnimatedValueXY;
export type EventConfig<T> = {
  listener?: ?(v: NativeSyntheticEvent<T>) => unknown,
  useNativeDriver: boolean,
  platformConfig?: PlatformConfig,
};
export type NativeEventMapping = {
  animatedValue: AnimatedValue,
  constantValue: number,
};

export class AnimatedSetValueOnEvent extends AnimatedValue {
  #target: AnimatedValue;
  #value: number;

  constructor(target: AnimatedValue, value: number) {
    super(0);
    invariant(
      target instanceof AnimatedValue,
      'Animated.setValueOnEvent requires an Animated.Value target.',
    );
    invariant(
      Number.isFinite(value),
      'Animated.setValueOnEvent requires a finite numeric value.',
    );
    this.#target = target;
    this.#value = value;
  }

  __makeNative(platformConfig?: ?PlatformConfig): void {
    this.#target.__makeNative(platformConfig);
  }

  __getNativeTag(): number {
    return this.#target.__getNativeTag();
  }

  __getNativeEventMapping(): EventMapping {
    return {
      animatedValueTag: this.__getNativeTag(),
      constantValue: this.#value,
    };
  }

  __setValue(): void {
    this.#target.setValue(this.#value);
  }
}

export function attachNativeEventImpl(
  // $FlowFixMe[unclear-type]
  viewRef: any,
  eventName: string,
  argMapping: ReadonlyArray<?Mapping> | NativeEventMapping | AnimatedEvent,
  platformConfig: ?PlatformConfig,
): {detach: () => void} {
  if (argMapping instanceof AnimatedEvent) {
    argMapping.__attach(viewRef, eventName);
    return {
      detach() {
        argMapping.__detach(viewRef, eventName);
      },
    };
  }

  // Find animated values in `argMapping` and create an array representing their
  // key path inside the `nativeEvent` object. Ex.: ['contentOffset', 'x'].
  const eventMappings: Array<EventMapping> = [];

  if (!Array.isArray(argMapping)) {
    invariant(
      Number.isFinite(argMapping.constantValue),
      'attachNativeEvent requires a finite constantValue.',
    );
    argMapping.animatedValue.__makeNative(platformConfig);
    eventMappings.push({
      animatedValueTag: argMapping.animatedValue.__getNativeTag(),
      constantValue: argMapping.constantValue,
    });
  } else {
    const traverse = (value: unknown, path: Array<string>) => {
      if (value instanceof AnimatedSetValueOnEvent) {
        value.__makeNative(platformConfig);
        eventMappings.push(value.__getNativeEventMapping());
      } else if (value instanceof AnimatedValue) {
        value.__makeNative(platformConfig);
        eventMappings.push({
          animatedValueTag: value.__getNativeTag(),
          nativeEventPath: path,
        });
      } else if (value instanceof AnimatedValueXY) {
        traverse(value.x, path.concat('x'));
        traverse(value.y, path.concat('y'));
      } else if (typeof value === 'object') {
        for (const key in value) {
          traverse(value[key], path.concat(key));
        }
      }
    };

    const firstMapping = argMapping[0];
    const nativeEventMapping =
      firstMapping != null &&
      !(firstMapping instanceof AnimatedValue) &&
      !(firstMapping instanceof AnimatedValueXY)
        ? firstMapping.nativeEvent
        : null;
    invariant(
      nativeEventMapping != null,
      'Native driven events only support animated values contained inside `nativeEvent`.',
    );

    // Assume that the event containing `nativeEvent` is always the first argument.
    traverse(nativeEventMapping, []);
  }

  const viewTag = findNodeHandle(viewRef);
  if (viewTag != null) {
    eventMappings.forEach(mapping => {
      NativeAnimatedHelper.API.addAnimatedEventToView(
        viewTag,
        eventName,
        mapping,
      );
    });
  }

  return {
    detach() {
      if (viewTag != null) {
        eventMappings.forEach(mapping => {
          NativeAnimatedHelper.API.removeAnimatedEventFromView(
            viewTag,
            eventName,
            // $FlowFixMe[incompatible-type]
            mapping.animatedValueTag,
          );
        });
      }
    },
  };
}

// $FlowFixMe[unclear-type]
function validateMapping(argMapping: ReadonlyArray<?Mapping>, args: any) {
  // $FlowFixMe[unclear-type]
  const validate = (recMapping: ?Mapping, recEvt: any, key: string) => {
    if (recMapping instanceof AnimatedSetValueOnEvent) {
      return;
    }
    if (recMapping instanceof AnimatedValue) {
      invariant(
        typeof recEvt === 'number',
        'Bad mapping of event key ' +
          key +
          ', should be number but got ' +
          typeof recEvt,
      );
      return;
    }
    if (recMapping instanceof AnimatedValueXY) {
      invariant(
        typeof recEvt.x === 'number' && typeof recEvt.y === 'number',
        'Bad mapping of event key ' + key + ', should be XY but got ' + recEvt,
      );
      return;
    }
    if (typeof recEvt === 'number') {
      invariant(
        recMapping instanceof AnimatedValue,
        'Bad mapping of type ' +
          typeof recMapping +
          ' for key ' +
          key +
          ', event value must map to AnimatedValue',
      );
      return;
    }
    invariant(
      typeof recMapping === 'object',
      'Bad mapping of type ' + typeof recMapping + ' for key ' + key,
    );
    invariant(
      typeof recEvt === 'object',
      'Bad event of type ' + typeof recEvt + ' for key ' + key,
    );
    for (const mappingKey in recMapping) {
      validate(recMapping[mappingKey], recEvt[mappingKey], mappingKey);
    }
  };

  invariant(
    args.length >= argMapping.length,
    'Event has less arguments than mapping',
  );
  argMapping.forEach((mapping, idx) => {
    validate(mapping, args[idx], 'arg' + idx);
  });
}

export class AnimatedEvent {
  _argMapping: ReadonlyArray<?Mapping>;
  // $FlowFixMe[unclear-type]
  _listeners: Array<any> = [];
  _attachedEvent: ?{detach: () => void, ...};
  __isNative: boolean;
  __platformConfig: ?PlatformConfig;

  // $FlowFixMe[unclear-type]
  constructor(argMapping: ReadonlyArray<?Mapping>, config: EventConfig<any>) {
    this._argMapping = argMapping;

    let resolvedConfig = config;
    if (resolvedConfig == null) {
      console.warn('Animated.event now requires a second argument for options');
      resolvedConfig = {useNativeDriver: false};
    }

    if (resolvedConfig.listener) {
      this.__addListener(resolvedConfig.listener);
    }
    this._attachedEvent = null;
    this.__isNative =
      NativeAnimatedHelper.shouldUseNativeDriver(resolvedConfig);
    this.__platformConfig = resolvedConfig.platformConfig;
  }

  __addListener(callback: Function): void {
    this._listeners.push(callback);
  }

  __removeListener(callback: Function): void {
    this._listeners = this._listeners.filter(listener => listener !== callback);
  }

  // $FlowFixMe[unclear-type]
  __attach(viewRef: any, eventName: string): void {
    invariant(
      this.__isNative,
      'Only native driven events need to be attached.',
    );

    this._attachedEvent = attachNativeEventImpl(
      viewRef,
      eventName,
      this._argMapping,
      this.__platformConfig,
    );
  }

  // $FlowFixMe[unclear-type]
  __detach(viewTag: any, eventName: string): void {
    invariant(
      this.__isNative,
      'Only native driven events need to be detached.',
    );

    this._attachedEvent && this._attachedEvent.detach();
  }

  // $FlowFixMe[unclear-type]
  __getHandler(): (...args: any) => void {
    if (this.__isNative) {
      if (__DEV__) {
        let validatedMapping = false;
        // $FlowFixMe[unclear-type]
        return (...args: any) => {
          if (!validatedMapping) {
            validateMapping(this._argMapping, args);
            validatedMapping = true;
          }
          this._callListeners(...args);
        };
      } else {
        return this._callListeners;
      }
    }

    let validatedMapping = false;
    // $FlowFixMe[unclear-type]
    return (...args: any) => {
      if (__DEV__ && !validatedMapping) {
        validateMapping(this._argMapping, args);
        validatedMapping = true;
      }

      const traverse = (
        recMapping: ?(Mapping | AnimatedValue),
        // $FlowFixMe[unclear-type]
        recEvt: any,
      ) => {
        if (recMapping instanceof AnimatedSetValueOnEvent) {
          recMapping.__setValue();
        } else if (recMapping instanceof AnimatedValue) {
          if (typeof recEvt === 'number') {
            recMapping.setValue(recEvt);
          }
        } else if (recMapping instanceof AnimatedValueXY) {
          if (typeof recEvt === 'object') {
            traverse(recMapping.x, recEvt.x);
            traverse(recMapping.y, recEvt.y);
          }
        } else if (typeof recMapping === 'object') {
          for (const mappingKey in recMapping) {
            traverse(recMapping[mappingKey], recEvt[mappingKey]);
          }
        }
      };
      this._argMapping.forEach((mapping, idx) => {
        traverse(mapping, args[idx]);
      });

      this._callListeners(...args);
    };
  }

  // $FlowFixMe[unclear-type]
  _callListeners = (...args: any) => {
    this._listeners.forEach(listener => listener(...args));
  };
}
