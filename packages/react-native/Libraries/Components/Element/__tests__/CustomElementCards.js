/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @format
 */

import type {HostComponent} from '../../../../src/private/types/HostComponent';
import type {ViewStyleProp} from '../../../StyleSheet/StyleSheet';
import type {ViewProps} from '../../View/ViewPropTypes';
import type {ElementProps} from '../ElementNativeComponent';

import * as NativeComponentRegistry from '../../../NativeComponent/NativeComponentRegistry';
import StyleSheet from '../../../StyleSheet/StyleSheet';
import View from '../../View/View';
import ViewNativeComponent from '../../View/ViewNativeComponent';
import ElementNativeComponent from '../ElementNativeComponent';
import * as React from 'react';

// The ways a library can define a `card` element whose `variant` prop selects
// its padding, background color, border radius and border. Every way renders
// the same host props and layout; all but the `View` baselines report `card`
// as the tag name.

export type CardVariant = 'outlined' | 'filled';

export type CardMethod = Readonly<{
  name: string,
  renderCard: (variant: CardVariant, testID: string, key: number) => React.Node,
}>;

export type CardStyle = Readonly<{
  padding: number,
  backgroundColor: string | number,
  borderRadius: number,
  borderWidth: number,
  borderColor: string | number,
}>;

type CardProps = Readonly<{
  variant: CardVariant,
  testID?: ?string,
  style?: ?ViewStyleProp,
}>;

// The values `FantomCardElement` in Fantom's tester sets in C++
export const variantStyles: Readonly<{
  outlined: CardStyle,
  filled: CardStyle,
}> = StyleSheet.create({
  outlined: {
    padding: 12,
    backgroundColor: '#ffffff',
    borderRadius: 8,
    borderWidth: 1,
    borderColor: '#d0d7de',
  },
  filled: {
    padding: 16,
    backgroundColor: '#eef2f6',
    borderRadius: 12,
    borderWidth: 2,
    borderColor: '#8c959f',
  },
});

// The same styles with colors as 0xRRGGBBAA numbers, which `processColor`
// takes without parsing a string
const numericColorVariantStyles = StyleSheet.create({
  outlined: {
    ...variantStyles.outlined,
    backgroundColor: 0xffffffff,
    borderColor: 0xd0d7deff,
  },
  filled: {
    ...variantStyles.filled,
    backgroundColor: 0xeef2f6ff,
    borderColor: 0x8c959fff,
  },
});

function ElementCard({variant, testID}: CardProps): React.Node {
  return (
    <ElementNativeComponent
      nodeName="card"
      style={variantStyles[variant]}
      testID={testID}
    />
  );
}

function ElementCardWithStyle({variant, testID, style}: CardProps): React.Node {
  return (
    <ElementNativeComponent
      nodeName="card"
      style={[variantStyles[variant], style]}
      testID={testID}
    />
  );
}

type FantomCardElementProps = Readonly<{
  ...ElementProps,
  variant?: ?CardVariant,
}>;

const FantomCardElement: HostComponent<FantomCardElementProps> =
  NativeComponentRegistry.get<FantomCardElementProps>(
    'FantomCardElement',
    () => ({
      uiViewClassName: 'FantomCardElement',
      validAttributes: {
        nodeName: true,
        variant: true,
      },
    }),
  );

const CardHostComponent: HostComponent<ViewProps> =
  NativeComponentRegistry.get<ViewProps>(
    'card',
    () => ({uiViewClassName: 'RCTView', validAttributes: {}}),
    {tagName: 'card'},
  );

function TaggedCard({variant, testID}: CardProps): React.Node {
  return <CardHostComponent style={variantStyles[variant]} testID={testID} />;
}

export const cardMethods: ReadonlyArray<CardMethod> = [
  {
    name: 'View',
    renderCard: (variant, testID, key) => (
      <View key={key} style={variantStyles[variant]} testID={testID} />
    ),
  },
  {
    name: 'ViewNativeComponent',
    renderCard: (variant, testID, key) => (
      <ViewNativeComponent
        key={key}
        style={variantStyles[variant]}
        testID={testID}
      />
    ),
  },
  {
    name: 'B: element',
    renderCard: (variant, testID, key) => (
      <ElementNativeComponent
        key={key}
        nodeName="card"
        style={variantStyles[variant]}
        testID={testID}
      />
    ),
  },
  {
    name: 'B2: element, colors as numbers',
    renderCard: (variant, testID, key) => (
      <ElementNativeComponent
        key={key}
        nodeName="card"
        style={numericColorVariantStyles[variant]}
        testID={testID}
      />
    ),
  },
  {
    name: 'A: JS component',
    renderCard: (variant, testID, key) => (
      <ElementCard key={key} variant={variant} testID={testID} />
    ),
  },
  {
    name: 'A2: JS component, style array',
    renderCard: (variant, testID, key) => (
      <ElementCardWithStyle key={key} variant={variant} testID={testID} />
    ),
  },
  {
    name: 'C: C++ component',
    renderCard: (variant, testID, key) => (
      <FantomCardElement
        key={key}
        nodeName="card"
        variant={variant}
        testID={testID}
      />
    ),
  },
  {
    name: 'C2: C++ component, tag name in C++',
    renderCard: (variant, testID, key) => (
      <FantomCardElement key={key} variant={variant} testID={testID} />
    ),
  },
  {
    name: 'D: tagged RCTView, JS component',
    renderCard: (variant, testID, key) => (
      <TaggedCard key={key} variant={variant} testID={testID} />
    ),
  },
];

export function renderCards(
  method: CardMethod,
  variant: CardVariant,
  testIDs: ReadonlyArray<string>,
): React.MixedElement {
  const cards = new Array<React.Node>(testIDs.length);
  for (let i = 0; i < testIDs.length; i++) {
    cards[i] = method.renderCard(variant, testIDs[i], i);
  }
  return <ViewNativeComponent>{cards}</ViewNativeComponent>;
}
