/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @format
 */

import type {HostInstance} from '../../src/private/types/HostInstance';
import type {TextStyleProp} from '../StyleSheet/StyleSheet';
import type {TextStyle} from '../StyleSheet/StyleSheetTypes';
import type {
  GestureResponderEvent,
  TextLayoutLine,
} from '../Types/CoreEventTypes';
import type {NativeTextProps} from './TextNativeComponent';
import type {PressRetentionOffset, TextProps} from './TextProps';

import {getNativeElementReference} from '../../src/private/webapis/dom/nodes/internals/NodeInternals';
import NativeDOM from '../../src/private/webapis/dom/nodes/specs/NativeDOM';
import * as PressabilityDebug from '../Pressability/PressabilityDebug';
import usePressability from '../Pressability/usePressability';
import processColor from '../StyleSheet/processColor';
import StyleSheet from '../StyleSheet/StyleSheet';
import Platform from '../Utilities/Platform';
import TextAncestorContext from './TextAncestorContext';
import {
  NativeSelectableText,
  NativeText,
  NativeVirtualText,
} from './TextNativeComponent';
import * as React from 'react';
import {useContext, useMemo, useState} from 'react';

/**
 * The methods `Text` adds to the instance of a `<Text>` that is not nested in
 * another `<Text>`.
 */
interface TextInstanceMethods {
  /**
   * The text's last layout, read synchronously (for example in a layout
   * effect), so it is available before the `onTextLayout` event. It has the
   * shape of that event's `nativeEvent`: `lines` holds the lines
   * `onTextLayout` reports for that layout, with the same platform-specific
   * `text`: it need not equal the painted text, and a truncated line does not
   * end with an ellipsis on every platform. The text needs an `onTextLayout`
   * handler; otherwise, and while new content has not been laid out (for
   * example while the text is hidden), `lines` is empty.
   *
   * Only the instance of a `<Text>` that is not nested in another `<Text>`,
   * and is passed a `ref`, has this method.
   */
  getTextLayout?: () => TextLayout;
}

type TextLayout = Readonly<{lines: ReadonlyArray<TextLayoutLine>}>;

export type TextInstance = HostInstance & TextInstanceMethods;

export type {TextProps} from './TextProps';

/**
 * A React component for displaying text. `Text` supports nesting, styling,
 * and touch handling.
 *
 * `Text` uses text layout instead of flexbox — elements inside wrap at end of
 * line rather than being positioned as rectangles.
 *
 * @see https://reactnative.dev/docs/text
 */
