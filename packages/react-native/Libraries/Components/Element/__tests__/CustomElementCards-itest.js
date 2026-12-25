/**
 * Copyright (c) Meta Platforms, Inc. and affiliates.
 *
 * This source code is licensed under the MIT license found in the
 * LICENSE file in the root directory of this source tree.
 *
 * @flow strict-local
 * @format
 * @fantom_flags enableCppPropsIteratorSetter:*
 */

import '@react-native/fantom/src/setUpDefaultReactNativeEnvironment';

import type {CardMethod, CardStyle, CardVariant} from './CustomElementCards';

import {getFabricUIManager} from '../../../ReactNative/FabricUIManager';
import processColor from '../../../StyleSheet/processColor';
import ViewNativeComponent from '../../View/ViewNativeComponent';
import {cardMethods, renderCards, variantStyles} from './CustomElementCards';
import * as Fantom from '@react-native/fantom';
import nullthrows from 'nullthrows';

type Payload = {[key: string]: unknown};

type Snapshot = {
  // Props the renderer sent to native for the cards in this step
  payloads: Array<Payload>,
  // Mounted props of each card that Fantom prints, without `nodeName`
  props: Array<{[key: string]: string}>,
  layout: Array<{x: number, y: number, width: number, height: number}>,
  tagNames: Array<string>,
  screenshot: Fantom.Screenshot,
};

// Records the props the renderer sends to native when it creates or clones a
// node with new props. The renderer reads these methods when it loads, which
// is after this module runs.
let payloads: Array<Payload> = [];
const uiManager: $FlowFixMe = nullthrows(getFabricUIManager());
for (const [name, propsIndex] of [
  ['createNode', 3],
  ['cloneNodeWithNewProps', 1],
  ['cloneNodeWithNewChildrenAndProps', 1],
]) {
  const method = uiManager[name];
  uiManager[name] = (...args: Array<$FlowFixMe>) => {
    payloads.push({...args[propsIndex]});
    return method(...args);
  };
}

const STEPS: ReadonlyArray<[CardVariant, ReadonlyArray<string>]> = [
  ['outlined', ['a0', 'a1', 'a2']],
  ['filled', ['a0', 'a1', 'a2']],
  ['filled', ['b0', 'b1', 'b2']],
  ['outlined', ['b0', 'b1', 'b2']],
];

function renderSteps(method: CardMethod): Array<Snapshot> {
  const root = Fantom.createRoot();
  const snapshots = STEPS.map(([variant, testIDs]) => {
    payloads = [];
    Fantom.runTask(() => {
      root.render(renderCards(method, variant, testIDs));
    });
    return takeSnapshot(root, payloads);
  });
  Fantom.runTask(() => {
    root.render(<></>);
  });
  expect(root.getRenderedOutput({props: ['.*']}).toJSON()).toEqual([]);
  root.destroy();
  return snapshots;
}

function takeSnapshot(
  root: Fantom.Root,
  stepPayloads: Array<Payload>,
): Snapshot {
  // The container is a layout-only `View`, so it is flattened away and the
  // cards are mounted as children of the root view
  const mounted = root.getRenderedOutput({props: ['.*']}).toJSON();
  const cards = nullthrows(
    nullthrows(root.document.documentElement).firstElementChild,
  ).children;
  return {
    // The container is created with no props and never gets new ones
    payloads: stepPayloads.filter(payload => Object.keys(payload).length > 0),
    props: (Array.isArray(mounted) ? mounted : [mounted]).map(card => {
      const {nodeName, ...props} = card.props;
      return props;
    }),
    layout: Array.from(cards, card => {
      const {x, y, width, height} = card.getBoundingClientRect();
      return {x, y, width, height};
    }),
    tagNames: Array.from(cards, card => card.tagName),
    screenshot: root.takeScreenshot(),
  };
}

// What each method sends to native besides `testID`: the style props the
// variant selects (`style`) or the variant itself, and whether it sends
// `nodeName`; and the tag name it reports
const EXPECTATIONS: {
  [method: string]: {
    sends: 'style' | 'variant',
    nodeName: boolean,
    tagName: string,
  },
} = {
  View: {sends: 'style', nodeName: false, tagName: 'RN:View'},
  ViewNativeComponent: {sends: 'style', nodeName: false, tagName: 'RN:View'},
  'B: element': {sends: 'style', nodeName: true, tagName: 'card'},
  'B2: element, colors as numbers': {
    sends: 'style',
    nodeName: true,
    tagName: 'card',
  },
  'A: JS component': {sends: 'style', nodeName: true, tagName: 'card'},
  'A2: JS component, style array': {
    sends: 'style',
    nodeName: true,
    tagName: 'card',
  },
  'C: C++ component': {sends: 'variant', nodeName: true, tagName: 'card'},
  'C2: C++ component, tag name in C++': {
    sends: 'variant',
    nodeName: false,
    tagName: 'card',
  },
  'D: tagged RCTView, JS component': {
    sends: 'style',
    nodeName: false,
    tagName: 'card',
  },
};

