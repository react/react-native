/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @fantom_flags animatedKeepListenersOnDetach:*
 * @flow strict-local
 * @format
 */

import '@react-native/fantom/src/setUpDefaultReactNativeEnvironment';

import NativeAnimatedHelper from '../../../src/private/animated/NativeAnimatedHelper';
import * as ReactNativeFeatureFlags from '../../../src/private/featureflags/ReactNativeFeatureFlags';
import AnimatedValue from '../nodes/AnimatedValue';

describe('AnimatedValue', () => {
  function createNativeAnimatedValue(): AnimatedValue {
    return new AnimatedValue(0, {useNativeDriver: true});
  }

  function emitMockUpdate(
    node: AnimatedValue,
    mockValue: number,
    mockOffset: number,
  ): void {
    const nativeTag = node.__nativeTag;
    expect(nativeTag).not.toBe(undefined);

    NativeAnimatedHelper.nativeEventEmitter.emit('onAnimatedValueUpdate', {
      tag: nativeTag,
      value: mockValue,
      offset: mockOffset,
    });
  }

  beforeEach(() => {
    for (const method of [
      'createAnimatedNode',
      'dropAnimatedNode',
      'startListeningToAnimatedNodeValue',
    ]) {
      jest.spyOn(NativeAnimatedHelper.API, method);
    }
  });

  afterEach(() => jest.restoreAllMocks());

  it('emits update events for listeners added', () => {
    const callback = jest.fn();
    const node = createNativeAnimatedValue();
    node.__attach();
    const id = node.addListener(callback);

    const nativeTag = node.__nativeTag;
    expect(nativeTag).not.toBe(undefined);

    emitMockUpdate(node, 123, 50);
    expect(callback).toBeCalledTimes(1);

    node.removeListener(id);

    emitMockUpdate(node, 456, 60);
    expect(callback).toBeCalledTimes(1);
  });

  it('creates a native node when adding a listener', () => {
    const node = createNativeAnimatedValue();
    node.__attach();
    expect(NativeAnimatedHelper.API.createAnimatedNode).not.toBeCalled();

    const id = node.addListener(jest.fn());
    node.removeListener(id);
    expect(NativeAnimatedHelper.API.createAnimatedNode).toBeCalledTimes(1);
  });

  it('drops a created native node on detach', () => {
    const node = createNativeAnimatedValue();
    node.__attach();
    expect(NativeAnimatedHelper.API.createAnimatedNode).toBeCalledTimes(0);

    node.addListener(jest.fn());
    expect(NativeAnimatedHelper.API.createAnimatedNode).toBeCalledTimes(1);
    expect(NativeAnimatedHelper.API.dropAnimatedNode).toBeCalledTimes(0);

    node.__detach();
    expect(NativeAnimatedHelper.API.createAnimatedNode).toBeCalledTimes(1);
    expect(NativeAnimatedHelper.API.dropAnimatedNode).toBeCalledTimes(1);
  });

  it('emits update events for listeners added after re-attach', () => {
    const callbackA = jest.fn();
    const node = createNativeAnimatedValue();
    node.__attach();

    node.addListener(callbackA);
    emitMockUpdate(node, 123, 50);
    expect(callbackA).toBeCalledTimes(1);

    node.__detach();
    expect(NativeAnimatedHelper.API.createAnimatedNode).toBeCalledTimes(1);

    const callbackB = jest.fn();
    node.__attach();
    node.addListener(callbackB);

    emitMockUpdate(node, 456, 60);
    if (ReactNativeFeatureFlags.animatedKeepListenersOnDetach()) {
      // `callbackA` survives the detach and is resubscribed on re-attach.
      expect(callbackA).toBeCalledTimes(2);
    } else {
      expect(callbackA).toBeCalledTimes(1);
    }
    expect(callbackB).toBeCalledTimes(1);
  });

  it('emits each update event to the node it belongs to', () => {
    const callbackA = jest.fn();
    const callbackB = jest.fn();
    const nodeA = createNativeAnimatedValue();
    const nodeB = createNativeAnimatedValue();
    nodeA.__attach();
    nodeB.__attach();
    const idA = nodeA.addListener(callbackA);
    nodeB.addListener(callbackB);

    emitMockUpdate(nodeB, 123, 0);
    expect(callbackA).toBeCalledTimes(0);
    expect(callbackB).toBeCalledTimes(1);

    nodeA.removeListener(idA);
    emitMockUpdate(nodeB, 456, 0);
    expect(callbackA).toBeCalledTimes(0);
    expect(callbackB).toBeCalledTimes(2);
  });

  it('emits update events for nodes observed after all event listeners are removed', () => {
    const nodeA = createNativeAnimatedValue();
    nodeA.__attach();
    nodeA.addListener(jest.fn());
    NativeAnimatedHelper.nativeEventEmitter.removeAllListeners(
      'onAnimatedValueUpdate',
    );

    const callbackB = jest.fn();
    const nodeB = createNativeAnimatedValue();
    nodeB.__attach();
    nodeB.addListener(callbackB);

    emitMockUpdate(nodeB, 123, 0);
    expect(callbackB).toBeCalledTimes(1);
  });

  it('emits update events when the app already listens to the native event', () => {
    NativeAnimatedHelper.nativeEventEmitter.removeAllListeners(
      'onAnimatedValueUpdate',
    );
    const appSubscription = NativeAnimatedHelper.nativeEventEmitter.addListener(
      'onAnimatedValueUpdate',
      jest.fn(),
    );
    const callback = jest.fn();
    const node = createNativeAnimatedValue();
    node.__attach();
    const id = node.addListener(callback);

    emitMockUpdate(node, 123, 0);
    expect(callback).toBeCalledTimes(1);

    node.removeListener(id);
    appSubscription.remove();
  });

  describe('when NativeAnimatedHelper.API.startListeningToAnimatedNodeValue is called', () => {
    it('starts listening when addListener is called after __makeNative', () => {
      const node = new AnimatedValue(0, {useNativeDriver: false});

      node.__makeNative();
      expect(
        NativeAnimatedHelper.API.startListeningToAnimatedNodeValue,
      ).toBeCalledTimes(0);

      node.addListener(() => {});

      expect(
        NativeAnimatedHelper.API.startListeningToAnimatedNodeValue,
      ).toBeCalledTimes(1);
    });

    it('starts listening when __makeNative is called after addListener', () => {
      const node = new AnimatedValue(0, {useNativeDriver: false});

      node.addListener(() => {});

      expect(
        NativeAnimatedHelper.API.startListeningToAnimatedNodeValue,
      ).toBeCalledTimes(0);

      node.__makeNative();

      expect(
        NativeAnimatedHelper.API.startListeningToAnimatedNodeValue,
      ).toBeCalledTimes(1);
    });

    it('does not start listening to node when not native', () => {
      const node = new AnimatedValue(0, {useNativeDriver: false});

      node.__attach();
      expect(
        NativeAnimatedHelper.API.startListeningToAnimatedNodeValue,
      ).toBeCalledTimes(0);

      node.addListener(() => {});

      expect(
        NativeAnimatedHelper.API.startListeningToAnimatedNodeValue,
      ).toBeCalledTimes(0);
    });
  });

  describe('when receiving an update event', () => {
    it('calls __onAnimatedValueUpdateReceived with value and offset', () => {
      const callback = jest.fn();
      const node = createNativeAnimatedValue();
      node.__attach();
      node.addListener(callback);

      const nativeTag = node.__nativeTag;
      expect(nativeTag).not.toBe(undefined);

      emitMockUpdate(node, 123, 50);

      const spy = jest.spyOn(node, '__onAnimatedValueUpdateReceived');

      const mockValue = 100;
      const mockOffset = 50;

      emitMockUpdate(node, mockValue, mockOffset);

      expect(spy).toHaveBeenCalledWith(mockValue, mockOffset);
    });
  });
});