const TextImpl: component(
  ref?: React.RefSetter<TextInstance>,
  ...props: TextProps
) = (props: {...TextProps, ref?: React.RefSetter<TextInstance>}) => {
  const hasTextAncestor = useContext(TextAncestorContext);

  // Fast path: no prop that `Text` must remove, remap, or process is set, so
  // the props are forwarded with one copy. The checks must match what the
  // full path below removes from the props, so both paths render the same.
  if (
    props.onPress == null &&
    props.onLongPress == null &&
    props.onStartShouldSetResponder == null &&
    props.onPressIn === undefined &&
    props.onPressOut === undefined &&
    props.onResponderGrant === undefined &&
    props.onResponderMove === undefined &&
    props.onResponderRelease === undefined &&
    props.onResponderTerminate === undefined &&
    props.onResponderTerminationRequest === undefined &&
    props.pressRetentionOffset === undefined &&
    props.suppressHighlighting === undefined &&
    props['aria-busy'] === undefined &&
    props['aria-checked'] === undefined &&
    props['aria-disabled'] === undefined &&
    props['aria-expanded'] === undefined &&
    props['aria-hidden'] === undefined &&
    props['aria-label'] === undefined &&
    props['aria-live'] === undefined &&
    props['aria-selected'] === undefined &&
    props.accessibilityState === undefined &&
    props.disabled === undefined &&
    props.id === undefined &&
    props.selectionColor === undefined &&
    props.selectable === undefined &&
    (props.numberOfLines == null || props.numberOfLines >= 0)
  ) {
    let _style: ?TextStyleProp = props.style;
    let _selectable: ?boolean;

    const styleResult = getTextStyleOverrides(_style);
    if (styleResult != null) {
      _selectable = styleResult.selectable;
      if (styleResult.overrides != null) {
        _style = [_style, styleResult.overrides];
      }
    }

    _style = applyDefaultOverflowHidden(_style);

    // `props.selectable` and `props.selectionColor` are undefined here:
    // `selectable={_selectable}` only sets a value that comes from
    // `userSelect`, and `selectionColor={undefined}` only changes the type of
    // the prop to the native one.
    if (hasTextAncestor) {
      // The full path removes these props from a nested `Text`.
      if (
        props.accessible === undefined &&
        props.allowFontScaling === undefined &&
        props.ellipsizeMode === undefined
      ) {
        return (
          <NativeVirtualText
            {...props}
            selectable={_selectable}
            selectionColor={undefined}
            style={_style}
          />
        );
      }
    } else {
      const _accessible =
        Platform.OS === 'ios'
          ? props.accessible !== false
          : Platform.OS === 'android'
            ? (props.accessible ?? false)
            : props.accessible;
      const NativeTextComponent =
        _selectable === true ? NativeSelectableText : NativeText;

      return wrapWithTextAncestorContext(
        props.children,
        <NativeTextComponent
          {...props}
          accessible={_accessible}
          allowFontScaling={props.allowFontScaling !== false}
          ellipsizeMode={props.ellipsizeMode ?? 'tail'}
          ref={getTextRef(props.ref)}
          selectable={_selectable}
          selectionColor={undefined}
          style={_style}
        />,
      );
    }
  }

  const {
    ref: forwardedRef,
    accessible,
    accessibilityLabel,
    accessibilityRole,
    accessibilityState,
    allowFontScaling,
    'aria-busy': ariaBusy,
    'aria-checked': ariaChecked,
    'aria-disabled': ariaDisabled,
    'aria-expanded': ariaExpanded,
    'aria-hidden': ariaHidden,
    'aria-label': ariaLabel,
    'aria-live': ariaLive,
    'aria-selected': ariaSelected,
    children,
    ellipsizeMode,
    disabled,
    id,
    nativeID,
    numberOfLines,
    onLongPress,
    onPress,
    onPressIn,
    onPressOut,
    onResponderGrant,
    onResponderMove,
    onResponderRelease,
    onResponderTerminate,
    onResponderTerminationRequest,
    onStartShouldSetResponder,
    pressRetentionOffset,
    role,
    selectable,
    selectionColor,
    suppressHighlighting,
    style,
    ...restProps
  } = props;
  const processedProps = restProps as {
    ...NativeTextProps,
  };
  const _accessibilityLabel = ariaLabel ?? accessibilityLabel;
  const _accessibilityStateDisabled =
    ariaDisabled ?? accessibilityState?.disabled;
  const _disabled = disabled ?? _accessibilityStateDisabled;

  // If the disabled prop and accessibilityState.disabled are out of sync but not both in
  // falsy states we need to update the accessibilityState object to use the disabled prop.
  const needsAccessibilityStateDisabledUpdate =
    _disabled !== _accessibilityStateDisabled &&
    ((_disabled != null && _disabled !== false) ||
      (_accessibilityStateDisabled != null &&
        _accessibilityStateDisabled !== false));

  let _accessibilityState: ?TextProps['accessibilityState'] =
    accessibilityState;
  if (
    needsAccessibilityStateDisabledUpdate ||
    ariaBusy != null ||
    ariaChecked != null ||
    ariaDisabled != null ||
    ariaExpanded != null ||
    ariaSelected != null
  ) {
    if (_accessibilityState != null) {
      _accessibilityState = {
        busy: ariaBusy ?? _accessibilityState.busy,
        checked: ariaChecked ?? _accessibilityState.checked,
        disabled: _disabled,
        expanded: ariaExpanded ?? _accessibilityState.expanded,
        selected: ariaSelected ?? _accessibilityState.selected,
      };
    } else {
      _accessibilityState = {
        busy: ariaBusy,
        checked: ariaChecked,
        disabled: _disabled,
        expanded: ariaExpanded,
        selected: ariaSelected,
      };
    }
  }

  if (ariaHidden !== undefined) {
    processedProps.accessibilityElementsHidden = ariaHidden;
    if (ariaHidden === true) {
      processedProps.importantForAccessibility = 'no-hide-descendants';
    }
  }

  if (ariaLive !== undefined) {
    processedProps.accessibilityLiveRegion =
      ariaLive === 'off' ? 'none' : ariaLive;
  }

  const _accessible =
    Platform.OS === 'ios'
      ? accessible !== false
      : Platform.OS === 'android'
        ? accessible == null
          ? onPress != null || onLongPress != null
          : accessible
        : accessible;

  const isPressable =
    (onPress != null ||
      onLongPress != null ||
      onStartShouldSetResponder != null) &&
    _disabled !== true;

  const shouldUseLinkRole =
    isPressable && accessibilityRole == null && role == null;

  const _accessibilityRole =
    accessibilityRole ?? (shouldUseLinkRole ? 'link' : undefined);

  const _role = shouldUseLinkRole ? undefined : role;

  // TODO: Move this processing to the view configuration.
  const _selectionColor =
    selectionColor != null ? processColor(selectionColor) : undefined;

  let _style = style;

  let _numberOfLines = numberOfLines;
  if (_numberOfLines != null && !(_numberOfLines >= 0)) {
    if (__DEV__) {
      console.error(
        `'numberOfLines' in <Text> must be a non-negative number, received: ${_numberOfLines}. The value will be set to 0.`,
      );
    }
    _numberOfLines = 0;
  }

  let _selectable = selectable;

  const styleResult = getTextStyleOverrides(_style);
  if (styleResult != null) {
    if (styleResult.hasUserSelect) {
      _selectable = styleResult.selectable;
    }
    if (styleResult.overrides != null) {
      _style = [_style, styleResult.overrides];
    }
  }

  _style = applyDefaultOverflowHidden(_style);

  const _nativeID = id ?? nativeID;

  if (_accessibilityLabel !== undefined) {
    processedProps.accessibilityLabel = _accessibilityLabel;
  }
  if (_accessibilityRole !== undefined) {
    processedProps.accessibilityRole = _accessibilityRole;
  }
  if (_accessibilityState !== undefined) {
    processedProps.accessibilityState = _accessibilityState;
  }
  if (_nativeID !== undefined) {
    processedProps.nativeID = _nativeID;
  }
  if (_numberOfLines !== undefined) {
    processedProps.numberOfLines = _numberOfLines;
  }
  if (_selectable !== undefined) {
    processedProps.selectable = _selectable;
  }
  if (_style !== undefined) {
    processedProps.style = _style;
  }
  if (_selectionColor !== undefined) {
    processedProps.selectionColor = _selectionColor;
  }
  if (_role !== undefined) {
    processedProps.role = _role;
  }

  let textPressabilityProps: ?TextPressabilityProps;
  if (isPressable) {
    textPressabilityProps = {
      onLongPress,
      onPress,
      onPressIn,
      onPressOut,
      onResponderGrant,
      onResponderMove,
      onResponderRelease,
      onResponderTerminate,
      onResponderTerminationRequest,
      onStartShouldSetResponder,
      pressRetentionOffset,
      suppressHighlighting,
    };
  }

  if (hasTextAncestor) {
    processedProps.disabled = disabled;
    processedProps.children = children;
    if (isPressable) {
      return (
        <PressableVirtualText
          ref={forwardedRef}
          textProps={processedProps}
          textPressabilityProps={textPressabilityProps ?? {}}
        />
      );
    }
    return <NativeVirtualText {...processedProps} ref={forwardedRef} />;
  }

  let nativeText = null;

  processedProps.accessible = _accessible;
  processedProps.allowFontScaling = allowFontScaling !== false;
  processedProps.disabled = _disabled;
  processedProps.ellipsizeMode = ellipsizeMode ?? 'tail';
  processedProps.children = children;

  if (isPressable) {
    nativeText = (
      <PressableText
        ref={getTextRef(forwardedRef)}
        selectable={_selectable}
        textProps={processedProps}
        textPressabilityProps={textPressabilityProps ?? {}}
      />
    );
  } else {
    nativeText =
      _selectable === true ? (
        <NativeSelectableText
          {...processedProps}
          ref={getTextRef(forwardedRef)}
        />
      ) : (
        <NativeText {...processedProps} ref={getTextRef(forwardedRef)} />
      );
  }

  return wrapWithTextAncestorContext(children, nativeText);
};

