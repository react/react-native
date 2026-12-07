/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @format
 */

import type {ViewStyleProp} from '../../StyleSheet/StyleSheet';
import type {
  ViewLayout,
  ViewLayoutEvent,
  ViewProps,
} from '../View/ViewPropTypes';
import type {KeyboardEvent, KeyboardMetrics} from './Keyboard';

import KeyboardAvoidingViewNativeComponent from '../../../src/private/components/keyboardavoidingview/specs/KeyboardAvoidingViewNativeComponent';
import * as ReactNativeFeatureFlags from '../../../src/private/featureflags/ReactNativeFeatureFlags';
import Animated from '../../Animated/Animated';
import LayoutAnimation from '../../LayoutAnimation/LayoutAnimation';
import StyleSheet from '../../StyleSheet/StyleSheet';
import NativeDeviceInfo from '../../Utilities/NativeDeviceInfo';
import Platform from '../../Utilities/Platform';
import {type EventSubscription} from '../../vendor/emitter/EventEmitter';
import AccessibilityInfo from '../AccessibilityInfo/AccessibilityInfo';
import View from '../View/View';
import Keyboard from './Keyboard';
import * as React from 'react';
import {createRef} from 'react';

type KeyboardAvoidingViewPropsCore = Readonly<{
  /**
   * Specify how to react to the presence of the keyboard.
   */
  behavior?: ?('height' | 'position' | 'padding' | 'translate-with-padding'),

  /**
   * The style of the content container (View) when `behavior` is 'position'.
   */
  contentContainerStyle?: ?ViewStyleProp,

  /**
   * Whether the `KeyboardAvoidingView` is enabled.
   *
   * @default `true`
   */
  enabled?: ?boolean,

  /**
   * Follow the keyboard natively. Requires the shared animation backend, and
   * on Android, an edge-to-edge app. Before Android 11, the view animates on
   * its own curve once the keyboard insets change.
   *
   * @default `false`
   */
  experimental_native?: ?boolean,

  /**
   * Distance between the top of the user screen and the React Native view,
   * may be non-zero in some use cases.
   *
   * @default `0`
   */
  keyboardVerticalOffset?: number,
}>;

/** @build-types emit-as-interface Uniwind compatibility */
export type KeyboardAvoidingViewProps = Readonly<{
  ...ViewProps,
  ...KeyboardAvoidingViewPropsCore,
}>;

type KeyboardAvoidingViewState = {
  bottom: number,
};

const AnimatedKeyboardAvoidingViewNativeComponent =
  Animated.createAnimatedComponent(KeyboardAvoidingViewNativeComponent);

let isNativeSupported: ?boolean = null;

function shouldUseNative(props: KeyboardAvoidingViewProps): boolean {
  if (props.experimental_native !== true || props.behavior == null) {
    return false;
  }
  if (isNativeSupported != null) {
    return isNativeSupported;
  }

  isNativeSupported = false;

  if (
    !ReactNativeFeatureFlags.cxxNativeAnimatedEnabled() ||
    // eslint-disable-next-line react-hooks/rules-of-hooks
    !ReactNativeFeatureFlags.useSharedAnimatedBackend()
  ) {
    if (__DEV__) {
      console.warn(
        'KeyboardAvoidingView: `experimental_native` has no effect because ' +
          'the shared animation backend is disabled.',
      );
    }
    return false;
  }

  if (
    Platform.OS === 'android' &&
    NativeDeviceInfo.getConstants().isEdgeToEdge !== true
  ) {
    if (__DEV__) {
      console.warn(
        'KeyboardAvoidingView: `experimental_native` has no effect because ' +
          'the app is not edge-to-edge.',
      );
    }
    return false;
  }

  isNativeSupported = true;
  return true;
}

/**
 * Automatically adjusts its height, position, or bottom padding based on the
 * keyboard height to remain visible while the virtual keyboard is displayed.
 *
 * @see https://reactnative.dev/docs/keyboardavoidingview
 */
class KeyboardAvoidingView extends React.Component<
  KeyboardAvoidingViewProps,
  KeyboardAvoidingViewState,