// The props a method sends in a step: the style methods send what the
// reference method sends, less `nodeName` where they do not use it; the C++
// methods send the variant, `testID` and `nodeName` when they change
function expectedPayloads(
  method: CardMethod,
  step: number,
  referencePayloads: Array<Payload>,
): Array<Payload> {
  const {sends, nodeName} = EXPECTATIONS[method.name];
  if (sends === 'style') {
    return referencePayloads.map(payload => {
      const {nodeName: _, ...rest} = payload;
      return nodeName ? payload : rest;
    });
  }
  const [variant, testIDs] = STEPS[step];
  const [previousVariant, previousTestIDs] =
    step > 0 ? STEPS[step - 1] : [null, []];
  return testIDs.map((testID, i) => {
    const payload: Payload = {};
    if (nodeName && step === 0) {
      payload.nodeName = 'card';
    }
    if (variant !== previousVariant) {
      payload.variant = variant;
    }
    if (testID !== previousTestIDs[i]) {
      payload.testID = testID;
    }
    return payload;
  });
}

// The props payload of a style: colors as `processColor` makes them
function processedStyle(style: CardStyle): Payload {
  return {
    ...style,
    backgroundColor: processColor(style.backgroundColor),
    borderColor: processColor(style.borderColor),
  };
}

function takeScreenshotOfBoxes(style: CardStyle): Fantom.Screenshot {
  const root = Fantom.createRoot();
  Fantom.runTask(() => {
    root.render(
      <ViewNativeComponent>
        <ViewNativeComponent style={style} />
        <ViewNativeComponent style={style} />
        <ViewNativeComponent style={style} />
      </ViewNativeComponent>,
    );
  });
  const screenshot = root.takeScreenshot();
  root.destroy();
  return screenshot;
}

describe('custom element cards', () => {
  it('render the same props, layout, pixels and tag name in every method', () => {
    const expected = renderSteps(
      nullthrows(cardMethods.find(method => method.name === 'B: element')),
    );
    expect(Object.keys(EXPECTATIONS).sort()).toEqual(
      cardMethods.map(method => method.name).sort(),
    );
    expect(expected.map(snapshot => snapshot.payloads)).toEqual([
      STEPS[0][1].map(testID => ({
        ...processedStyle(variantStyles.outlined),
        nodeName: 'card',
        testID,
      })),
      STEPS[1][1].map(() => processedStyle(variantStyles.filled)),
      STEPS[2][1].map(testID => ({testID})),
      STEPS[3][1].map(() => processedStyle(variantStyles.outlined)),
    ]);
    expect(expected[0].props).toHaveLength(3);
    // Of the props each variant sets, Fantom prints only these; the
    // screenshots cover `borderRadius` and `borderColor`
    expect(expected[0].props[0]).toEqual({
      backgroundColor: 'rgba(255, 255, 255, 1)',
      borderWidth: '1',
      padding: '12',
      testID: 'a0',
    });
    expect(expected[1].props[0]).toEqual({
      backgroundColor: 'rgba(238, 242, 246, 1)',
      borderWidth: '2',
      padding: '16',
      testID: 'a0',
    });
    expect(expected[0].layout[1]).toEqual({
      x: 0,
      y: 26,
      width: 390,
      height: 26,
    });
    expect(expected[1].layout[1]).toEqual({
      x: 0,
      y: 36,
      width: 390,
      height: 36,
    });
    expect(expected[0].screenshot.isEqual(expected[1].screenshot)).toBe(false);

    for (const method of cardMethods) {
      const snapshots = renderSteps(method);
      const {tagName} = EXPECTATIONS[method.name];
      for (let step = 0; step < STEPS.length; step++) {
        const context = `${method.name}, step ${step}`;
        const snapshot = snapshots[step];
        expect([context, snapshot.payloads]).toEqual([
          context,
          expectedPayloads(method, step, expected[step].payloads),
        ]);
        expect([context, snapshot.props]).toEqual([
          context,
          expected[step].props,
        ]);
        expect([context, snapshot.layout]).toEqual([
          context,
          expected[step].layout,
        ]);
        expect([context, snapshot.tagNames]).toEqual([
          context,
          [tagName, tagName, tagName],
        ]);
        expect([
          context,
          snapshot.screenshot.isEqual(expected[step].screenshot),
        ]).toEqual([context, true]);
      }
    }
  });

  it('draw every style a variant sets, so equal pixels mean equal styles', () => {
    const outlined = takeScreenshotOfBoxes(variantStyles.outlined);
    expect(
      outlined.isEqual(takeScreenshotOfBoxes(variantStyles.outlined)),
    ).toBe(true);
    const changes: ReadonlyArray<Partial<CardStyle>> = [
      {backgroundColor: '#fffffe'},
      {borderColor: '#d0d7df'},
      {borderRadius: 9},
      {borderWidth: 2},
    ];
    for (const change of changes) {
      const style = {...variantStyles.outlined, ...change};
      expect([change, outlined.isEqual(takeScreenshotOfBoxes(style))]).toEqual([
        change,
        false,
      ]);
    }
  });
});