TextImpl.displayName = 'Text';

function getTextLayout(this: HostInstance): TextLayout {
  const node = getNativeElementReference(this);
  if (node == null || NativeDOM == null || NativeDOM.getTextLayout == null) {
    return {lines: []};
  }
  return NativeDOM.getTextLayout(node);
}

function addTextInstanceMethods(instance: TextInstance): void {
  // $FlowFixMe[incompatible-use] - Text adds this method to its host instance.
  instance.getTextLayout = getTextLayout;
}

// One ref per forwarded ref, kept across renders, so a `<Text>` without a ref
// does no work for it.
const textRefs: WeakMap<
  NonNullable<React.RefSetter<TextInstance>>,
  (instance: TextInstance | null) => () => void,
> = new WeakMap();

/**
 * The ref for a `<Text>` that is not nested in another `<Text>`: it adds the
 * instance methods before the forwarded ref gets the instance.
 */
function getTextRef(
  forwardedRef: ?React.RefSetter<TextInstance>,
): ?React.RefSetter<TextInstance> {
  if (forwardedRef == null) {
    return undefined;
  }
  let textRef = textRefs.get(forwardedRef);
  if (textRef == null) {
    textRef = createTextRef(forwardedRef);
    textRefs.set(forwardedRef, textRef);
  }
  return textRef;
}