> {
  _frame: ?ViewLayout = null;
  _keyboardEvent: ?KeyboardEvent = null;
  _subscriptions: Array<EventSubscription> = [];
  viewRef: {current: React.ElementRef<typeof View> | null, ...};
  _initialFrameHeight: number = 0;
  _bottom: number = 0;

  _keyboardInset: Animated.Value = new Animated.Value(0);
  // Yoga reads an infinite `maxHeight` as unset, unlike 0.
  _keyboardMaxHeight: Animated.Value = new Animated.Value(Infinity);
  _keyboardSettledInset: Animated.Value = new Animated.Value(0);
  _keyboardTranslateY: Animated.Node = Animated.multiply(
    this._keyboardInset,
    -1,
  );

  constructor(props: KeyboardAvoidingViewProps) {
    super(props);
    this.state = {bottom: 0};
    this.viewRef = createRef();
  }

  async _relativeKeyboardHeight(
    keyboardFrame: KeyboardMetrics,
  ): Promise<number> {
    const frame = this._frame;
    if (!frame || !keyboardFrame) {
      return 0;
    }

    // On iOS when Prefer Cross-Fade Transitions is enabled, the keyboard position
    // & height is reported differently (0 instead of Y position value matching height of frame)
    if (
      Platform.OS === 'ios' &&
      keyboardFrame.screenY === 0 &&
      (await AccessibilityInfo.prefersCrossFadeTransitions())
    ) {
      return 0;
    }

    const keyboardY =
      keyboardFrame.screenY - (this.props.keyboardVerticalOffset ?? 0);

    if (this.props.behavior === 'height') {
      return Math.max(
        this.state.bottom + frame.y + frame.height - keyboardY,
        0,
      );
    }

    // Calculate the displacement needed for the view such that it
    // no longer overlaps with the keyboard
    return Math.max(frame.y + frame.height - keyboardY, 0);
  }

  _onKeyboardChange = (event: ?KeyboardEvent) => {
    this._keyboardEvent = event;
    // $FlowFixMe[unused-promise]
    this._updateBottomIfNecessary();
  };

  _onKeyboardInsetChange: (...args: ReadonlyArray<unknown>) => void =
    Animated.event(
      [
        {
          nativeEvent: {
            inset: this._keyboardInset,
            maxHeight: this._keyboardMaxHeight,
            settledInset: this._keyboardSettledInset,
          },
        },
      ],
      {useNativeDriver: true},
    );

  _onKeyboardHide = (event: ?KeyboardEvent) => {
    this._keyboardEvent = null;
    // $FlowFixMe[unused-promise]
    this._updateBottomIfNecessary();
  };

  _onLayout = async (event: ViewLayoutEvent) => {
    event.persist();

    const oldFrame = this._frame;
    this._frame = event.nativeEvent.layout;
    if (!this._initialFrameHeight) {
      // save the initial frame height, before the keyboard is visible
      this._initialFrameHeight = this._frame.height;
    }

    // update bottom height for the first time or when the height is changed
    if (!oldFrame || oldFrame.height !== this._frame.height) {
      await this._updateBottomIfNecessary();
    }

    if (this.props.onLayout) {
      this.props.onLayout(event);
    }
  };

  // Avoid unnecessary renders if the KeyboardAvoidingView is disabled.
  _setBottom = (value: number) => {
    const enabled = this.props.enabled ?? true;
    this._bottom = value;
    if (enabled) {
      this.setState({bottom: value});
    }
  };

  _updateBottomIfNecessary = async () => {
    if (shouldUseNative(this.props)) {
      return;
    }

    if (this._keyboardEvent == null) {
      this._setBottom(0);
      return;
    }

    const {duration, easing, endCoordinates} = this._keyboardEvent;
    const height = await this._relativeKeyboardHeight(endCoordinates);

    if (this._bottom === height) {
      return;
    }

    this._setBottom(height);

    const enabled = this.props.enabled ?? true;
    if (enabled && duration && easing) {
      LayoutAnimation.configureNext({
        // We have to pass the duration equal to minimal accepted duration defined here: RCTLayoutAnimation.m
        duration: duration > 10 ? duration : 10,
        update: {
          duration: duration > 10 ? duration : 10,
          type: LayoutAnimation.Types[easing] || 'keyboard',
        },
      });
    }
  };

  componentDidUpdate(
    _: KeyboardAvoidingViewProps,
    prevState: KeyboardAvoidingViewState,
  ): void {
    const enabled = this.props.enabled ?? true;
    if (enabled && this._bottom !== prevState.bottom) {
      this.setState({bottom: this._bottom});
    }
    this._updateSubscriptions();
  }

  componentDidMount(): void {
    if (!Keyboard.isVisible()) {
      this._keyboardEvent = null;
      this._setBottom(0);
    }
    this._updateSubscriptions();
  }

  _updateSubscriptions(): void {
    const shouldSubscribe = !shouldUseNative(this.props);

    if (shouldSubscribe === this._subscriptions.length > 0) {
      return;
    }

    if (!shouldSubscribe) {
      this._subscriptions.forEach(subscription => {
        subscription.remove();
      });

      this._subscriptions = [];
      // The last event goes stale while unsubscribed.
      this._keyboardEvent = null;

      if (this._bottom !== 0) {
        this._setBottom(0);
      }

      return;
    }

    if (Platform.OS === 'ios') {
      this._subscriptions = [
        // When undocked, split or floating, iOS will emit
        // UIKeyboardWillHideNotification notification.
        // UIKeyboardWillChangeFrameNotification will be emitted before
        // UIKeyboardWillHideNotification, so we need to listen to
        // keyboardWillHide and keyboardWillShow instead of
        // keyboardWillChangeFrame.
        Keyboard.addListener('keyboardWillHide', this._onKeyboardHide),
        Keyboard.addListener('keyboardWillShow', this._onKeyboardChange),
      ];
    } else {
      this._subscriptions = [
        Keyboard.addListener('keyboardDidHide', this._onKeyboardHide),
        Keyboard.addListener('keyboardDidShow', this._onKeyboardChange),
      ];
    }
  }

  componentWillUnmount(): void {
    this._subscriptions.forEach(subscription => {
      subscription.remove();
    });
  }

  render(): React.Node {
    const {
      behavior,
      children,
      contentContainerStyle,
      enabled = true,
      experimental_native,
      keyboardVerticalOffset = 0,
      style,
      onLayout,
      ...props
    } = this.props;

    if (shouldUseNative(this.props)) {
      return (
        <AnimatedKeyboardAvoidingViewNativeComponent
          ref={this.viewRef}
          enabled={enabled === true}
          keyboardVerticalOffset={keyboardVerticalOffset}
          onKeyboardInsetChange={this._onKeyboardInsetChange}
          onLayout={onLayout}
          pointerEvents={
            behavior === 'translate-with-padding' ? 'box-none' : undefined
          }
          style={[
            style,
            behavior === 'height' && {maxHeight: this._keyboardMaxHeight},
            behavior === 'padding' && {paddingBottom: this._keyboardInset},
            behavior === 'translate-with-padding' && {
              paddingTop: this._keyboardSettledInset,
              transform: [{translateY: this._keyboardTranslateY}],
            },
          ]}
          {...props}>
          {behavior === 'position' ? (
            <Animated.View
              pointerEvents="box-none"
              style={[contentContainerStyle, {bottom: this._keyboardInset}]}>
              {children}
            </Animated.View>
          ) : (
            children
          )}
        </AnimatedKeyboardAvoidingViewNativeComponent>
      );
    }

    const bottomHeight = enabled === true ? this.state.bottom : 0;
    switch (behavior) {
      case 'height':
        let heightStyle;
        if (this._frame != null && this.state.bottom > 0) {
          // Note that we only apply a height change when there is keyboard present,
          // i.e. this.state.bottom is greater than 0. If we remove that condition,
          // this.frame.height will never go back to its original value.
          // When height changes, we need to disable flex.
          heightStyle = {
            height: this._initialFrameHeight - bottomHeight,
            flex: 0,
          };
        }
        return (
          <View
            ref={this.viewRef}
            style={StyleSheet.compose(style, heightStyle)}
            onLayout={this._onLayout}
            {...props}>
            {children}
          </View>
        );

      case 'position':
        return (
          <View
            ref={this.viewRef}
            style={style}
            onLayout={this._onLayout}
            {...props}>
            <View
              style={StyleSheet.compose(contentContainerStyle, {
                bottom: bottomHeight,
              })}>
              {children}
            </View>
          </View>
        );

      case 'padding':
      case 'translate-with-padding':
        return (
          <View
            ref={this.viewRef}
            style={StyleSheet.compose(style, {paddingBottom: bottomHeight})}
            onLayout={this._onLayout}
            {...props}>
            {children}
          </View>
        );

      default:
        return (
          <View
            ref={this.viewRef}
            onLayout={this._onLayout}
            style={style}
            {...props}>
            {children}
          </View>
        );
    }
  }
}

export type KeyboardAvoidingViewInstance = KeyboardAvoidingView;

export default KeyboardAvoidingView;