function createTextRef(
  forwardedRef: NonNullable<React.RefSetter<TextInstance>>,
): (instance: TextInstance | null) => () => void {
  return instance => {
    if (instance != null) {
      addTextInstanceMethods(instance);
    }
    if (typeof forwardedRef === 'function') {
      const cleanup = forwardedRef(instance);
      return typeof cleanup === 'function'
        ? cleanup
        : () => {
            forwardedRef(null);
          };
    }
    forwardedRef.current = instance;
    return () => {
      forwardedRef.current = null;
    };
  };
}

type TextPressabilityProps = Readonly<{
  onLongPress?: ?(event: GestureResponderEvent) => unknown,
  onPress?: ?(event: GestureResponderEvent) => unknown,
  onPressIn?: ?(event: GestureResponderEvent) => unknown,
  onPressOut?: ?(event: GestureResponderEvent) => unknown,
  onResponderGrant?: ?(event: GestureResponderEvent) => void,
  onResponderMove?: ?(event: GestureResponderEvent) => void,
  onResponderRelease?: ?(event: GestureResponderEvent) => void,
  onResponderTerminate?: ?(event: GestureResponderEvent) => void,
  onResponderTerminationRequest?: ?() => boolean,
  onStartShouldSetResponder?: ?() => boolean,
  pressRetentionOffset?: ?PressRetentionOffset,
  suppressHighlighting?: ?boolean,
}>;

/**
 * Hook that handles setting up Pressability of Text components.
 *
 * NOTE: This hook is relatively expensive so it should only be used absolutely necessary.
 */
function useTextPressability({
  onLongPress,
  onPress,
  onPressIn,
  onPressOut,
  onResponderGrant,
  onResponderMove,
  onResponderRelease,
  onResponderTerminate,
  onResponderTerminationRequest,
  onStartShouldSetResponder,
  pressRetentionOffset,
  suppressHighlighting,
}: TextPressabilityProps) {
  const [isHighlighted, setHighlighted] = useState(false);

  // Setup pressability config and wrap callbacks needs to track the highlight state.
  const config = useMemo(() => {
    let _onPressIn = onPressIn;
    let _onPressOut = onPressOut;

    // Updating isHighlighted causes unnecessary re-renders for platforms that don't use it
    // in the best case, and cause issues with text selection in the worst case. Forcing
    // the isHighlighted prop to false on all platforms except iOS.
    if (Platform.OS === 'ios') {
      _onPressIn = (event: GestureResponderEvent) => {
        setHighlighted(suppressHighlighting == null || !suppressHighlighting);
        onPressIn?.(event);
      };

      _onPressOut = (event: GestureResponderEvent) => {
        setHighlighted(false);
        onPressOut?.(event);
      };
    }

    return {
      disabled: false,
      pressRectOffset: pressRetentionOffset,
      onLongPress,
      onPress,
      onPressIn: _onPressIn,
      onPressOut: _onPressOut,
    };
  }, [
    pressRetentionOffset,
    onLongPress,
    onPress,
    onPressIn,
    onPressOut,
    suppressHighlighting,
  ]);

  // Init the pressability class
  const eventHandlers = usePressability(config);

  // Create NativeText event handlers which proxy events to pressability
  const eventHandlersForText = useMemo(
    () =>
      eventHandlers == null
        ? null
        : {
            onResponderGrant(event: GestureResponderEvent) {
              eventHandlers.onResponderGrant(event);
              if (onResponderGrant != null) {
                onResponderGrant(event);
              }
            },
            onResponderMove(event: GestureResponderEvent) {
              eventHandlers.onResponderMove(event);
              if (onResponderMove != null) {
                onResponderMove(event);
              }
            },
            onResponderRelease(event: GestureResponderEvent) {
              eventHandlers.onResponderRelease(event);
              if (onResponderRelease != null) {
                onResponderRelease(event);
              }
            },
            onResponderTerminate(event: GestureResponderEvent) {
              eventHandlers.onResponderTerminate(event);
              if (onResponderTerminate != null) {
                onResponderTerminate(event);
              }
            },
            onClick: eventHandlers.onClick,
            onResponderTerminationRequest:
              onResponderTerminationRequest != null
                ? onResponderTerminationRequest
                : eventHandlers.onResponderTerminationRequest,
            onStartShouldSetResponder:
              onStartShouldSetResponder != null
                ? onStartShouldSetResponder
                : eventHandlers.onStartShouldSetResponder,
          },
    [
      eventHandlers,
      onResponderGrant,
      onResponderMove,
      onResponderRelease,
      onResponderTerminate,
      onResponderTerminationRequest,
      onStartShouldSetResponder,
    ],
  );

  // Return the highlight state and NativeText event handlers
  return useMemo(
    () => [isHighlighted, eventHandlersForText],
    [isHighlighted, eventHandlersForText],
  );
}

function usePressabilityDebugStyleDev(
  style: ?TextStyleProp,
  onPress: ?(event: GestureResponderEvent) => unknown,
): ?TextStyleProp {
  const isDebugEnabled = PressabilityDebug.useIsEnabled();
  return isDebugEnabled && onPress != null
    ? [style, {color: 'magenta'}]
    : style;
}

/**
 * Colors pressable text when press targets are shown by the Inspector.
 * Outside of `__DEV__` it returns the style unchanged and uses no hooks.
 */
const usePressabilityDebugStyle: typeof usePressabilityDebugStyleDev = __DEV__
  ? usePressabilityDebugStyleDev
  : style => style;

/**
 * Wrap the NativeVirtualText component and initialize pressability.
 *
 * This logic is split out from the main Text component to enable the more
 * expensive pressability logic to be only initialized when needed.
 */
component PressableVirtualText(
  ref?: React.RefSetter<TextInstance>,
  textProps: NativeTextProps,
  textPressabilityProps: TextPressabilityProps,
) {
  const [isHighlighted, eventHandlersForText] = useTextPressability(
    textPressabilityProps,
  );
  const style = usePressabilityDebugStyle(
    textProps.style,
    textPressabilityProps.onPress,
  );

  return (
    <NativeVirtualText
      {...textProps}
      style={style}
      {...eventHandlersForText}
      isHighlighted={isHighlighted}
      isPressable={true}
      ref={ref}
    />
  );
}

/**
 * Wrap a NativeText component and initialize pressability.
 *
 * This logic is split out from the main Text component to enable the more
 * expensive pressability logic to be only initialized when needed.
 */
component PressableText(
  ref?: React.RefSetter<TextInstance>,
  selectable?: ?boolean,
  textProps: NativeTextProps,
  textPressabilityProps: TextPressabilityProps,
) {
  const [isHighlighted, eventHandlersForText] = useTextPressability(
    textPressabilityProps,
  );

  const style = usePressabilityDebugStyle(
    textProps.style,
    textPressabilityProps.onPress,
  );

  const NativeComponent =
    selectable === true ? NativeSelectableText : NativeText;

  return (
    <NativeComponent
      {...textProps}
      style={style}
      {...eventHandlersForText}
      isHighlighted={isHighlighted}
      isPressable={true}
      ref={ref}
    />
  );
}

const userSelectToSelectableMap = {
  auto: true,
  text: true,
  none: false,
  contain: true,
  all: true,
};

const verticalAlignToTextAlignVerticalMap = {
  auto: 'auto',
  top: 'top',
  bottom: 'bottom',
  middle: 'center',
} as const;

const styles = StyleSheet.create({
  // Native components have historically acted like overflow: 'hidden'. We set
  // this, as part of the default style, to let client differentiate with
  // overflow: 'visible'.
  default: {
    overflow: 'hidden',
  },
});

const defaultOverflowStyleCache: WeakMap<
  {...},
  ReadonlyArray<TextStyleProp>,
> = new WeakMap();

function applyDefaultOverflowHidden(style: ?TextStyleProp): TextStyleProp {
  if (style == null || style === false) {
    return styles.default;
  }
  if (typeof style === 'object' && !Array.isArray(style)) {
    let cached = defaultOverflowStyleCache.get(style);
    if (cached === undefined) {
      cached = [styles.default, style];
      defaultOverflowStyleCache.set(style, cached);
    }
    return cached;
  }
  return [styles.default, style];
}

type StyleScanState = {
  fontWeight: unknown,
  userSelect: unknown,
  verticalAlign: unknown,
};

const styleScanScratch: StyleScanState = {
  fontWeight: undefined,
  userSelect: undefined,
  verticalAlign: undefined,
};

function scanTextStyleArray(
  style: ReadonlyArray<TextStyleProp>,
  state: StyleScanState,
): void {
  for (let i = 0; i < style.length; i++) {
    const item = style[i];
    if (item == null || typeof item !== 'object') {
      continue;
    }
    if (Array.isArray(item)) {
      scanTextStyleArray(item, state);
    } else {
      const obj = item as TextStyle;
      if ('fontWeight' in obj) {
        state.fontWeight = obj.fontWeight;
      }
      if ('userSelect' in obj) {
        state.userSelect = obj.userSelect;
      }
      if ('verticalAlign' in obj) {
        state.verticalAlign = obj.verticalAlign;
      }
    }
  }
}

function getTextStyleOverrides(style: ?TextStyleProp): ?{
  overrides: ?{...TextStyle},
  hasUserSelect: boolean,
  selectable: ?boolean,
} {
  if (style == null || typeof style !== 'object') {
    return null;
  }

  let fontWeight: unknown;
  let userSelect: unknown;
  let verticalAlign: unknown;

  if (Array.isArray(style)) {
    styleScanScratch.fontWeight = undefined;
    styleScanScratch.userSelect = undefined;
    styleScanScratch.verticalAlign = undefined;
    scanTextStyleArray(style, styleScanScratch);
    fontWeight = styleScanScratch.fontWeight;
    userSelect = styleScanScratch.userSelect;
    verticalAlign = styleScanScratch.verticalAlign;
  } else {
    const obj = style as TextStyle;
    fontWeight = obj.fontWeight;
    userSelect = obj.userSelect;
    verticalAlign = obj.verticalAlign;
  }

  if (
    typeof fontWeight !== 'number' &&
    userSelect == null &&
    verticalAlign == null
  ) {
    return null;
  }

  let overrides: ?{...TextStyle} = null;
  let selectable: ?boolean;

  if (typeof fontWeight === 'number') {
    overrides = {} as {...TextStyle};
    // $FlowFixMe[incompatible-type]
    overrides.fontWeight = String(fontWeight) as TextStyle['fontWeight'];
  }

  if (userSelect != null) {
    // $FlowFixMe[invalid-computed-prop]
    selectable = userSelectToSelectableMap[userSelect];
    overrides = overrides || ({} as {...TextStyle});
    overrides.userSelect = undefined;
  }

  if (verticalAlign != null) {
    overrides = overrides || ({} as {...TextStyle});
    overrides.textAlignVertical =
      // $FlowFixMe[invalid-computed-prop]
      verticalAlignToTextAlignVerticalMap[verticalAlign];
    overrides.verticalAlign = undefined;
  }

  return {overrides, hasUserSelect: userSelect != null, selectable};
}

function wrapWithTextAncestorContext(
  children: React.Node,
  nativeText: React.MixedElement,
): React.MixedElement {
  if (children == null) {
    return nativeText;
  }

  // If the children do not contain a JSX element it would not be possible to have a
  // nested `Text` component so we can skip adding the `TextAncestorContext` context wrapper
  // which has a performance overhead. Since we do this for performance reasons we need
  // to keep the check simple to avoid regressing overall perf. For this reason the
  // `children.length` constant is set to `3`, this should be a reasonable tradeoff
  // to capture the majority of `Text` uses but also not make this check too expensive.
  if (Array.isArray(children) && children.length <= 3) {
    let hasNonTextChild = false;
    for (let child of children) {
      if (child != null && typeof child === 'object') {
        hasNonTextChild = true;
        break;
      }
    }
    if (!hasNonTextChild) {
      return nativeText;
    }
  } else if (typeof children !== 'object') {
    return nativeText;
  }

  return <TextAncestorContext value={true}>{nativeText}</TextAncestorContext>;
}

export default TextImpl;
